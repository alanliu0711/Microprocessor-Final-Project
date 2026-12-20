# PIC18F4520 藍牙／SD 五聲道播放器與直笛遊戲

本專案以單顆 PIC18F4520 驅動五個無源蜂鳴器，整合 TFT 操作介面、microSD 曲庫、HC-05 藍牙傳歌，以及 MAX4466 麥克風音高辨識與計分。設計目標是以低成本發聲元件重現復古 8-bit／chiptune 風格，打造可自訂歌曲、可互動的音樂產品原型，探索未來小型化與商品化的可能性。現有實體採開放式雙框架機構，吊飾尺寸仍是後續設計目標。

**第一次使用請讀 [使用手冊.md](使用手冊.md)**，其中包含接線、MPLAB X 設定、燒錄、電腦傳歌、全部按鍵與除錯步驟。

[期末專題報告（PDF，10 頁）](docs/PIC_Music_Player_Final_Report.pdf) · [實機接線圖與腳位表](PINS.md)

## 實機成品與展示

<p align="center">
  <img src="hardware/enclosure_v4/photos/prototype_front.jpg" alt="PIC 音樂播放器 v4 實機正面，模組化面板、TFT、四顆操作按鍵及外接麥克風" width="460">
</p>

實機採 3D 列印的四格模組化面板。左上為 TFT，右上為四顆功能按鍵；左下置有乖乖，該區域延伸出的線材連接外接麥克風，供遊戲收音使用。

- [實機展示影片（YouTube）](https://www.youtube.com/watch?v=6vHOt7Qpgds)
- [機構設計、列印模型與尺寸](hardware/enclosure_v4/README.md)

## 功能與驗證狀態

| 功能 | 說明與狀態 |
| --- | --- |
| SD 播放 | 選歌、五聲道播放、刪歌；已完成實機測試 |
| 藍牙傳歌 | HC-05 9600 baud，分包確認、CRC、存卡、邊收邊播與斷線續傳；已完成實機測試 |
| 播放效果 | 升降調、加減速、顫音、占空比與暫停 |
| 直笛遊戲 | 選曲、四種音域、預告音條、音高提示、計分與結算；已完成實機遊戲測試 |
| 收音實測 | 成品以外接麥克風收音；團隊實測未發現蜂鳴器伴奏干擾音高辨識 |
| 結構設計 | 模組化 3D 列印雙框架、可替換面板、最終卡榫支腳 |
| 錯誤復原 | SD 讀取有限重試、錯誤碼及返回選單；藍牙 CRC、確認偏移及重連續傳 |
| 目前本機建置 | GitHub 來源 `06ac536` 已以 XC8 3.00 `-O2` 重新編譯並驗證 HEX |

## 最新編譯與資源使用

| 資源 | 使用 | 總容量 | 使用率 | 剩餘 |
| --- | ---: | ---: | ---: | ---: |
| Flash | 32,758 B | 32,768 B | 99.97% | 10 B |
| RAM | 1,406 B | 1,536 B | 91.54% | 130 B |

本次使用 XC8 3.00、PIC18F4520、`-O2` 編譯 GitHub `06ac536` 的四份 C 來源，成功連結並驗證 Intel HEX；編譯器報告 Flash 100.0%（四捨五入）。`tools/build_pic18.py` 驗證後自動清除暫存產物。舊的 XC8 4.00 容量紀錄為 Flash 31,788 B、RAM 1,392 B，來源與工具版本差異使數字不可直接當作本次結果。團隊已完成原型實機測試，本次另以 GitHub 最新來源重建確認容量。

## GitHub 儲存庫結構

```text
Microprocessor-Final-Project/
├─ firmware/
│  └─ music_player/          PIC18F4520 韌體、標頭與模組說明
├─ tools/
│  ├─ midi/                  MIDI 範例
│  ├─ output/                已轉譯的 JSON 歌曲
│  ├─ translate.py           MIDI 轉譯
│  ├─ send_song_bt.py        藍牙傳歌
│  ├─ play_sim.py            電腦端試聽
│  └─ build_pic18.py         韌體建置檢查
├─ hardware/
│  └─ enclosure_v4/         3D 列印零件、排版、歷史設計與實機照片
├─ README.md                 專案介紹與遊戲流程圖
├─ 使用手冊.md               接線、燒錄與操作
├─ PINS.md                   PIC 腳位與周邊接線表
└─ docs/                     期末專題報告 PIC_Music_Player_Final_Report.pdf
```

本機透過 MPLAB X 開啟的 `final_project.X` 有自己的目錄。若依本機配置將韌體放入 `src/`，MPLAB X 建置會使用該處的來源，並將 HEX 產生在 `dist/default/production/`。

## 建置與燒錄摘要

1. MPLAB X 開啟本機的 `final_project.X`，或新建專案並從 `firmware/music_player/` 加入程式。Device 選 PIC18F4520，Hardware Tool 選實際接上的 PICkit 4。
2. 使用 XC8 3.00 或原組員的 XC8 4.00、`-O2`；Source Files 加入最新 `music_player.c`、`game_core.c`、`pitch_engine.c`、`audio_capture.c`，所有標頭放在同一來源目錄。
3. 首次建置前確認編譯命令已帶入有效 DFP。以下為 DFP 路徑範例，請換成實際的 Windows 使用者及套件版本。

   ```text
   -mdfp=C:/Users/<Windows使用者>/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8
   ```

4. 執行 Clean and Build，確認 `BUILD SUCCESSFUL` 與容量未超限。
5. 依手冊接妥 ICSP、供電與共地，執行 Make and Program Device；確認燒錄與驗證完成。
6. 重新上電，按 RB2 進入選單。詳細步驟、電源選項與 HEX 路徑見使用手冊。

[播放器設計說明](firmware/music_player/README.md)與[遊戲設計說明](firmware/music_player/GAME_GUIDE.md) 記載模組細節，編譯時以實際使用的 XC8 版本及最新來源為準。

## 完整遊戲流程圖

下圖對應預設 SD＋藍牙＋遊戲組態。GAME 使用已存入 SD 的曲目；藍牙傳歌是獨立模式，並非在遊戲中同步接收。

```mermaid
flowchart TD
    Power["上電或重置"] --> Init["初始化時脈、GPIO、TFT、計時器與介面"]
    Init --> Welcome["顯示歡迎畫面"]
    Welcome -->|"RB2"| Menu{"主選單：RB0／RB1 選擇，RB2 確定"}
    Menu -->|"BLUETOOTH"| BT["等待電腦傳歌：WAIT PC"]
    BT --> Transfer["接收、驗證、寫入 SD；達門檻後邊收邊播"]
    Transfer -->|"完成或停止；失敗時顯示錯誤"| Menu
    Menu -->|"SD CARD"| Player["選曲、播放或刪除；RC0 返回"]
    Player --> Menu
    Menu -->|"GAME"| Catalog{"SD 目錄可讀且有歌曲？"}
    Catalog -->|"讀取失敗"| Error["顯示 SD ERROR 與代碼"]
    Catalog -->|"沒有歌曲"| Empty["顯示 NO SONGS；先到藍牙模式傳歌"]
    Error -->|"確認後返回"| Menu
    Empty -->|"確認後返回"| Menu
    Catalog -->|"有歌曲"| Song["RB0／RB1 選歌"]
    Song -->|"RC0"| Menu
    Song -->|"RB2 長按約 2 秒"| Delete{"刪除確認"}
    Delete -->|"RC0 取消"| Song
    Delete -->|"RB2 確認"| Deleted{"更新 SD 目錄"}
    Deleted -->|"成功且仍有歌曲"| Song
    Deleted -->|"刪除後無曲目"| Empty
    Deleted -->|"寫入失敗"| Error
    Song -->|"RB2 短按"| Select{"讀取所選曲目的目錄項"}
    Select -->|"失敗"| Error
    Select -->|"成功"| Range["選擇音域：C5–B6／C4–B5／C3–B4／C2–B3"]
    Range -->|"RC0：離開本次選曲流程"| Menu
    Range -->|"RB2"| Prepare["清空本局分數、讀取歌曲標頭、準備預告音條"]
    Prepare --> Valid{"歌曲資料有效？"}
    Valid -->|"否"| Error
    Valid -->|"是"| Lead["約 3 秒無聲前奏；開始遊戲時鐘與收音"]
    Lead --> Loop["遊戲主迴圈：按共同時間軸處理歌曲、收音與畫面"]
    Loop --> Key{"RC0 操作？"}
    Key -->|"短按"| Pause["暫停：停音、暫停遊戲時間"]
    Pause -->|"再次短按"| Loop
    Pause -->|"長按約 2 秒"| Stop["終止本局並關閉收音與蜂鳴器"]
    Key -->|"長按約 2 秒"| Stop
    Key -->|"未停止"| Events["套用到期歌曲事件；五路蜂鳴器播放伴奏"]
    Events --> Target["將 ch 1 主旋律移入所選音域，供顯示與判定"]
    Target --> Detect["ADC 分批取樣；YIN 估測音高；檢查靜音與削波"]
    Detect --> Score["比較目標與偵測音高；累計有效命中時間與片段分數"]
    Score --> UI["更新預告音條、收音標記、音準提示與片段分數"]
    UI --> State{"曲終或讀取失敗？"}
    State -->|"尚未結束"| Loop
    State -->|"讀取失敗"| Error
    State -->|"正常曲終"| Finish["結算最後片段；關閉收音與蜂鳴器"]
    Finish --> Result["FINISHED：分數、評級、TARGETS、SCORED"]
    Stop --> Stopped["STOPPED：本次終止時的結算結果"]
    Result --> Choice{"結算操作"}
    Stopped --> Choice
    Choice -->|"RB2 重玩：沿用歌曲與音域"| Prepare
    Choice -->|"RC0 返回"| Menu
```

## 常用按鍵

| 場景 | RB0 | RB1 | RB2 | RC0 |
| --- | --- | --- | --- | --- |
| 歡迎 | — | — | 進入主選單 | — |
| 選單／選曲／音域 | 上一項 | 下一項 | 確定 | 可返回的畫面返回 |
| 音樂播放 | 單擊升調／雙擊降調 | 單擊加速／雙擊減速 | 單擊顫音／雙擊占空比 | 短按暫停／繼續；長按約 2 秒停止 |
| 遊戲中 | — | — | — | 短按暫停／繼續；長按約 2 秒終止 |
| 遊戲結算 | — | — | 重玩 | 返回 |

## 聲道分工、占空比與音域規則

- **聲道分工**：`ch 1`（RD0）為專屬主旋律聲道，`ch 2～5`（RD1～RD4）為伴奏聲道。GAME 模式的目標音高、卡拉 OK 預告音條與 YIN 音高判定直接追蹤 `ch 1` 主旋律並折疊入所選音域（單聲道曲目原本即在 `ch 1` 可直接使用；多聲道曲目請用 `tools/translate.py --melody-midi` 或 `--melody-track` 將主旋律鎖定至 `ch 1`）。
- **占空比分配**：純播放（SD CARD／BLUETOOTH）時，`ch 1` 主旋律固定 **50%** 占空比，雙擊 `RB2` 可將 `ch 2～5` 伴奏占空比依 **25% → 12.5% → 6.25%** 循環（TFT 顯示 `M50 A25%`／`M50 A12%`／`M50 A6%`）。GAME 模式固定為 `ch 1` 主旋律 **25%**、`ch 2～5` 伴奏 **12.5%**。
- **共同發聲與音域規則**：SD CARD、BLUETOOTH 與 GAME 伴奏共用同一套蜂鳴器發聲規則，不受 GAME 的 `SELECT RANGE` 設定影響。`SELECT RANGE` 只控制遊戲目標音高、卡拉 OK 預告音條、ADC 取樣率與 YIN 音高判定。
- 蜂鳴器原音發聲範圍為 **E3～B7（MIDI 52～107）**：
  - 升降調後落在 E3～B7 的音依該音高發聲；高於 B7（>107）的音維持靜音。
  - 低於 E3（<52）的音會逐個八度折疊至 **E3～D♯4（MIDI 52～63）**；原本即位於 E3～B7 的音優先發聲，若折疊後的音與任一已發聲音符相差 2 個半音以內（同度、小二度或大二度），則改為靜音。

## 時間與延遲

下表由目前的程式常數及通訊協定推算，並非示波器、錄音或高速攝影實測的端到端延遲。

| 項目 | 設定或理論時間 |
| --- | --- |
| 歌曲與遊戲時鐘 | Timer1 名目 1 ms |
| 蜂鳴器波形 | Timer2 每 50 µs（20 kHz） |
| 音高取樣窗 | 256 點；四個音域依序為 16／16／32／64 ms |
| YIN 結果 | 取樣窗加分析與排程時間；實際更新間隔會隨訊號、SPI 工作量變化 |
| TFT 音條／收音標記 | 設定每 80 ms 檢查（12.5 次／秒） |
| TFT 音準文字及片段分數 | 設定每 60 ms 檢查，變更時重畫 |
| 選單按鍵 | 20 ms 取樣，連續穩定兩次後觸發，約 40–60 ms |
| 遊戲前奏／預告 | 3 秒前奏；音條可見約 3.88 秒 |
| 計分 | 目標至少 180 ms；前 120 ms 適應期；音準容許約 ±75 cents，涵蓋有效時間 80% 即可得滿分 |
| 藍牙傳歌 | 9600 baud；32 B 歌曲資料的完整往返封包為 57 B，理想線路時間約 59 ms；4096 B 預存約 7.6 秒起，加上卡片、確認與重連耗時 |
| 斷線重試 | 主機預設回覆逾時 5 秒，間隔 2 秒重連 |

遊戲音高的端到端回饋時間包含收音、YIN 分析與 TFT 排程，實際時間仍取決於運算與周邊裝置的排程。若 SD 卡停頓或藍牙緩衝耗盡，延遲會增加，不能以理想值當成保證。

## 工程挑戰與設計成果

- **低成本多聲道發聲**：以五路獨立方波脈衝形成復古音色，並以音域折疊、相近音抑制和主副聲部占空比改善混音。
- **即時排程**：硬體計時器負責歌曲時間、波形與 ADC 取樣，YIN 採分段運算，TFT 主要重畫變動區域，減少長時間阻塞。
- **有限記憶體**：512-byte SD 扇區緩衝、256-byte 收音／藍牙共用資料區與遊戲音條／藍牙狀態共用空間；單顆 PIC 足以整合三模式。
- **資料可靠性與錯誤復原**：SD 讀取最多三次嘗試，寫入等待有上限；傳輸封包 CRC16、偏移確認、SD 寫入後驗證、斷線續傳以及完整曲目確認後才提交目錄。既有錯誤路徑會顯示錯誤碼，讓使用者確認後返回選單，避免一般錯誤令系統失去操作能力。這是可預期錯誤的復原；目前 WDT 關閉，部分低階等待仍沒有逾時，不能保證所有硬體故障都不死機。
- **收音配置**：外接麥克風可獨立於機構定位，便於演奏。團隊在最終原型的測試中未發現蜂鳴器伴奏觸發音高辨識的情況。
- **物理機構**：現有 193.4 mm 方形框架以四片 86.4 mm 模組面板和四根 75 mm 支腳組裝，兼顧整合測試、維修及擴充。詳細模型、數量及設計迭代見 [機構設計](hardware/enclosure_v4/README.md)。

## 使用限制

- SD 使用 PMS1 原始區塊格式，不支援 FAT 檔案複製；請使用專題專用卡。
- 曲庫目錄最多 12 首（韌體 `MAX_SONGS`）；歌名 1～15 個英文字母、數字、底線或連字號。
- 目前 GAME 事件位移為 16 bit，長歌不保證完整遊玩；先使用小於 64 KiB 的短曲。
- 最高分保存與預設整合版 MIC CHECK 關閉，以符合晶片容量。

文件核對日期：2026-12-20。詳細操作與檢查表見 [使用手冊](使用手冊.md)。
