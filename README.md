# PIC18F4520 藍牙／SD 五聲道播放器與直笛遊戲

本專案以單顆 PIC18F4520 驅動五個無源蜂鳴器，整合 TFT 操作介面、microSD 曲庫、HC-05 藍牙傳歌，以及 MAX4466 麥克風直笛音高辨識與計分。

**第一次使用請讀 [使用手冊.md](使用手冊.md)**，其中包含接線、MPLAB X 設定、燒錄、電腦傳歌、全部按鍵與除錯步驟。

## 功能與驗證狀態

| 功能 | 說明與狀態 |
| --- | --- |
| SD 播放 | 選歌、五聲道播放、刪歌；播放器 v2.0 文件記錄已有實機測試 |
| 藍牙傳歌 | HC-05 9600 baud，分包確認、CRC、存卡、邊收邊播與斷線續傳；v2.0 文件記錄已有實機測試 |
| 播放效果 | 升降調、加減速、顫音、占空比與暫停 |
| 直笛遊戲 | 已整合選曲、四種音域、預告音條、音高提示、計分與結算；目前整合版仍待完整上板驗證 |
| 目前本機建置 | 已有 XC8 4.00 production HEX 與容量報告；本次文件整理未重新編譯或燒錄 |

本機 `memoryfile.xml` 現有紀錄：程式 31,788／32,768 bytes，RAM 1,392／1,536 bytes。這是既有建置產物的紀錄，修改來源後須重新 Clean and Build 才能確認新結果。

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
├─ README.md                 專案介紹與遊戲流程圖
├─ 使用手冊.md               接線、燒錄與操作
├─ PINS.md                   PIC 腳位與周邊接線表
└─ docs/                     期末專題報告、大綱與課程規則
```

本機透過 MPLAB X 開啟的 `final_project.X` 有自己的目錄。若依本機配置將韌體放入 `src/`，MPLAB X 建置會使用該處的來源，並將 HEX 產生在 `dist/default/production/`。

## 建置與燒錄摘要

1. MPLAB X 開啟本機的 `final_project.X`，或新建專案並從 `firmware/music_player/` 加入程式。Device 選 PIC18F4520，Hardware Tool 選實際接上的 PICkit 4。
2. 使用目前已設定的 XC8 4.00、`-O2`；Source Files 應有 `src/` 下四支 `.c`。
3. 首次建置前確認編譯命令已帶入有效 DFP。以下為 DFP 路徑範例，請換成實際的 Windows 使用者及套件版本。

   ```text
   -mdfp=C:/Users/<Windows使用者>/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8
   ```

4. 執行 Clean and Build，確認 `BUILD SUCCESSFUL` 與容量未超限。
5. 依手冊接妥 ICSP、供電與共地，執行 Make and Program Device；確認燒錄與驗證完成。
6. 重新上電，按 RB2 進入選單。詳細步驟、電源選項與 HEX 路徑見使用手冊。

[播放器設計說明](firmware/music_player/README.md)與[遊戲設計說明](firmware/music_player/GAME_GUIDE.md) 保留 XC8 3.00 的歷史建置紀錄；本專案目前組態為 XC8 4.00，操作以本層文件與實際組態為準。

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
    Score --> UI["更新預告音條、目標／收音標記與音準提示"]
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

## 使用限制

- SD 使用 PMS1 原始區塊格式，不支援 FAT 檔案複製；請使用專題專用卡。
- 曲庫最多 12 首，歌名 1～15 個英文字母、數字、底線或連字號。
- 目前 GAME 事件位移為 16 bit，長歌不保證完整遊玩；先使用小於 64 KiB 的短曲。
- 最高分保存與預設整合版 MIC CHECK 關閉，以符合晶片容量。
- 麥克風可能收到伴奏；必須比較只有伴奏與加入吹奏兩種測試，不能把電腦測試當成實機辨識精度。

- [第 19 組期末專題報告](docs/第19組_期末專題報告.md)
- [第 19 組期末專題大綱 PDF](docs/第19組_期末專題大綱.pdf)
- [期末專題規則 PDF](docs/2026微算機期末專題規則.pdf)

文件核對日期：2026-12-15。詳細操作與檢查表見 [使用手冊](使用手冊.md)。
