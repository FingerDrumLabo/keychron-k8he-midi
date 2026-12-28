/* STM32 の DFU（DfuSe）を WebUSB から話すための最小実装。
 * dfu-util が内部でやっていることと同じ手順です:
 *   アドレスを指定 -> セクターを消す -> 2048バイトずつ書く -> 再起動
 */

const DFU_DETACH = 0x00, DFU_DNLOAD = 0x01, DFU_GETSTATUS = 0x03,
      DFU_CLRSTATUS = 0x04, DFU_ABORT = 0x06;

const STATE_DFU_IDLE = 2, STATE_DFU_DOWNLOAD_BUSY = 4, STATE_DFU_ERROR = 10;

/* STM32F401 の消去単位（先頭からの番地と大きさ） */
const SECTORS = [
  [0x08000000, 16 * 1024], [0x08004000, 16 * 1024],
  [0x08008000, 16 * 1024], [0x0800C000, 16 * 1024],
  [0x08010000, 64 * 1024], [0x08020000, 128 * 1024],
];

const TRANSFER_SIZE = 2048;
const sleep = ms => new Promise(r => setTimeout(r, ms));

export class Dfu {
  constructor(device, onProgress = () => {}) {
    this.dev = device;
    this.interface = 0;
    this.onProgress = onProgress;
  }

  static async request() {
    const device = await navigator.usb.requestDevice({
      filters: [{ vendorId: 0x0483, productId: 0xdf11 }],
    });
    return new Dfu(device);
  }

  async open() {
    await this.dev.open();
    if (!this.dev.configuration) await this.dev.selectConfiguration(1);
    await this.dev.claimInterface(this.interface);
    await this.dev.selectAlternateInterface(this.interface, 0);  /* 0 = 内蔵フラッシュ */
    await this.clearErrors();
  }

  async close() {
    try { await this.dev.releaseInterface(this.interface); } catch (e) {}
    try { await this.dev.close(); } catch (e) {}
  }

  async out(request, value, data) {
    const r = await this.dev.controlTransferOut(
      { requestType: "class", recipient: "interface", request, value, index: this.interface },
      data);
    if (r.status !== "ok") throw new Error("USBへの送信に失敗しました: " + r.status);
    return r;
  }

  async in(request, value, length) {
    const r = await this.dev.controlTransferIn(
      { requestType: "class", recipient: "interface", request, value, index: this.interface },
      length);
    if (r.status !== "ok") throw new Error("USBからの受信に失敗しました: " + r.status);
    return new Uint8Array(r.data.buffer);
  }

  async getStatus() {
    const d = await this.in(DFU_GETSTATUS, 0, 6);
    return { status: d[0], pollTimeout: d[1] | (d[2] << 8) | (d[3] << 16), state: d[4] };
  }

  /* 前回の書き込みが途中で終わっていると、エラー状態のまま残っていることがある */
  async clearErrors() {
    for (let i = 0; i < 4; i++) {
      const s = await this.getStatus();
      if (s.state === STATE_DFU_IDLE) return;
      if (s.state === STATE_DFU_ERROR) await this.out(DFU_CLRSTATUS, 0, new Uint8Array());
      else await this.out(DFU_ABORT, 0, new Uint8Array());
      await sleep(20);
    }
  }

  /* 結果が出るまで待つ。書き込み中・消去中はデバイスが待ち時間を申告してくる */
  async waitIdle(label) {
    for (let i = 0; i < 400; i++) {
      const s = await this.getStatus();
      if (s.state === STATE_DFU_ERROR) {
        await this.out(DFU_CLRSTATUS, 0, new Uint8Array());
        throw new Error(`${label}に失敗しました（状態 ${s.status}）`);
      }
      if (s.state !== STATE_DFU_DOWNLOAD_BUSY) return s;
      await sleep(Math.max(s.pollTimeout, 5));
    }
    throw new Error(`${label}が終わりません`);
  }

  async command(bytes) {
    await this.out(DFU_DNLOAD, 0, new Uint8Array(bytes));
    await this.waitIdle("コマンドの実行");
  }

  addrBytes(addr) {
    return [addr & 0xff, (addr >> 8) & 0xff, (addr >> 16) & 0xff, (addr >> 24) & 0xff];
  }

  async setAddress(addr) { await this.command([0x21, ...this.addrBytes(addr)]); }
  async eraseSector(addr) { await this.command([0x41, ...this.addrBytes(addr)]); }

  /* firmware (Uint8Array) を 0x08000000 から書き込んで、キーボードを再起動する */
  async flash(firmware) {
    const start = 0x08000000;
    const end = start + firmware.length;

    const sectors = SECTORS.filter(([addr, size]) => addr < end && addr + size > start);
    for (let i = 0; i < sectors.length; i++) {
      this.onProgress("erase", i / sectors.length);
      await this.eraseSector(sectors[i][0]);
    }
    this.onProgress("erase", 1);

    const blocks = Math.ceil(firmware.length / TRANSFER_SIZE);
    await this.setAddress(start);
    for (let b = 0; b < blocks; b++) {
      const chunk = firmware.slice(b * TRANSFER_SIZE, (b + 1) * TRANSFER_SIZE);
      await this.out(DFU_DNLOAD, b + 2, chunk);   /* ブロック番号は 2 から始まる約束 */
      await this.waitIdle("書き込み");
      this.onProgress("write", (b + 1) / blocks);
    }

    /* 長さ0の書き込みで「終わり」を伝えると、デバイスが再起動する */
    await this.setAddress(start);
    await this.out(DFU_DNLOAD, 0, new Uint8Array());
    try { await this.getStatus(); } catch (e) { /* 再起動で切れるのが正常 */ }
    this.onProgress("done", 1);
  }
}

export function base64ToBytes(b64) {
  const bin = atob(b64.replace(/\s/g, ""));
  const out = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i);
  return out;
}
