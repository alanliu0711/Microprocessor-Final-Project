# PIC18F4520 藍牙多蜂鳴器播放器與直笛遊戲

## 專案目標

以一顆 PIC18F4520 為主要控制器。主機把 MIDI 轉成 byte 事件，再經藍牙單向傳給 PIC；PIC 使用多個蜂鳴器播放多軌音樂。播放模式預計能從裝置曲庫選歌，或接收新歌並同時播放、保存。兩個七段顯示器在選歌時顯示檔名開頭兩個字元，按鍵可切歌與確認播放。

遊戲模式也在目前目標內：選一首歌後，系統以麥克風偵測直笛音高，和目標音比較並計分；兩個七段顯示器分別呈現正確音高與偵測音高。遊戲如何和音樂播放共用單顆 PIC，仍需實作驗證。

藍牙目前規劃為主機到 PIC 單向傳輸。PIC 的 UART 連藍牙模組，不以 UART 線連電腦，也不規劃 PIC 回傳資料。

## 目前進度

| 元件 | 現況 |
| --- | --- |
| 單 PIC 韌體 | [MPLAB X 專案](mplab/final_project.X/) 是 PIC18F4520 五聲道蜂鳴器播放測試，含內嵌歌曲與移調、速度、顫音、暫停控制。`test_sound.c` 是目前設定的編譯來源；`test.c` 是未納入建置的另一版本。 |
| MIDI 轉譯 | `tools/translate.py` 將 MIDI 分配到多個邏輯聲道，輸出四 byte 事件資料；目前仍是試驗格式，未與 PIC 韌體或藍牙接收協定整合。 |
| 電腦播放模擬 | `tools/play_sim.py` 可用電腦音訊模擬多聲道與即時控制；目前不是 PIC 實機播放。 |
| 麥克風音高工具 | [`pitch_detection/`](pitch_detection/README.md) 是 PIC18F4520 + MAX4466 的獨立音高量測工具，可作為遊戲模式的前期參考，尚未整合進主播放器。 |
| 藍牙、曲庫與顯示介面 | 尚未整合；藍牙模組、儲存方式、歌曲命名與顯示字元編碼仍需定義。 |
| 遊戲模式 | 已列入目前專案目標；麥克風音高比較、計分、雙七段顯示及與播放共用單 PIC 尚未整合驗證。 |

## 目錄

| 路徑 | 用途 |
| --- | --- |
| `mplab/final_project.X/` | 單 PIC 五聲道蜂鳴器播放測試與 MPLAB X 設定 |
| `tools/` | 主機 MIDI 轉譯、JSON 轉 C 陣列、桌面播放模擬與範例資料；使用方式見 [`tools/README.md`](tools/README.md) |
| `tools/output/` | 範例歌曲轉譯輸出 JSON 與 C 陣列文字 |
| `pitch_detection/` | 獨立麥克風收音與音高量測程式、瀏覽器監看頁面 |

## 主機端試驗

在 `tools/` 目錄執行轉譯器，提供 MIDI 檔案路徑與蜂鳴器聲道數：

```powershell
python translate.py midi/love-story.mid 5
```

輸出預設放在 `tools/output/`。播放模擬器使用轉譯後的 JSON：

```powershell
python play_sim.py output/love-story.json
```

這些腳本依賴 `mido`、`numpy`、`sounddevice`；藍牙傳輸程式碼另依賴 `pyserial`。主機工具輸出格式仍屬試驗，不能視為已和 PIC 韌體相容。

## MPLAB X

在 MPLAB X IDE 開啟 `mplab/final_project.X/`。目前專案設定使用 PIC18F4520 與 XC8，編譯來源是 `test_sound.c`。`test.c` 保留作版本參考，並未加入目前專案建置。

單 PIC 測試仍缺藍牙收歌、歌曲保存與選擇、雙七段顯示器、麥克風遊戲整合。`test_sound.c` 中歌曲標頭聲道數也需與實際事件資料對齊。此 repo 尚未驗證新整合專案的建置或實機行為。
