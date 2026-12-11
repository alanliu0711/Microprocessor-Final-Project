# PIC18F4520 多聲道蜂鳴器播放器

本專案目前完成一個**非藍牙的五聲道播放測試流程**：主機將 MIDI 轉成四 byte 歌曲事件，再將產生的 C 陣列放入 `firmware/playback/test_song.h`；PIC18F4520 從程式記憶體讀取事件，驅動五個無源蜂鳴器。主機轉譯與 PIC 播放使用相同的事件格式，已用多首歌曲進行實機聽測。歌曲播完後停止，重新燒錄或重設才會再播放。

microSD 模組的原始區塊讀寫已完成獨立實機測試。藍牙接收、歌曲檔案管理與選曲、雙七段顯示器，以及直笛遊戲仍是後續工作。

## 目前完成的測試流程

```text
MIDI 檔 → tools/translate.py → output/*.json
         → tools/json_to_c_test.py → output/*_c_array.txt
         → 放入 firmware/playback/test_song.h
         → MPLAB X 編譯、燒錄 → PIC18F4520 五個蜂鳴器
```

目前轉成 `firmware/playback/test_song.h` 仍需手動貼入 C 陣列；這是測試階段的非藍牙整合。`tools/output/` 保留各首歌曲的 JSON 與 C 陣列結果供比較，`tools/midi/` 保留原始 MIDI。

### 播放器現況

- 五個蜂鳴器由 `RD0`～`RD4` 輸出，Timer0 名目節拍為 50 µs，Timer1 處理事件時間與按鍵節拍。
- PIC 以當下發聲的最高 MIDI 音符作為主聲部，預設方波占空比 50%；其餘聲部預設 20%。這是聽感測試用的主聲部判斷，不保證符合每首歌的原始編曲。
- 為避開目前蜂鳴器容易炸音的低頻，A3（MIDI 57）及以下的輸出音高逐八度上移。直接換音時加入 20 ms 靜音；明確停音事件仍決定長音結束時間。
- 按鍵已簡化為四顆：`RB0` 單擊升調／雙擊降調、`RB1` 單擊加速／雙擊減速、`RB2` 單擊顫音／雙擊調整占空比、`RC0` 短按暫停或繼續／長按約兩秒終止。新按鍵配置已編譯，仍待實機測試。
- 目前測試曲位於 [`firmware/playback/test_song.h`](firmware/playback/test_song.h)。曲終事件或讀完陣列後，蜂鳴器關閉，程式停在結束狀態，不會自動循環。

## 目錄

| 路徑 | 用途 |
| --- | --- |
| [`firmware/playback/`](firmware/playback/) | 五聲道播放器與測試歌曲。 |
| [`firmware/storage/`](firmware/storage/) | microSD 原始區塊讀寫測試與接線說明。 |
| [`tools/`](tools/) | MIDI 轉譯、C 陣列產生、桌面播放模擬及歌曲測試資料。 |
| [`firmware/pitch_detection/`](firmware/pitch_detection/) | 獨立的麥克風與音高辨識原型；尚未與播放器整合。 |

SD 卡測試已實機確認：第 0 區塊可寫入，且讀回的 512 byte 全部吻合。這會覆寫卡片原有分割資訊；詳見 [SD 卡測試說明](firmware/storage/README.md)。目前尚未實作檔案系統與歌曲儲存格式。

## 如何換歌測試

在 `tools/` 資料夾執行：

```powershell
python translate.py midi/green_flower_china.mid 5
python json_to_c_test.py output/green_flower_china.json
```

將 `output/green_flower_china_c_array.txt` 的 `const uint8_t test_song_stream[]` 陣列替換到 `firmware/playback/test_song.h`，保留標頭的 include guard；再把 `test_sound.c` 與 `test_song.h` 複製到自己的 MPLAB 專案中編譯、燒錄。此 repo 不存放 `.X` 專案設定；新增功能測試會在 `firmware/` 下建立獨立資料夾與 `.c` 原始碼。主機端桌面試聽可用 `python play_sim.py output/green_flower_china.json`。工具細節見 [tools/README.md](tools/README.md)。

## 歌曲事件格式

每筆事件為四個 byte：`[延遲高位, 延遲低位, 聲道／命令, MIDI 音符]`。延遲單位為毫秒；聲道 `1`～`5`，音符 `0` 表示該聲道停音。`0xFD` 是標頭命令，`0xFE` 是曲終命令。轉譯器目前用動態聲道分配，最高音的主聲部判斷由 PIC 在播放時進行。

## 後續整合

最終目標仍是單顆 PIC18F4520：使用者選擇從曲庫播放，或從藍牙接收新歌並播放、儲存；以兩個七段顯示器呈現選曲資訊。遊戲模式預計用麥克風辨識直笛音高、比對歌曲並計分。這些功能尚未實作。藍牙接入時可沿用歌曲事件與發聲邏輯，但仍需加入接收緩衝、播放排程、儲存格式與傳輸錯誤處理。
