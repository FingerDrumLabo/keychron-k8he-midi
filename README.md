# Keychron K8 HE / K2 HE を、強弱のつく MIDI コントローラーにする

磁気スイッチのキーボードを、ベロシティ付きの MIDI コントローラーにするファームウェアです。
QMK（Keychron のフォーク）に、キーが沈む速さを測って MIDI ノートを送る機能を足しています。

**使うだけの方は、書き込みページへどうぞ。** ブラウザだけで書き込みと配置の変更ができます。
https://murakamirikiya.com/k8he/

> Keychron 公式のファームウェアではありません。自己責任でお願いします。

*English: firmware that turns the Keychron K8 HE / K2 HE into a velocity-sensitive MIDI controller. To just use it, open the page above (there is an English toggle). This repository holds the source code. See "Build" below.*

## 対応しているキーボード

| キーボード | ファイル | 実機での確認 |
|---|---|---|
| K8 HE 日本語配列（JIS） | `k8he_jis_MIDI.bin` | Mac / Windows 11 で確認済み |
| K2 HE 英語配列（PID `0x0E24`） | `k8he_k2ansi_MIDI.bin` | Mac / Windows 11 で確認済み |
| K8 HE 英語配列（ANSI） | `k8he_ansi_MIDI.bin` | 未確認 |
| K8 HE ISO配列 | `k8he_iso_MIDI.bin` | 未確認 |

K2 HE は PID が `0x0E24` のものだけが対象です。Keychron が公開している `k2_he` の定義とは、配線が違います。

## 入っているもの

- `keyboards/keychron/k8_he/midi_pads.h`：MIDI 化の本体。速さの計算、モードの切り替え、設定の保存
- `keyboards/keychron/k8_he/{jis,ansi,iso}/keymaps/midi/`：K8 HE のキーマップ
- `keyboards/keychron/k2_he_se/`：K2 HE（PID `0x0E24`）のキーボード定義とキーマップ
- `keychron_common.patch`：Keychron の共通部分に入れた変更
- `firmware/`：書き込みページで配っているファイルと、K8 HE を元に戻すためのファイル（`STOCK`）
- `web/`：書き込みと配置変更のページ

## Build

土台は [Keychron/qmk_firmware](https://github.com/Keychron/qmk_firmware) の `2025q3` ブランチ、コミット `9ada9b7baecb9591c469b9b068146ac5891a480a` です。

```
git clone --branch 2025q3 https://github.com/Keychron/qmk_firmware.git
git clone https://github.com/FingerDrumLabo/keychron-k8he-midi.git
cd qmk_firmware
git checkout 9ada9b7baecb9591c469b9b068146ac5891a480a
git submodule update --init --recursive
git apply ../keychron-k8he-midi/keychron_common.patch
cp -R ../keychron-k8he-midi/keyboards .

make keychron/k8_he/jis:midi        # ansi / iso も同じ
make keychron/k2_he_se/ansi:midi    # K2 HE（PID 0x0E24）
```

配布しているファイルは Arm GNU Toolchain 15.2.Rel1 で作りました。
QMK はビルドした日時をファームウェアに埋め込むため、同じソースから作っても、ファイルのハッシュは毎回変わります。

## 仕組みのメモ

- キーが 0.2 mm 沈んだところから 2 mm に届くまでの時間を測り、1〜127 のベロシティに変えています。
- この基板で使える USB の口は3つで、純正のファームウェアは全部使っています。ゲームパッドの代わりにする機能を外して、そこに MIDI を入れました。
- MIDI は USB ケーブルでつないだときだけ送られます。

## ライセンス

GPL-2.0-or-later（QMK Firmware と同じ）。全文は [LICENSE](LICENSE) にあります。
