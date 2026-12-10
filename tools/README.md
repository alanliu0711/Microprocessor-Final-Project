# 主機端 MIDI 試驗工具

這裡放 MIDI 轉譯、資料格式轉換與桌面播放模擬。工具目前各自是試驗程式，輸出格式尚未和 `mplab/final_project.X/` 的韌體整合成正式協定。

## 檔案

- `translate.py`：以 `mido` 讀 MIDI，分配多個邏輯聲道並輸出四 byte 事件 JSON；程式也包含藍牙序列埠傳送試驗，尚未在正式系統驗證。
- `json_to_c_test.py`：將事件 JSON 轉成 C 陣列文字，供嵌入式測試參考。
- `play_sim.py`：用 `numpy`、`sounddevice` 產生桌面多聲道播放模擬，支援即時移調、速度、顫音、方波佔空比與暫停。
- `midi/`：範例 MIDI 輸入。
- `output/`：範例 JSON 與 C 陣列輸出；保留作為轉譯結果參考。

## 使用方式

請以此 `tools/` 資料夾作為工作目錄：

```powershell
python translate.py midi/love-story.mid 5
python play_sim.py output/love-story.json
python json_to_c_test.py output/love-story.json
```

轉譯器會將 JSON 寫入 `output/`；C 陣列轉換器也將文字檔寫入 `output/`。需安裝 `mido`、`numpy`、`sounddevice`；藍牙序列傳送路徑需 `pyserial`。

## 限制

這些工具是主機端功能試作，不代表已經能透過藍牙把歌曲送入 PIC。事件格式、聲道上限、歌曲名稱、錯誤檢查、單向傳輸中斷處理及韌體接收方式仍須共同定義。請先在模擬環境確認轉譯結果，再進行韌體整合。
