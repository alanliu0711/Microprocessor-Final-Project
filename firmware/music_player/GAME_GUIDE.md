# 直笛遊戲：整合版說明

遊戲已接到 `firmware/music_player/music_player.c` 的 `GAME` 模式，與 SD 選歌、藍牙收歌使用同一份韌體。**程式整合與電腦端核心測試已完成；遊戲與藍牙同時存在的正式版仍需在 PIC 實機驗證。** 音高辨識原型 `firmware/pitch_detection/` 是獨立測試，不能直接當正式版一起編譯。

## 正式版建置與接線

- PIC18F4520、XC8 **3.00**、最佳化 `-O2`。將 `firmware/music_player/` 全部標頭放在同一資料夾；Source Files 加入 `music_player.c`、`game_core.c`、`pitch_engine.c`、`audio_capture.c`。只有 `music_player.c` 有 `main` 和組態位元。
- TFT、SD、藍牙、RB0～RB2／RC0 按鈕及 RD0～RD4 蜂鳴器接線依 [PINS.md](../../PINS.md)。MAX4466：OUT→RA0（DIP 2）、VCC→5 V、GND→GND。七段顯示器已移除，RA1／RA2 保留不接。
- `config.h` 集中管理遊戲參數。不加建置巨集，包含 SD、藍牙和遊戲。本機 XC8 3.00 `-O2` 已產生 HEX，程式空間 97.9%、RAM 90.6%。請在 MPLAB 專案 Clean and Build 後核對容量。


## 操作與畫面

在主選單選 `GAME`，以 RB0／RB1 選 SD 曲目、RB2 確定，再從 `C5-B6`、`C4-B5`、`C3-B4`、`C2-B3` 選擇音域。RB0／RB1 切換、RB2 開始、RC0 返回。開局有約 3 秒無聲前奏，之後蜂鳴器播放伴奏、麥克風收音。TFT 上方顯示歌名，中間的卡拉 OK 音條保留目標與收音音高標記，下方只顯示 `TOO LOW`、`TOO HIGH`、`IN TUNE`、`SILENT`、`CLIP`。RC0 短按暫停／繼續，長按約兩秒終止；結算顯示分數、評級、`TARGETS` 和 `SCORED`，不保存最高分。RB2 重玩，RC0 返回。

目標音依五個活動聲道中的最高音選取，再以八度搬移到所選音域；伴奏本身不移調。短於 `GAME_MIN_TARGET_MS` 的片段不計分。辨識使用 256 點 ADC 取樣與 YIN 音高估測。四檔取樣率依序為 16／16／8／4 kHz，每窗 16／16／32／64 ms。滿分是可計分片段數 × 10；S／A／B／C／D 門檻分別為 90／75／60／40／其餘百分比。單一麥克風無法判斷相同頻率的聲音來自演奏者還是蜂鳴器，實測時應拉開麥克風與蜂鳴器距離、比較「只播伴奏」與「玩家吹奏」的得分。

遊戲伴奏預設使用約 25% 占空比。`SILENT` 表示訊號峰對峰振幅低於 `GAME_MIN_INPUT_SPAN`（預設 12 個 ADC 刻度），`CLIP` 表示連續兩個完成取樣窗觸及 ADC 上下限。音量足夠但沒有穩定音高時，狀態欄留白。

## 測試工具與其他建置

- `python tools/game_preview.py tools/output/star.json --csv build/targets.csv`：列出目標音與可計分區段。
- `SONG_SOURCE_FLASH=1`：無 SD 測試建置，使用 `flash_song_data.h` 的短歌片段；以 `python tools/make_flash_song.py tools/output/love-story.json` 重產。此建置不包含藍牙。
- `TFT_UART_MIRROR=1`：經 UART 輸出畫面指令供除錯，佔用 EUSART，因此不與藍牙同時啟用。
- `MIC_CHECK_ENABLE`：預設只在沒有藍牙的建置開啟麥克風檢查畫面。`BLUETOOTH_ENABLE` 等開關見 `config.h`。

正式版的 SD 曲庫最多 12 首；遊戲歌譜位移使用 16 bit，超過 64 KB 的歌曲只玩前段。這是目前的程式限制。詳細韌體檔案與錯誤碼見 [播放器說明](README.md)。
