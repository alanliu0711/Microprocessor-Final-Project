# 單板音高辨識與即時量測工具

這是 PIC18F4520 + MAX4466 麥克風的獨立收音與音高測試工具。目前專案目標包含直笛遊戲，因此這份工具可作為麥克風輸入與音高估測的參考；它尚未整合進主播放器、計分流程或雙七段顯示器。

## 檔案

- `pitch.c`：PIC18F4520收音端測試韌體，內部32MHz（8MHz內部振盪器＋4x PLL，`OSCCON=0x70`、`OSCTUNEbits.PLLEN=1`）、AN0以16kHz取樣（Timer2、`ADCON2=0x8E`即Fosc/64、TAD=2us）與單輪YIN音高估測（126–2400Hz），UART以57600 baud（`SPBRG=138`）輸出除錯資料。
- `waveform.html`：使用桌面版 Chrome／Edge Web Serial API 的離線監看頁面，顯示音高曲線與可選的 ADC 波形。

## 接線（DIP-40）

- MAX4466 VCC 接穩定 5 V，GND 共地。
- MAX4466 OUT 接 PIC 第 2 腳（RA0／AN0）。
- PIC 第 25 腳（RC6／TX）接 USB-TTL 的 RX；確認邏輯電壓相容並共地。此測試工具使用序列埠輸出除錯資料，這不代表正式播放器要以 UART 線連接電腦。

## 使用

在 MPLAB X 建立 PIC18F4520 + XC8 專案並加入 `pitch.c`，建置、燒錄後以固定音高或直笛測試。關閉其他占用序列埠的程式，再用桌面 Chrome／Edge 開啟 `waveform.html` 並選擇 USB-TTL COM 埠（57600 baud、8N1）。

已通過XC8 v4.00（`-O2`）建置，並透過MPLAB X IDE Debug模式搭配USB-TTL（COM12）與`waveform.html`驗證可正常接收資料。脫離Debug獨立執行與`MCLRE`設定（目前維持預設`MCLRE=ON`，脫離燒錄器獨立供電時Pin 1需上拉至VDD）留待後續處理；真實直笛環境的增益與門檻亦仍需持續實測。此工具不是整體遊戲功能已完成的證明。
