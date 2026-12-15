# USBCMic2Audio

DJI Mic Series Mobile Receiver → M5Stack StampS3A (USBホスト) → I2S → UDA1334A → アンプのLINE入力

PlatformIO + M5Unified。framework は espidf で、Arduino (setup/loop) ではない。

## 配線
| UDA1334A | StampS3A |
|---|---|
| WSEL | G9 |
| DIN | G7 |
| BCLK | G5 |
| VIN | 5V |
| GND | GND |

- UDA1334AのSCLK、SF0、SF1、PLL、MUTE、DEEMは未接続
- USB: StampS3AのUSB-C → OTGアダプタ(Cオス-Aメス) → A-C変換(Aオス-Cメス) → 受信機
- ログ: G43(TX)、G44(RX)、GND。115200bps、3.3VのUSBシリアルを使う

## 電源
外部の安定化5VをStampS3Aの5V端子とGNDへ入れる。StampS3A内部で、5V端子はヒューズ(1A)だけを通ってUSB-CのVBUSにつながっているため、受信機にも5Vが届く。

逆流防止が無いので、**外部5Vを入れたままUSB-CをPCにつながない**。

## 操作
- G0ボタン: ミュート切替 (電源投入時は押さない。書き込みモードになる)
- LED: 青=マイク待ち、緑=受信中、赤=ミュート

## 書き込み
1. 外部5Vと受信機を外す
2. G0ボタンを押しながらUSB-CでPCにつなぎ、離す
3. `pio run -t upload`
4. PCから外し、受信機をつないで外部5Vを入れる

アプリがUSBをホストとして使うため、2回目以降の書き込みも手順2が必要。

## 調整
- `src/usb_audio.c`: `MIX_MONO`、`GAIN`、ピン番号
- `src/asrc.h`: `ASRC_TARGET` (滞留量。小さいほど低遅延)

`sdkconfig.defaults` を変えたら `sdkconfig.stamps3a` を削除してビルドし直す。
