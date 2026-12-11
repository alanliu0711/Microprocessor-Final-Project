# PIC18F4520 五聲道蜂鳴器播放器

目前韌體的主要整合測試位於 [`firmware/music_player/`](firmware/music_player/)：PIC18F4520 會把 `stupid-song` 的轉譯事件寫入 microSD，讀回驗證後，從 SD 每次讀取一個 512-byte 區塊並驅動五個無源蜂鳴器。已確認的實機基礎包括五聲道播放，以及 SD 原始區塊讀寫；**新整合版尚待實機驗證**。

## 現有流程

```text
MIDI → tools/translate.py → tools/output/*.json
     → tools/json_to_c_test.py → C 陣列
     → firmware/music_player/stupid_song_data.h
     → PIC 寫入 SD、驗證、從 SD 串流播放
```

目前歌曲陣列編進韌體，首次啟動時寫入 SD。透過藍牙接收歌曲並寫入SD仍待整合。`stupid-song` 共 3,351 筆四 byte 事件（13,404 byte）。播放事件為 `[延遲高位, 延遲低位, 聲道／命令, MIDI 音符]`；延遲單位為毫秒，聲道為 1～5，音符 0 表示停音，`0xFD` 為標頭，`0xFE` 為曲終。

## 硬體與控制

完整腳位、計時器分配與單顆 PIC 整合評估見 [`PINS.md`](PINS.md)；**改動腳位前請先更新該表**。

- RD0～RD4：五個無源蜂鳴器。
- RC2/RC3/RC5/RC4：SD 模組的 CS/SCK/MOSI/MISO；詳見 [播放器接線與測試說明](firmware/music_player/README.md)。
- 1.8 吋 SPI TFT（ST7735，3.3 V）：與 SD 共用 RC3/RC5，DC=RD6、RES=RD7、CS 改接 RD5（新接法待實測），訊號經 BSS138 電平轉換器；詳見 [螢幕測試說明](firmware/tft_test/README.md)。
- RB0：單擊升調、雙擊降調；RB1：單擊加速、雙擊減速；RB2：單擊切換顫音、雙擊切換占空比；RC0：短按暫停／繼續、長按約兩秒終止。新按鍵配置已編譯，仍待實機驗證。

PIC 以當下發聲最高的音符判斷主聲部；低於或等於 A3 的音逐八度上移以避開蜂鳴器易炸音的低頻。直接換音加入 20 ms 靜音。曲終或讀完資料後關閉蜂鳴器，不自動循環。

## SD 儲存現況

第 0 區塊是 `PMS1` 歌曲目錄，記錄名稱、開始區塊、長度與下一個可寫區塊；歌曲資料從第 1 區塊起存放。已存在的同名 `stupid-song` 直接讀取，不再寫入。新歌規劃從目錄記錄的下一個空位寫入，並檢查卡片容量。這是供韌體使用的**原始區塊格式**，不是 FAT；電腦無法直接把它當作一般檔案開啟。目錄目前只有單一副本，寫入途中斷電可能使它損壞。詳見 [格式與操作](firmware/music_player/README.md)。

## 藍牙與七段顯示器獨立測試

- 雙向通訊實測使用HC-05與PIC18F4520，UART 9600 baud、8N1。指令間隔500毫秒，`PING`、`PINK`、`PING`分別收到`PONG`、`ERR`、`PONG`。
- 七段顯示指令原型實測確認`SHOW 1234`顯示`1234`，`SHOW 0042`顯示`0042`。`SHOW ABCD`回覆`ERR`並維持`0042`。接線、燒錄和測試方式見[HC-05與TM1637測試](firmware/bluetooth_test/README.md)。

## 目錄

| 路徑 | 用途 |
| --- | --- |
| [`firmware/music_player/`](firmware/music_player/) | 主要韌體：SD 讀寫、五聲道播放、目前測試歌曲。 |
| [`firmware/tft_test/`](firmware/tft_test/) | 1.8 吋 TFT 獨立點亮測試：實機顯示已確認（顏色、方向、文字、計數器）；尚未整合。 |
| [`firmware/pitch_detection/`](firmware/pitch_detection/) | 獨立麥克風音高辨識原型，尚未整合進遊戲。 |
| [`firmware/bluetooth_test/`](firmware/bluetooth_test/) | HC-05短指令收發與TM1637顯示原型，兩項均已獨立實測。 |
| [`tools/`](tools/) | MIDI 轉譯、C 陣列產生、桌面試聽與歌曲資料。 |

此 repo 不包含 MPLAB `.X` 專案。將 `firmware/music_player/` 中的 `.c`、`.h` 複製到自己的 MPLAB 專案；同時只編譯一支含 `main` 的 `.c`。

## 後續工作

預計維持單顆PIC18F4520。接下來要完成藍牙曲目傳輸與SD寫入、SD曲庫選擇，並把顯示和直笛音高比對整合進播放器。主機轉譯事件與SD目錄可供後續整合。

TFT 螢幕已在 [`firmware/tft_test/`](firmware/tft_test/) 單獨實測可正常顯示，下一步拆成驅動檔；螢幕 CS 已規劃為 RD5，播放器及 TFT 測試程式已避免在共用接線時同時選取 SD 與 TFT；新接法仍待實機驗證。
