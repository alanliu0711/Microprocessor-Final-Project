# 單板音高辨識與即時量測工具（`pitch_detection/`）

> 這是舊原型的獨立收音／除錯工具，使用 USB-TTL UART 連接電腦；不代表正式產品必須使用有線 UART，也尚未整合到藍牙播放器或遊戲流程。整體目標見 [`../docs/PROJECT_SCOPE.md`](../docs/PROJECT_SCOPE.md)。

這套工具用來單獨測試 **PIC18F4520 + MAX4466 類比麥克風模組** 的收音振幅、削波與 YIN 音高辨識效果，可獨立燒錄並透過電腦網頁即時檢視音高曲線與原始 ADC 波形。

## 檔案說明

- `pitch.c`：獨立可燒錄的收音端測試韌體（PIC18F4520 內部 **8 MHz**、`AN0` 16 kHz 取樣、單輪 YIN 126–2400 Hz、UART `57600 baud / 8N1` 輸出）。
- `waveform.html`：離線網頁即時監看工具（使用桌面版 Chrome / Edge 的 Web Serial API），顯示最近 4 秒的 0–2400 Hz 音高曲線；若將 `pitch.c` 內的 `PITCH_DEBUG_WAVEFORM` 改為 `1` 重新燒錄，也會一併顯示 256 筆原始 ADC 波形與 dBFS 相對音量條。

## 接線方式（DIP-40）

- `MAX4466 VCC` → 穩定 5 V，`GND` → 共地
- `MAX4466 OUT` → PIC 第 2 腳（`RA0 / AN0`）
- PIC 第 25 腳（`RC6 / TX`）→ USB 轉 TTL 的 `RX`（確認支援 5 V 邏輯，且與 PIC 共地；本工具僅使用 TX）

## 使用步驟

1. 在 MPLAB X 建立 PIC18F4520 + XC8（`-O2`）專案並加入本資料夾的 `pitch.c`（專案路徑建議全英文），建置後以 PICkit 燒錄。
2. 關閉其他佔用 COM 埠的序列埠終端程式。
3. 用電腦版 Chrome / Edge 直接開啟 `waveform.html`，點選「連接 USB 轉 TTL」並選取對應 COM 埠（自動以 `57600 baud, 8N1` 連線）。
4. 先用固定音高（如 440 Hz、523 Hz、1046 Hz）再換實際直笛測試，微調 MAX4466 背面增益旋鈕，直到一般吹奏穩定顯示 Hz 且用力吹不出現 `CLIP`。

## 驗證狀態

- XC8 v4.00（`-O2`）建置通過：Program `2000/32768 bytes (6.1%)`、Data `849/1536 bytes (55.3%)`。
- 16 kHz 單輪 YIN（126–2400 Hz）已完成 MPLAB 模擬器驗證；實體直笛增益與門檻可透過本工具現場調校。
