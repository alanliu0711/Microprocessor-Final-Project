# 單 PIC 整合開發版

目前版本請讀 [完整交接](PROJECT_GUIDE.md) 與 [遊戲設定](GAME_GUIDE.md)。下列內容是基線播放器的實機紀錄。

# PIC18F4520 五聲道蜂鳴器播放器

第一個實機可用版本已整合 **TFT 選單、microSD 曲庫、五聲道蜂鳴器播放與共用按鈕**。使用者從歡迎畫面進入模式選單，選擇 SD 歌曲後從卡片逐區塊讀取並播放；曲終或長按停止會返回模式選單。整合流程已由專案使用者於 2026-12-12 實機確認。

遊戲與藍牙目前是整合選單中的預留模式，尚未實作。另有獨立實測的 HC-05 通訊與 TM1637 顯示原型，尚未接入這支播放器。這個版本使用單顆 PIC18F4520；repo 只存原始碼，不包含 MPLAB `.X` 專案。

## 操作

| 畫面 | RB0 | RB1 | RB2 | RC0 |
| --- | --- | --- | --- | --- |
| 歡迎畫面 | — | — | 開始 | — |
| 模式選擇 | 上一個 | 下一個 | 確定 | — |
| SD 選歌 | 上一首 | 下一首 | 播放 | 返回模式 |
| 播放中 | 單擊升調、雙擊降調 | 單擊加速、雙擊減速 | 單擊顫音、雙擊占空比 | 短按暫停／繼續；長按約兩秒停止 |

模式選單有 `GAME`、`BLUETOOTH`、`SD CARD`。前兩者目前顯示 `COMING SOON`。SD 選歌一次顯示一首與序號；曲名過長時水平滑動。操作、錯誤顯示及 SD 格式見 [播放器說明](firmware/music_player/README.md)。

## 硬體

五個無源蜂鳴器接 RD0～RD4。SD 模組與 1.8 吋 ST7735 TFT 共用 RC3/SCK、RC5/MOSI，各自以 RC2、RD5 控制 CS；TFT 的 DC、RES 分別接 RD6、RD7。PIC 為 5 V、TFT 為 3.3 V，**所有通往 TFT 的訊號都須經電平轉換或合適分壓**；尤其 RD5→TFT CS 不能直接接 5 V，也不能接地。完整接線見 [PINS.md](PINS.md)。

## 歌曲與儲存

```text
MIDI → tools/translate.py → tools/output/*.json
     → tools/json_to_c_test.py → 四 byte 事件陣列
     → firmware/music_player/stupid_song_data.h
     → PIC 寫入 SD、讀回驗證、從 SD 逐區塊播放
```

目前內建的測試曲是 `stupid-song`，共 3,351 筆事件（13,404 byte）。事件格式為 `[延遲高位, 延遲低位, 聲道／命令, MIDI 音符]`。卡片第 0 區塊是 `PMS1` 曲目目錄；之後的區塊存歌曲事件。已存在的曲目直接讀取；新曲目從目錄記錄的下一個可寫區塊接續存放。這是供韌體使用的**原始區塊格式，不是 FAT**；電腦不能直接以一般檔案讀取。目錄目前只有單一副本，寫入時斷電可能使目錄損壞。

播放器目前用最高音判斷主聲部，並將低於或等於 A3 的音逐八度上移，以避開蜂鳴器易炸音的低頻。主機轉譯與 PIC 播放的現有流程已可接續使用。主機工具詳見 [tools/README.md](tools/README.md)。

## 專案目錄

| 路徑 | 用途 |
| --- | --- |
| [firmware/music_player/](firmware/music_player/) | 已整合的 TFT、SD、五聲道播放器與目前歌曲。 |
| [firmware/pitch_detection/](firmware/pitch_detection/) | 獨立麥克風音高辨識原型；遊戲模式尚未整合。 |
| [firmware/bluetooth_test/](firmware/bluetooth_test/) | HC-05 短指令收發與 TM1637 顯示的獨立實測原型；尚未整合。 |
| [tools/](tools/) | MIDI 轉譯、C 陣列產生、桌面試聽與測試歌曲。 |
| [PINS.md](PINS.md) | PIC 腳位、電平轉換與周邊資源。 |

將 `firmware/music_player/` 的 `.c` 與 `.h` 複製到自己的 MPLAB PIC18F4520 專案，並確保只編譯這一支含 `main` 的 `.c`。

## 下一階段

HC-05 短指令與 TM1637 顯示已在[獨立原型](firmware/bluetooth_test/README.md)實測；藍牙接收整首歌曲、透過介面新增曲目、直笛音高比對與遊戲計分尚未實作。正式藍牙接收後，可移除韌體內建的測試歌曲陣列，騰出程式空間。SD 目錄與歌曲事件格式可作為後續功能的基礎。
