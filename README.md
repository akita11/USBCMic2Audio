# USBCMic2Audio

DJI Mic Series Mobile Receiver → M5AtomS3Lite (USBホスト) → I2S DAC → アンプのLINE入力

PlatformIO + M5Unified。framework は espidf で、Arduino (setup/loop) ではない。

## 配線
| AtomS3Lite (底面) | UDA1334A | PCM5102A |
|---|---|---|
| G5 | BCLK | BCK |
| G6 | WSEL | LCK |
| G7 | DIN | DIN |
| 5V / GND | VIN / GND | VIN / GND、SCKもGND |

- 5V電源: 外部から底面の5VとGNDへ入れる。**外部5Vを入れたままUSB-CをPCにつながない**
- USB: AtomS3LiteのUSB-C → OTGアダプタ(Cオス-Aメス) → A-C変換(Aオス-Cメス) → 受信機
- ログ: Grove端子のG2(TX)、G1(RX)、GND。115200bps、3.3VのUSBシリアルを使う

## 操作
- 本体ボタン: ミュート切替
- LED: 青=マイク待ち、緑=受信中、赤=ミュート

## 書き込み
1. 外部5Vと受信機を外す
2. USB-CでPCにつなぎ、側面のリセットボタンを内部の緑LEDが点くまで長押しして離す
3. `pio run -t upload` (初回は部品の取得で時間がかかる)
4. PCから外し、受信機をつないで外部5Vを入れる

アプリがUSBをホストとして使うため、2回目以降の書き込みも手順2が必要。

## 調整
- `src/usb_audio.c`: `MIX_MONO`、`GAIN`、ピン番号
- `src/asrc.h`: `ASRC_TARGET` (滞留量。小さいほど低遅延)

`sdkconfig.defaults` を変えたら `sdkconfig.atoms3lite` を削除してビルドし直す。
