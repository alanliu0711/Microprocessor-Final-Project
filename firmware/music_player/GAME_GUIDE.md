# 直笛遊戲：整合版說明

遊戲已接到 `firmware/music_player/music_player.c` 的 `GAME` 模式，與 SD 選歌、藍牙收歌使用同一份韌體。**程式整合與電腦端核心測試已完成；遊戲與藍牙同時存在的正式版仍需在 PIC 實機驗證。**

## 正式版建置與接線

- PIC18F4520、XC8 **3.00**、最佳化 `-O2`。將 `firmware/music_player/` 全部標頭放在同一資料夾；Source Files 加入 `music_player.c`、`game_core.c`、`pitch_engine.c`、`audio_capture.c`。只有 `music_player.c` 有 `main` 和組態位元。
- TFT、SD、藍牙、RB0～RB2／RC0 按鈕及 RD0～RD4 蜂鳴器接線依 [PINS.md](../../PINS.md)。MAX4466：OUT→RA0（DIP 2）、VCC→5 V、GND→GND。七段顯示器已移除，RA1／RA2 保留不接。
- `config.h` 集中管理遊戲參數。不加建置巨集，包含 SD、藍牙和遊戲。本機 XC8 3.00 `-O2` 已產生 HEX，程式空間 97.9%、RAM 90.6%。請在 MPLAB 專案 Clean and Build 後核對容量。


## 操作與畫面

在主選單選 `GAME`，以 RB0／RB1 選 SD 曲目、RB2 確定，再從 `C5-B6`、`C4-B5`、`C3-B4`、`C2-B3` 選擇音域。RB0／RB1 切換、RB2 開始、RC0 返回。開局有約 3 秒無聲前奏，之後蜂鳴器播放伴奏、麥克風收音。TFT 上方顯示歌名，中間的卡拉 OK 音條保留目標與收音音高標記，下方只顯示 `TOO LOW`、`TOO HIGH`、`IN TUNE`、`SILENT`、`CLIP`。RC0 短按暫停／繼續，長按約兩秒終止；結算顯示分數、評級、`TARGETS` 和 `SCORED`，不保存最高分。RB2 重玩，RC0 返回。

系統將 `ch 1`（RD0）定為專屬主旋律聲道、`ch 2～5`（RD1～RD4）定為伴奏聲道。遊戲直接追蹤 `ch 1`（主旋律聲道）的原始音符，再逐個八度移入所選音域；`SELECT RANGE` 只控制目標音高、卡拉 OK 預告音條、ADC 取樣率與 YIN 音高判定。單聲道曲目原本即在 `ch 1` 可直接使用；多聲道曲目請用 `tools/translate.py` 的 `--melody-midi` 或 `--melody-track` 將主旋律鎖定於 `ch 1`。蜂鳴器伴奏不受所選音域影響，與 SD CARD、BLUETOOTH 播放共用同一套發聲規則：原音發聲範圍為 **E3～B7（MIDI 52～107）**，落在範圍內的音依原音高（純播放為升降調後音高）發聲，高於 B7（>107）維持靜音；低於 E3（<52）的音會逐個八度折疊至 **E3～D♯4（MIDI 52～63）**，原本即位於範圍內的音優先發聲，若折疊後的音與任一已發聲音符相差 2 個半音以內（同度、小二度或大二度），則改為靜音。

短於 `GAME_MIN_TARGET_MS` 的片段不計分。辨識使用 256 點 ADC 取樣與 YIN 音高估測。四檔取樣率依序為 16／16／8／4 kHz，每窗 16／16／32／64 ms。滿分是可計分片段數 × 10；S／A／B／C／D 門檻分別為 80%／60%／40%／20%／低於 20%。單一麥克風無法判斷相同頻率的聲音來自演奏者還是蜂鳴器，實測時應拉開麥克風與蜂鳴器距離、比較「只播伴奏」與「玩家吹奏」的得分。

遊戲模式固定以 `ch 1` 主旋律 **25%**、`ch 2～5` 伴奏 **12.5%** 占空比發聲（純播放模式為 `ch 1` 主旋律固定 **50%**，雙擊 `RB2` 循環切換 `ch 2～5` 伴奏占空比 **25% → 12.5% → 6.25%**，TFT 顯示 `M50 A25%`／`M50 A12%`／`M50 A6%`）。`SILENT` 表示訊號峰對峰振幅低於 `GAME_MIN_INPUT_SPAN`（預設 12 個 ADC 刻度），`CLIP` 表示連續兩個完成取樣窗觸及 ADC 上下限。音量足夠但沒有穩定音高時，狀態欄留白。

## 測試工具與其他建置

- `SONG_SOURCE_FLASH=1`：無 SD 測試建置，使用 `flash_song_data.h` 的短歌片段。此建置不包含藍牙。
- `TFT_UART_MIRROR=1`：經 UART 輸出畫面指令供除錯，佔用 EUSART，因此不與藍牙同時啟用。
- `MIC_CHECK_ENABLE`：預設只在沒有藍牙的建置開啟麥克風檢查畫面。`BLUETOOTH_ENABLE` 等開關見 `config.h`。

正式版的 SD 曲庫最多 12 首；遊戲歌譜位移使用 16 bit，超過 64 KB 的歌曲只玩前段。這是目前的程式限制。詳細韌體檔案與錯誤碼見 [播放器說明](README.md)。
