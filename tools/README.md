# 主機端歌曲工具

主機先將 MIDI 轉成四 byte 事件 JSON，再經 HC-05 藍牙序列埠傳給 PIC。正式播放器不使用 C 陣列貼歌測試。

| 路徑 | 用途 |
| --- | --- |
| `translate.py` | MIDI → 1～5 聲道 JSON；支援 `--melody-midi`／`--melody-track` 鎖定主旋律至 `ch 1`、伴奏分配至 `ch 2～N` |
| `send_song_bt.py` | 分包傳送、CRC16、偏移量確認與斷線後續傳 |
| `play_sim.py` | 在電腦試聽轉譯後的歌曲，需要 `numpy` 和 `sounddevice` |
| `build_pic18.py` | 用 XC8 驗證整合版編譯與程式容量 |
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

## 鎖定主旋律至 `ch 1`

韌體將 `ch 1`（RD0）定為專屬主旋律聲道、`ch 2～5`（RD1～RD4）定為伴奏聲道（純播放為主旋律 50%、伴奏 25%／12.5%／6.25%；GAME 模式為主旋律 25%、伴奏 12.5%，且目標音高與預告音條直接追蹤 `ch 1`）。單聲道曲目原本即在 `ch 1`；多聲道曲目請使用下列參數將主旋律鎖定於 `ch 1`：

- `--melody-midi <path>`：載入獨立提取的主旋律 MIDI 鎖定至 `ch 1`（單音），從主 MIDI 扣除對應的主旋律音符後，將其餘伴奏分配至 `ch 2～N`。
- `--melody-track <N>`：在單一 MIDI 內指定第 `N` 軌作為 `ch 1` 主旋律，其餘非打擊樂音軌分配至 `ch 2～N`。

範例（以 `xiaoxingyun.mid` 搭配 `xiaoxingyun_mel.mid` 轉譯為 5 聲道，或指定單檔音軌）：

```powershell
python translate.py midi/xiaoxingyun.mid 5 --melody-midi midi/xiaoxingyun_mel.mid
python translate.py midi/song.mid 5 --melody-track 1
```

詳細協定與 SD 曲庫格式見 [播放器說明](../firmware/music_player/README.md)。
