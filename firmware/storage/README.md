# PIC18F4520 microSD 獨立測試：寫入與讀回比對

這個測試原始碼放在 `firmware/storage/`，複製到自己的 MPLAB 專案中使用。`test_sd.c` 以 PIC18F4520 的 MSSP SPI 初始化 microSD，先讀取第 0 個 512-byte 區塊，再覆寫測試資料並讀回逐 byte 比對。**會破壞原本的分割表／檔案系統；只能使用可清空的測試卡。**成功或失敗用原本接在 RD0 的無源蜂鳴器提示。程式已用 XC8 v3.00 編譯，且實機已確認寫入後讀回比對成功。

## 第一步：確認模組供電

使用者照片中的模組印有 `CS、SCK、MOSI、MISO、VCC、GND`，板上可見穩壓器與 14 腳介面晶片。先**拔掉 microSD 卡、不接四條訊號線**，只把模組 `VCC` 接穩定 5 V、`GND` 接 PIC 共地。用萬用表量模組穩壓器輸出是否約 3.3 V；若無法確認量測點，先不要上電，改由模組晶片標示或賣家規格確認。

## 第二步：接 SPI（PIC18F4520 40-pin DIP）

| 模組腳位 | PIC 腳位 | DIP 腳號 |
| --- | --- | ---: |
| `CS` | `RC2`，程式控制片選 | 17 |
| `SCK` | `RC3/SCK` | 18 |
| `MOSI` | `RC5/SDO`，PIC 輸出到卡 | 24 |
| `MISO` | `RC4/SDI`，卡輸入到 PIC | 23 |
| `VCC` | 穩定 5 V | PIC 的 VDD 為 11、32 |
| `GND` | 共地 | PIC 的 VSS 為 12、31 |

原本的無源蜂鳴器保留在 `RD0`（DIP 腳 19），用於結果提示。接線時模組標示的 `MOSI/MISO` 是以**模組**為中心，請照表接，勿互換。先只接這一個 SPI 模組，線盡量短。

模組能接受 5 V 訊號，只代表 PIC 輸出接到模組輸入的方向可行；仍需確認模組 `MISO` 輸出高電位。若 PIC 使用 5 V 供電，而模組 `MISO` 只有 3.3 V，PIC `RC4/SDI` 的高電位判定可能不可靠。可先照表接線做只讀測試；若無法初始化，先量測 `MISO` 電壓，再考慮在 `MISO` 與 `RC4` 間加入以 5 V 供電的 74HCT125 等緩衝器。不要把 5 V 直接接到 microSD 卡接點。

## 第三步：燒錄寫入測試程式

將 `test_sd.c` 複製到自己的 MPLAB 專案，確認同時只編譯這一支含 `main` 的測試程式，再 Clean and Build / Make and Program Device。此程式使用內部 8 MHz 時脈，SPI 初始化速度為 125 kHz。插入 microSD 卡並重設 PIC。

- **每約兩秒一個長音**：第 0 區塊寫入成功，且讀回的 512 byte 全部正確。MPLAB Debug Watch 可看 `sd_status == 0`、`sd_high_capacity` 和 `sd_sector0[0..511]`。
- **每約兩秒一組短音**：短音數量等於 `sd_status`，指出失敗階段：1=`CMD0`、2=`CMD8`、3=`ACMD41`、4=`CMD58`、5=`CMD16`、6=`CMD17`、7=等待資料區塊、8=`CMD24`、9=卡片拒絕寫入、10=寫入忙碌逾時、11=讀回內容不符。

本測試每次重設都會再次覆寫第 0 區塊。通過後只證明原始區塊讀寫可用，**不代表 FAT32 檔案系統或歌曲檔案儲存已實作**。要再拿這張卡給電腦正常存檔，需重新建立分割表並格式化。

參考：[PIC18F4520 SPI 腳位與 MSSP](https://ww1.microchip.com/downloads/en/devicedoc/39631e.pdf#page=163)、[Microchip SD SPI 初始化與原始區塊](https://onlinedocs.microchip.com/oxy/GUID-F9FE1ABC-D4DD-4988-87CE-2AFD74DEA334-en-US-3/GUID-48879CB2-9C60-4279-8B98-E17C499B12AF.html)。

