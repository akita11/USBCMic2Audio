# USBCMic2Audio

DJI Mic Series Mobile Receiver → Seeed XIAO ESP32S3 (USBホスト) → I2S → UDA1334A (Adafruit 3678) → アンプのLINE入力

PlatformIO、framework は espidf。

## 配線
XIAOはUSB-Cを上にして右列を上から、DACはVIN側から並べた順。

| 順 | XIAO 右列 | UDA1334A | 接続 |
|---|---|---|---|
| 1 | 5V | VIN | まっすぐ |
| 2 | GND | 3VO | **つながない** (XIAOのGNDはDACの3番目GNDへ) |
| 3 | 3V3 | GND | **つながない** |
| 4 | D10 (GPIO9) | WSEL | まっすぐ |
| 5 | D9 (GPIO8) | DIN | まっすぐ |
| 6 | D8 (GPIO7) | BCLK | まっすぐ |

**2番と3番はGNDと3.3Vの並びが逆。6ピンをそのまま直結すると、XIAOの3V3がGNDに短絡する。**

DACを時計回りに90度回し、ピン列をXIAOの右列に向けると、線が交差するのはGNDの1本だけになる。
DACの3VO、Lout、AGND、Rout、反対側の SCLK / SF1 / MUTE / SF0 / PLL / DEEM は未接続。音声は3.5mmジャックから取る。

- USB: XIAOのUSB-C → OTGアダプタ(Cオス-Aメス) → A-C変換(Aオス-Cメス) → 受信機
- ログ: D6(TX)、D7(RX)、GND。115200bps、3.3VのUSBシリアルを使う

## 電源
外部の安定化5V → ショットキーダイオード(カソードがXIAO側) → XIAOの5Vピン。GNDも接続する。

5VピンはUSB-CのVBUSに直結しているため、受信機にも5Vが届く。BATパッドは使わない。
書き込みでPCにつなぐときは外部5Vを外す。

## 操作
- B(BOOT)ボタン: ミュート切替 (電源投入時は押さない。書き込みモードになる)
- LED: 点灯=受信中、ゆっくり点滅=マイク待ち、速い点滅=ミュート

## 書き込み
1. 外部5Vと受信機を外す
2. B(BOOT)ボタンを押しながらUSB-CでPCにつなぎ、離す
3. `pio run -t upload`
4. PCから外し、受信機をつないで外部5Vを入れる

アプリがUSBをホストとして使うため、2回目以降の書き込みも手順2が必要。

## 調整
- `src/usb_audio.c`: `MIX_MONO`、`GAIN`、ピン番号
- `src/asrc.h`: `ASRC_TARGET` (滞留量。小さいほど低遅延)

`sdkconfig.defaults` を変えたら `sdkconfig.xiao_esp32s3` を削除してビルドし直す。
