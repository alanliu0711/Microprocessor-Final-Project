# 主機端歌曲工具

主機先將 MIDI 轉成四 byte 事件 JSON，再經 HC-05 藍牙序列埠傳給 PIC。正式播放器不使用 C 陣列貼歌測試。

| 路徑 | 用途 |
| --- | --- |
| `translate.py` | MIDI → 1～5 聲道 JSON；合併同一時間、同一音高的重複開音／關音事件 |
| `send_song_bt.py` | 分包傳送、CRC16、偏移量確認與斷線後續傳 |
| `play_sim.py` | 在電腦試聽轉譯後的歌曲，需要 `numpy` 和 `sounddevice` |
| `build_pic18.py`、`make_flash_song.py` | 建置 PIC 正式版／無 SD 短歌測試版 |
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

詳細協定與 SD 曲庫格式見 [播放器說明](../firmware/music_player/README.md)。
