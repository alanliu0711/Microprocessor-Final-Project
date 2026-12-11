# 主機端 MIDI 工具

目前完成**非藍牙測試流程**：MIDI 轉成四 byte 歌曲事件 JSON，再產生 C 陣列。主機轉譯與 PIC 的事件格式相同；目前整合測試把 `stupid-song` 陣列放在 `firmware/music_player/stupid_song_data.h`，由 PIC 寫進 SD 並從 SD 播放。藍牙傳送選項只有主機端試驗，PIC 尚未實作接收。

## 檔案

- `translate.py`：讀取 MIDI，以動態分配方式產生 1～5 聲道事件 JSON；另保留尚未整合的序列埠傳送選項。
- `json_to_c_test.py`：將 JSON 轉成 `const uint8_t test_song_stream[]` 文字。
- `play_sim.py`：桌面播放模擬，可試聽歌曲事件與調整播放效果。
- `midi/`：原始 MIDI；`output/`：轉譯 JSON 與 C 陣列，保留各首測試曲資料。

## 使用

在 `tools/` 資料夾執行：

```powershell
python translate.py midi/green_flower_china.mid 5
python json_to_c_test.py output/green_flower_china.json
python play_sim.py output/green_flower_china.json
```

若要更換目前韌體測試曲，需更新 `../firmware/music_player/stupid_song_data.h` 的事件陣列，並處理 SD 目錄中的同名歌曲；詳見播放器 README。轉譯需安裝 `mido`，序列埠傳送試驗需 `pyserial`，桌面試聽需 `numpy`、`sounddevice`。

## 後續

藍牙接收、傳輸緩衝、錯誤檢查，以及 PIC 端歌曲儲存尚未整合；目前的主機軟體完成範圍限於非藍牙的轉譯與測試資料流程。
