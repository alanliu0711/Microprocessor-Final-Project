# 主機端歌曲工具

主機先將 MIDI 轉成四 byte 事件 JSON，再經 HC-05 藍牙序列埠傳給 PIC。正式播放器不使用 C 陣列貼歌測試。

| 路徑 | 用途 |
| --- | --- |
| `translate.py` | MIDI → 1～5 聲道 JSON；合併同一時間、同一音高的重複開音／關音事件 |
| `send_song_bt.py` | 分包傳送、CRC16、偏移量確認與斷線後續傳 |
| `play_sim.py` | 電腦端試聽事件流；需 `numpy`、`sounddevice` |
| `game_preview.py` | 預覽遊戲目標音與得分片段，可輸出 CSV |
| `build_game_sim.py`、`game_sim_template.html` | 產生電腦版 TFT 遊戲模擬頁面 |
| `build_pic18.py`、`make_flash_song.py` | 建置 PIC 正式版／無 SD 短歌測試版 |
| `pack_card.py` | 以現行 PMS1 格式建立本機 `.img` 曲庫映像；不會操作實體 SD 卡 |
| `midi/` | 範例原始 MIDI |
| `output/` | 已轉譯的範例 JSON；重新轉譯會覆蓋同名 JSON |

在 `tools/` 目錄執行：

```powershell
python -m pip install mido pyserial
python translate.py midi/star.mid 5
python send_song_bt.py output/star.json --dry-run
python send_song_bt.py output/star.json --port COM8
```

PIC 應先進入 `BLUETOOTH` 並顯示 `WAIT PC`。`COM8` 請換成 Windows 配對 HC-05 後顯示的**傳出**連接埠。曲庫若已有同名但內容不同的歌，先在 PIC 的 SD 選單刪除舊歌，或在傳送命令加 `--name 另一名稱`。斷線重連由同一次執行的腳本處理；PIC 斷電後未完成工作階段不會保留。

`translate.py` 另外保留早期直接從主機串列埠送事件的試驗模式；正式流程使用 `send_song_bt.py`。詳細協定與 SD 曲庫格式見 [播放器說明](../firmware/music_player/README.md)。

在電腦上檢查曲庫排列，可執行 `python pack_card.py demo.img output/star.json output/love-story.json`。新檔第 0 區塊是 PMS1 目錄，之後依序放歌曲資料；此工具只建立檔案，不直接寫入 microSD，也不代表正式韌體改用 FAT。
