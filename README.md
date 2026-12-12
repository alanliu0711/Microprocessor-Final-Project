# PIC18F4520 藍牙／SD 五聲道音樂播放器

**v2.0 的播放器已實機測試；目前主分支另加入待完整上板驗證的直笛遊戲。** 單顆 PIC18F4520 接收主機透過 HC-05 傳來的歌曲事件，一邊寫入 microSD，一邊以五個無源蜂鳴器播放。也可從 SD 曲庫選歌、播放或刪除。TFT 顯示模式、歌名、播放狀態與即時效果。先前的異常音已確認是蜂鳴器接線問題。

**直笛遊戲已整合進同一份韌體**（模式選單 `GAME`）：吹奏時即時辨識音高、判分，TFT 顯示卡拉 OK 式預告音條，TM1637 顯示分數，詳見 [GAME_GUIDE.md](GAME_GUIDE.md)。`firmware/pitch_detection/` 是獨立音高辨識原型。`firmware/bluetooth_test/` 保留 HC-05／TM1637 獨立測試紀錄，正式版同時使用 TFT 與遊戲分數用的 TM1637。

## 使用

1. 將整個 `firmware/music_player/` 放進同一個 MPLAB X PIC18F4520 專案（XC8 4.00、`-O2`），Source Files 加入 `music_player.c`、`game_core.c`、`pitch_engine.c`、`audio_capture.c`、`score_display.c` 這 5 支 `.c`，`.h` 放同目錄即可。不加巨集直接建置就是正式版；詳見[播放器說明](firmware/music_player/README.md)。
2. 依 [PINS.md](PINS.md) 接線並燒錄，按 RB2 進入模式選單。
3. 選 **SD CARD** 可選歌、播放與刪除。選 **BLUETOOTH** 後等待 `WAIT PC`，在主機端使用已配對 HC-05 的**傳出 COM 埠**：

   ```powershell
   cd tools
   python translate.py midi/star.mid 5
   python send_song_bt.py output/star.json --port COM8
   ```

   `COM8` 僅是例子。主機依賴：`python -m pip install mido pyserial`。同名不同內容的歌會被拒絕；可先從 SD 刪除舊曲，或用 `--name 新名稱`。

| 畫面 | RB0 | RB1 | RB2 | RC0 |
| --- | --- | --- | --- | --- |
| 歡迎 | — | — | 開始 | — |
| 模式選單 | 上一項 | 下一項 | 確定 | — |
| SD 選歌 | 上一首 | 下一首 | 短按播放；長按約兩秒進入刪除確認 | 返回 |
| 刪除確認 | — | — | 確認刪除 | 取消 |
| 播放中 | 單擊升調／雙擊降調 | 單擊加速／雙擊減速 | 單擊顫音／雙擊切換占空比 | 短按暫停／繼續；長按約兩秒終止 |

每首歌結束、終止或播放出錯後，效果恢復預設值。播放畫面顯示移調、速度、顫音、占空比和播放／暫停狀態。詳細操作、SD 格式、續傳和錯誤碼見 [播放器說明](firmware/music_player/README.md)。遊戲接線、操作和建置限制見 [遊戲說明](GAME_GUIDE.md)。

## 資料流與限制

`MIDI → tools/translate.py → JSON → tools/send_song_bt.py → HC-05 → PIC → microSD → 五聲道播放`。歌曲是四 byte 事件流；PIC 將 A3 以下的音提高八度以避開蜂鳴器低頻雜音。目前所有聲道採相同占空比。轉譯器會合併 MIDI 裡同時間、同音高的重複事件。

SD 使用專用的 `PMS1` **原始區塊格式，並非 FAT**；電腦不能當一般檔案讀取。目錄最多 12 首；刪除只移除目錄項，新歌優先使用足夠大的空洞。藍牙傳輸達 4096 byte 已寫入資料後開始播放；斷線時可播放已緩衝部分，用盡則停音顯示 `BUFFERING`，重連後續傳。斷電會失去未完成傳輸，未提交的歌不會出現在曲庫；**目錄只有單一副本，目錄寫入時斷電仍可能損壞曲庫**。

## 目錄

| 路徑 | 內容 |
| --- | --- |
| [`firmware/music_player/`](firmware/music_player/) | 正式播放器韌體與詳細說明 |
| [`tools/`](tools/) | MIDI 轉譯、藍牙傳歌、桌面試聽與範例歌曲 |
| [`firmware/pitch_detection/`](firmware/pitch_detection/) | 獨立的音高辨識實驗；遊戲使用 `music_player/` 內的整合模組 |
| [`firmware/bluetooth_test/`](firmware/bluetooth_test/) | HC-05／TM1637 獨立硬體測試紀錄 |
| [PINS.md](PINS.md) | 正式版腳位與 SPI 共用接線 |
