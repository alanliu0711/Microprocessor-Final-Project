# 腳位與硬體資源分配（PIC18F4520，DIP-40）

整合前請先看這份。**新增或更動任何腳位、計時器、中斷前，先更新這張表，並告知組員。**

狀態：**實測** = 已在實機驗證；**原型** = 獨立測試，尚未整合；**規劃** = 尚未寫程式。

## 腳位

| 腳 | 名稱 | 用途 | 方向 | 來源 | 狀態 |
| --- | --- | --- | --- | --- | --- |
| 1 | MCLR/RE3 | 重置（播放器為 `MCLRE = ON`，需 10 kΩ 上拉到 5 V） | 輸入 | 全部 | 實測 |
<<<<<<< HEAD
| 2 | RA0/AN0 | 麥克風 MAX4466 OUT（類比） | 輸入 | pitch_detection | 原型 |
=======
| 2 | RA0/AN0 | 麥克風 MAX4466 OUT（類比） | 輸入 | pitch_detection | 獨立實測（IDE Debug） |
>>>>>>> origin/main
| 3 | RA1 | **空**（舊版 TFT 測試曾接狀態 LED） | | | |
| 4～7 | RA2～RA5 | **空** | | | |
| 8～10 | RE0～RE2 | **空** | | | |
| 11、32 | VDD | 5 V | | | |
| 12、31 | VSS | GND | | | |
| 13 | RA7 | **空**（`OSC = INTIO67`，可當 I/O） | | | |
| 14 | RA6 | **空**（同上） | | | |
| 15 | RC0 | 選單：返回；播放：暫停／長按終止（低電位有效） | 輸入 | music_player | 實測 |
| 16 | RC1 | **空** | | | |
| 17 | RC2 | SD CS | 輸出 | music_player | 實測 |
| 18 | RC3/SCK | SPI 時脈：**SD 與 TFT 共用** | 輸出 | music_player | 實測 |
| 19～22 | RD0～RD3 | 蜂鳴器聲道 1～4 | 輸出 | music_player | 實測 |
| 23 | RC4/SDI | SPI MISO（只有 SD） | 輸入 | music_player | 實測 |
| 24 | RC5/SDO | SPI MOSI：**SD 與 TFT 共用** | 輸出 | music_player | 實測 |
| 25 | RC6/TX | 經電平轉換接 HC-05 RXD；整合收歌已實測 | 輸出 | music_player、bluetooth_test | 整合實測 |
| 26 | RC7/RX | 經電平轉換接 HC-05 TXD；整合收歌已實測 | 輸入 | music_player、bluetooth_test | 整合實測 |
| 27 | RD4 | 蜂鳴器聲道 5 | 輸出 | music_player | 實測 |
| 28 | RD5 | TFT CS（經電平轉換） | 輸出 | music_player | 實測 |
| 29 | RD6 | TFT DC | 輸出 | music_player | 實測 |
| 30 | RD7 | TFT RES | 輸出 | music_player | 實測 |
| 33～35 | RB0～RB2 | 選單：上一個、下一個、確定；播放：移調、速度、效果（低電位有效，內部上拉） | 輸入 | music_player | 實測 |
| 36～38 | RB3～RB5 | **空**（`music_player.c` 目前設為輸入並開內部上拉） | | | |
| 39 | RB6/PGC | PICkit 燒錄，**不要接其他東西** | | | |
| 40 | RB7/PGD | PICkit 燒錄，**不要接其他東西** | | | |

空腳共 14 支：RA1～RA7（RA4 只能開汲極輸出）、RE0～RE2、RC1、RB3～RB5。

TM1637 獨立測試暫借 RD0／RD1 作 CLK／DIO，與正式播放器的蜂鳴器聲道 1／2 衝突；**不可把這份測試接線直接與播放器併用**。測試時先拆開那兩顆蜂鳴器。詳見 [HC-05 與 TM1637 測試](firmware/bluetooth_test/README.md)。

## 計時器與周邊

| 資源 | 用途 | 來源 |
| --- | --- | --- |
| Timer0 | 50 µs 中斷，五聲道蜂鳴器方波 | music_player |
| Timer1 | 1 ms 中斷，事件延遲、按鍵、音符閘門 | music_player |
| Timer2 | 16 kHz 取樣節拍（輪詢，原型寫法） | pitch_detection |
| Timer3、CCP1、CCP2 | **空**（建議給麥克風取樣，見下方） | |
| MSSP（SPI） | SD、TFT 共用，皆為 mode 0、Fosc/64 | music_player |
| EUSART | HC-05 9600 baud 整首歌收發已實測。pitch 原型使用 TX 除錯，遊戲整合時須統一用途 | music_player、bluetooth_test、pitch_detection |
| ADC | AN0 麥克風 | pitch_detection |

## SD 與 TFT 的 SPI 接線

| PIC | SD 模組 | TFT | 條件 |
| --- | --- | --- | --- |
| RC3/SCK（腳 18） | SCK | SCL/SCK | 共用時脈；TFT 端須電平轉換 |
| RC5/SDO（腳 24） | MOSI | SDA/MOSI | 共用資料輸出；TFT 端須電平轉換 |
| RC4/SDI（腳 23） | MISO | 不接 | 只讀取 SD |
| RC2（腳 17） | CS | 不接 | SD 專用片選 |
| RD5（腳 28） | 不接 | CS | TFT 專用片選；不可再接 GND，須電平轉換 |
| RD6／RD7（腳 29／30） | 不接 | DC／RES | TFT 專用，須電平轉換 |
| RD0～RD4（腳 19～22、27） | 不接 | 不接 | 五個蜂鳴器專用 |

兩個模組可以同時接在 RC3、RC5 上，但**只有 CS 被拉低的模組會接收當次 SPI 資料**。讀 SD 時 RD5 必須為高，更新 TFT 時 RC2 必須為高；程式啟動時也先把未使用模組的 CS 拉高。TFT 沒有接到 RC4，因此不會驅動 SD 的 MISO。兩模組同時接線已由專案使用者實機確認。

## 共用規則

- **不要整個寫 PORTD**：播放器已將 `LATD = 0x1F` 改成 `LATD |= 0x1F`，避免拉低 RD5～RD7。整合版開機將五個蜂鳴器訊號設為閒置高電位。
- **SPI 只在主迴圈使用**，不可在中斷裡存取；同一時間只能有一個 CS 為低。
- **ADCON1**：`music_player.c` 設 `0x0F`（全部數位），整合時要改成 `0x0E`，讓 AN0 保持類比。
- **config 只能有一份**：MCLRE、PWRT、BOREN 等由組長決定後統一，其他測試檔的 `#pragma config` 不要帶進最終專案。
- **電壓**：TFT 是 3.3 V 邏輯，訊號要經電平轉換；RD5→TFT CS 可增加第 5 路轉換，或以 1 kΩ 串接、2 kΩ 下拉分壓。TFT CS 不可再直接接地。藍牙模組若是 3.3 V 邏輯，PIC TX → 模組 RX 要分壓。模組 TX → RC7 時，RC7 是施密特輸入，5 V 下高電位門檻約 4 V，3.3 V 可能讀不穩，建議也經電平轉換。

## 單顆 PIC 整合評估

結論：**可以**，但下列幾點要先處理。數字為 2026-12-12 以 XC8 v3.00 `-O2` 編譯 v2.0 TFT＋SD＋藍牙整合版 `music_player.c` 的結果；整合版的選單、SD 讀取與播放流程已由專案使用者實機確認。

| 項目 | 現況 | 處理方式 |
| --- | --- | --- |
| 程式空間 32 KB | 已用 59.4%（XC8 v3.00、-O2）；內建測試歌陣列已移除 | 保留空間給遊戲後續整合 |
| RAM 1536 B | 藍牙整合版約 1123 B 靜態資料（含 SD 512 B、UART 64 B、播放快取 128 B）；pitch 原型另需 768 B，合計已超過可安全使用的量 | pitch 改成直接存 8-bit 取樣（ADC 左對齊、只讀 ADRESH），只需 256 B |
| CPU | Timer0 每 50 µs（400 個指令週期）中斷一次，五聲道迴圈佔用比例未量測 | 在 ISR 進出時拉高／拉低一支空腳，用示波器或電表量佔空比 |
| 取樣準確度 | pitch 原型在主迴圈輪詢 Timer2，會被 50 µs 中斷打斷，取樣時間不均 | 改用 Timer3 + CCP2 特殊事件觸發，由硬體定時啟動 ADC |
| ADC 時脈 | 原型已於 32 MHz 改設為 `ADCON2 = 0x8E`（`Fosc/64`，`TAD = 2 µs`，高於下限 0.7 µs） | 整合時沿用 `Fosc/32` 或 `Fosc/64` |
| TFT 更新 | 500 kHz 下全螢幕約 1 秒；選單只在播放前後繪製，選曲長名稱才定時滑動 | 播放時避免持續重畫；後續加入更多動態畫面時再量測影響 |
| 兩個七段顯示器 | 目前選單改由 TFT 顯示；七段方案尚未整合 | 若後續仍要加七段，需另配腳位或使用 74HC595 |
| 藍牙接收 | SD 寫一個區塊可能花數十到數百 ms，期間 UART 只有 2 byte 緩衝 | 每收滿 512 B 回覆一次 ACK 再傳下一塊，接收用中斷搭配環形緩衝 |

v2.0 藍牙歌曲傳輸使用 SD 已寫入區塊作播放前緩衝（門檻 4096 B），不是在 PIC RAM 配置 4 KiB。HC-05 經電平轉換接 RC6/RC7，與 SD/TFT 的 SPI 腳及五個蜂鳴器腳沒有新衝突；TM1637 獨立測試仍暫借 RD0/RD1，不能按原接法直接加入播放器。
