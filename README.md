# USBCMic2Audio

DJI Mic Series Mobile Receiver → ESP32-S3ボード (USBホスト) → I2S → UDA1334A (Adafruit 3678) → アンプのLINE入力

PlatformIO、framework は espidf。対応ボードは次の2種類。

| 環境名 | ボード |
|---|---|
| `xiao_esp32s3` (既定) | Seeed XIAO ESP32S3 |
| `stamps3` | M5Stack StampS3 / StampS3A |

既定のボードは `platformio.ini` の `default_envs` で変えられる。

## 配線
どちらも、USB-Cを上、部品面を手前にして右列を上から見た順。DACはVIN側から並べた順。
DACを時計回りに90度回し、ピン列をボードの右列に向けると、この並びで向かい合う。

### XIAO ESP32S3

| 順 | XIAO 右列 | UDA1334A | 接続 |
|---|---|---|---|
| 1 | 5V | VIN | まっすぐ |
| 2 | GND | 3VO | **直結しない** (GNDはDACの3番目GNDへ) |
| 3 | 3V3 | GND | **直結しない** |
| 4 | D10 (GPIO9) | WSEL | まっすぐ |
| 5 | D9 (GPIO8) | DIN | まっすぐ |
| 6 | D8 (GPIO7) | BCLK | まっすぐ |

6ピンをそのまま直結すると、3V3がGNDに短絡する。

### StampS3 / StampS3A

2.54mmピッチの端子だけを使う (間にある1.27mm用のG11、G10、G8、G6などは数えない)。

| 順 | StampS3 右列 | UDA1334A | 接続 |
|---|---|---|---|
| 1 | G13 | VIN | **直結しない** |
| 2 | 5V | 3VO | **直結しない** (5VはDACの1番目VINへ) |
| 3 | GND | GND | まっすぐ |
| 4 | G9 | WSEL | まっすぐ |
| 5 | G7 | DIN | まっすぐ |
| 6 | G5 | BCLK | まっすぐ |

6ピンをそのまま直結すると、DACの3.3V出力(3VO)に5Vがかかる。

### 共通
- DACの3VO、Lout、AGND、Rout、SCLK、SF1、MUTE、SF0、PLL、DEEMは未接続。音声は3.5mmジャックから取る
- USB: ボードのUSB-C → OTGアダプタ(Cオス-Aメス) → A-C変換(Aオス-Cメス) → 受信機
- ログ: GPIO43(TX)、GPIO44(RX)、GND。XIAOではD6、D7。115200bps、3.3VのUSBシリアルを使う

## 電源
外部の安定化5V → ショットキーダイオード(カソードがボード側) → ボードの5V端子。GNDも接続する。

5V端子はUSB-CのVBUSにつながっているため、受信機にも5Vが届く。XIAOのBATパッドは使わない。
書き込みでPCにつなぐときは外部5Vを外す。

## 操作
BOOTボタン(XIAOはB、StampS3は本体のG0ボタン)でミュート切替。電源投入時に押すと書き込みモードになる。

| 状態 | XIAOのLED | StampS3のLED |
|---|---|---|
| マイク待ち | ゆっくり点滅 | 青 |
| 受信中 | 点灯 | 緑 |
| ミュート | 速い点滅 | 赤 |

## 書き込み
1. 外部5Vと受信機を外す
2. BOOTボタンを押しながらUSB-CでPCにつなぎ、離す
3. 使うボードの環境を指定して書き込む
   - XIAO: `pio run -e xiao_esp32s3 -t upload`
   - StampS3: `pio run -e stamps3 -t upload`
4. PCから外し、受信機をつないで外部5Vを入れる

アプリがUSBをホストとして使うため、2回目以降の書き込みも手順2が必要。

## 調整
- `src/board.h`: ボードごとのピン番号
- `src/usb_audio.c`: `MIX_MONO`、`GAIN`
- `src/asrc.h`: `ASRC_TARGET` (滞留量。小さいほど低遅延)

`sdkconfig.defaults` を変えたら `sdkconfig.<環境名>` を削除してビルドし直す。
