# 直笛遊戲：整合版說明

遊戲已接到 `firmware/music_player/music_player.c` 的 `GAME` 模式，與 SD 選歌、藍牙收歌使用同一份韌體。**程式整合與電腦端核心測試已完成；遊戲與藍牙同時存在的正式版仍需在 PIC 實機驗證。** 音高辨識原型 `firmware/pitch_detection/` 是獨立測試，不能直接當正式版一起編譯。

## 正式版建置與接線

- PIC18F4520、XC8 **4.00**、最佳化 `-O2`。將 `firmware/music_player/` 全部標頭放在同一資料夾；Source Files 加入 `music_player.c`、`game_core.c`、`pitch_engine.c`、`audio_capture.c`、`score_display.c`。只有 `music_player.c` 有 `main` 和組態位元。
- 舊的 TFT、SD、藍牙、RB0～RB2／RC0 按鈕及 RD0～RD4 蜂鳴器接線依 [PINS.md](PINS.md)。MAX4466：OUT→RA0（DIP 2）、VCC→5 V、GND→GND。TM1637：CLK→RA1（3）、DIO→RA2（4），VCC→5 V、GND→GND。舊獨立 TM1637 測試的 RD0／RD1 接法與蜂鳴器衝突，不要沿用。
- `config.h` 集中管理遊戲參數。正式版不加建置巨集，含 SD、藍牙和遊戲；因 PIC 程式與 RAM 接近上限，XC8 3.00 的本機 `-O2` 建置已確認程式空間不足。請在 XC8 4.00 的 MPLAB 專案 Clean and Build，核對產出的 HEX。

專案根目錄提供 `build_game.ps1`（需 XC8 4.00 與 PIC18Fxxxx_DFP 1.8.178）及 `test_game.ps1`（需 Visual Studio C++ Build Tools 與 Python）。本機執行 `test_game.ps1` 後，三組純 C 測試各通過 511 個檢查，Python 測試也驗證了六首範例歌、聲部分配、音準與計分；這些不是實機收音或時序測量。

## 操作與畫面

在主選單選 `GAME`，以 RB0／RB1 選 SD 曲目，RB2 開始。開局有約 3 秒前奏，之後蜂鳴器播放伴奏、麥克風接收直笛聲。TFT 以卡拉 OK 式音條顯示即將到來的目標音、目前目標音與偵測音；TM1637 顯示分數。RC0 短按暫停／繼續，長按約兩秒終止；完整播完才更新 PIC EEPROM 裡的該曲最高分。結算畫面 RB2 重玩，RC0 返回。

目標音依五個活動聲道的中間音選取，再以八度搬移到高音直笛範圍 C5～B6；短於 `GAME_MIN_TARGET_MS` 的片段不計分。辨識採 16 kHz、256 點 ADC 取樣與 YIN 音高估測。滿分是可計分片段數 × 10；S／A／B／C／D 門檻分別為 90／75／60／40／其餘百分比。單一麥克風無法判斷相同頻率的聲音來自直笛還是蜂鳴器，實測時應拉開麥克風與蜂鳴器距離、比較「只播伴奏」與「玩家吹奏」的得分。

## 測試工具與其他建置

- `python tools/game_preview.py tools/output/star.json --csv build/targets.csv`：列出目標音與可計分區段。
- `python tools/build_game_sim.py`：產生 `build/game_sim.html`，可在電腦預覽 128×160 TFT 畫面和操作流程；模擬音色與麥克風不能代替實機。
- `SONG_SOURCE_FLASH=1`：無 SD 測試建置，使用 `flash_song_data.h` 的短歌片段；以 `python tools/make_flash_song.py tools/output/love-story.json` 重產。此建置不包含藍牙。
- `TFT_UART_MIRROR=1`：將畫面指令送到電腦網頁的虛擬螢幕，佔用 EUSART，因此不與藍牙同時啟用。
- `MIC_CHECK_ENABLE`：預設只在沒有藍牙的建置開啟麥克風檢查畫面，因正式版程式空間不足。`BLUETOOTH_ENABLE`、`SCORE_DISPLAY_ENABLED` 等開關見 `config.h`。

正式版的 SD 曲庫最多 12 首；遊戲歌譜位移使用 16 bit，超過 64 KB 的歌曲只玩前段。這是目前的程式限制。詳細韌體檔案與錯誤碼見 [播放器說明](firmware/music_player/README.md)。
