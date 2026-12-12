# PIC18F4520 正式版腳位（DIP-40）

此表對應 `firmware/music_player/` 的 **SD＋藍牙＋直笛遊戲整合版**。供電：PIC 5 V，VDD 腳 11／32、VSS 腳 12／31；MCLR 腳 1 以 10 kΩ 上拉至 5 V。所有模組共地。

| PIC 腳號 | 腳位 | 正式版用途 |
| --- | --- | --- |
| 2 | RA0／AN0 | MAX4466 OUT，類比直笛收音 |
| 3 | RA1 | TM1637 CLK |
| 4 | RA2 | TM1637 DIO |
| 15 | RC0 | 返回、暫停／繼續、長按終止；低電位按下 |
| 17 | RC2 | microSD CS |
| 18 | RC3／SCK | microSD 與 TFT 共用 SPI 時脈 |
| 19～22、27 | RD0～RD4 | 五個無源蜂鳴器的訊號腳 |
| 23 | RC4／SDI | microSD MISO |
| 24 | RC5／SDO | microSD 與 TFT 共用 SPI MOSI |
| 25 | RC6／TX | 經電平轉換接 HC-05 RXD |
| 26 | RC7／RX | 經電平轉換接 HC-05 TXD |
| 28 | RD5 | TFT CS，需 3.3 V 電平轉換或合適分壓 |
| 29 | RD6 | TFT DC，需 3.3 V 電平轉換 |
| 30 | RD7 | TFT RES，需 3.3 V 電平轉換 |
| 33～35 | RB0～RB2 | 上一項、下一項、確定及播放效果鍵；低電位按下 |
| 39～40 | RB6／PGC、RB7／PGD | PICkit 燒錄，保留 |

MAX4466、TM1637 與 HC-05 轉接板的供電依各自模組規格；專案使用的 MAX4466、四位 TM1637 與標示 3.6～6 V 供電的 HC-05 轉接板接 5 V。PIC 與 TFT、藍牙 UART 之間維持原已實測的電平轉換接法。TFT CS 不可接地，也不可直接接 PIC 的 5 V 輸出。

**兩個 SPI 裝置共用 RC3／RC5**，各有獨立 CS。讀 SD 時 TFT CS 必須為高；畫 TFT 時 SD CS 必須為高。TFT 不接 RC4，不會驅動 SD 的 MISO。舊 TM1637 獨立測試使用 RD0／RD1，正式版必須改接 RA1／RA2，避免占用蜂鳴器腳位。

## 計時器與介面

| 資源 | 正式版用途 |
| --- | --- |
| Timer1 | 1 ms 歌曲／按鍵／遊戲時間基準 |
| Timer2 | 50 µs 五聲道蜂鳴器波形中斷 |
| Timer3＋CCP2 | 16 kHz 硬體定時啟動 ADC 收音 |
| ADC AN0 | MAX4466 10-bit 音訊取樣；`audio_start()` 將 AN0 切為類比 |
| MSSP SPI | SD 與 TFT，在主迴圈依 CS 分時使用 |
| EUSART | HC-05 9600 baud；虛擬螢幕測試版改供電腦使用，不能同時接藍牙 |
| PIC EEPROM | 遊戲最高分 |

正式版約用滿 PIC18F4520 的程式空間，需要 XC8 4.00 與 `-O2`；本機 XC8 3.00 的 `-O2` 編譯無法裝入。`SONG_SOURCE_FLASH=1` 是沒有 SD 的獨立遊戲測試建置；`TFT_UART_MIRROR=1` 是虛擬螢幕建置。兩者不代表正式版接線。詳細建置方式見 [遊戲說明](GAME_GUIDE.md)。

整合版的 TFT／SD／藍牙／蜂鳴器已實機測試；**MAX4466、TM1637 新腳位，以及遊戲與藍牙同時存在的正式韌體仍待完整上板驗證**。
