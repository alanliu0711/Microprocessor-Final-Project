# 直笛遊戲交接與 APPLY

## 明天先做
1. 在專案根目錄開 PowerShell，執行 `.\test_game.ps1` 和 `.\build_game.ps1`。建置需 Python 3.8 以上、XC8 4.00 與 PIC18Fxxxx_DFP 1.8.178，可用 -Compiler 和 -Dfp 指定實際安裝路徑。腳本直接呼叫 XC8 的 PIC18 driver，以隔離暫存目錄及封閉的標準輸入避開本機啟動失敗。成功後輸出 `build/game/recorder_game.hex`、ELF、map 和含 SHA256 的 `build/game/build.log`。以當次回傳 0 且通過格式檢查的 HEX 為準。舊的 .unverified 檔案僅供診斷。
2. MPLAB X 選 PIC18F4520、XC8、最佳化 -O2。把本版整個 firmware/music_player 複製到自己的工程，以同一份目錄取代舊檔。在 Source Files 加入 music_player.c、game_core.c、pitch_engine.c、audio_capture.c、score_display.c。標頭放同目錄即可。整個工程只保留 music_player.c 的 main 與 config bits。排除 pitch.c、hc05_show.c 等獨立測試入口。Clean and Build 後核對 HEX 更新時間。
3. 沿用原 TFT、SD、按鍵與 RD0–RD4 蜂鳴器。MAX4466 OUT 接 RA0（腳 2），麥克風放玩家附近，和蜂鳴器拉開。四位 TM1637 CLK 接 RA1（腳 3），DIO 接 RA2（腳 4），使用原測試模組的 5 V 與共地。所有腳號皆為 DIP-40。
4. 插入已可播放的 PMS1 曲庫卡。RB2 進主選單，選 GAME，RB0／RB1 選曲，RB2 開始。RC0 短按暫停，再按繼續，長按結束。結算畫面 RB2 重玩、RC0 返回。SD CARD 仍可單獨播放。
5. 同一首歌先只播放伴奏，記下誤得分，再靠近麥克風吹目標音。測試無聲、錯八度、正確音、暫停時分數是否凍結、重玩是否歸零。若只放伴奏也得分，先改擺位與增益。單麥克風無法辨別同頻率聲源。

## TFT 卡拉 OK 畫面
遊戲畫面像卡拉 OK 的音準條：

- 最上方是曲名，下一行左邊青色是**目前目標音**、右邊黃色是**你吹出的音**（例如 `C5 DO`）。
- 中間的白色直線是**判定線**。之後要吹的音以青色橫條從右邊進來、往左移到判定線，高度代表音高，每個半音 4 像素；左側標出 C5、C6 的位置。畫面約可預先看到 3.9 秒（`GAME_SCROLL_MS_PER_PX` 40 = 每秒 25 像素）。
- 壓在判定線上的音條，在你吹準時變綠色；判定線左邊的小橫條是你現在的音高，吹準是綠色、不準是黃色。
- 開始時有 3 秒前奏（`GAME_LEAD_IN_MS`），下方顯示 `READY 3／2／1`，讓第一個音先捲進畫面。
- 下方是判定狀態和分數，七段顯示器同樣顯示分數。

韌體另開一個「預讀游標」讀取 SD 上之後幾秒的事件，用與遊戲相同的規則（中間聲部、移進直笛音域）算出目標，存在 32 格環形緩衝。預讀成批進行，兩個游標大約每秒才互換一次 SD 區塊。每次更新只重畫每條音條兩端各 2 像素，模擬器實測平均每格約 110 byte（500 kHz 約 2.6 ms），最多約 640 byte。

## 開局與結算
選好歌按 RB2 後，先有 3 秒前奏讓音條捲進畫面（下方顯示 READY 倒數），之後才開始伴奏與計分。結算畫面顯示總分、評級、目標數、得分段數與最高分：

|評級|得分占滿分（目標數 × 10）|
|---|---|
|S|≥ 90%|
|A|≥ 75%|
|B|≥ 60%|
|C|≥ 40%|
|D|其餘|

最高分存在 PIC 內部 EEPROM（位址 0x10 起，每首 4 byte：歌曲起始區塊低 16 位元當簽章、分數），依選歌序號存放，斷電不會消失。只有**完整播完**才會更新；長按 RC0 中途結束不算。換卡或重寫曲庫後簽章不符，該首最高分自動歸零。打破紀錄時顯示 `NEW!`。

## 建置版本與程式空間
PIC18F4520 只有 32 KB 程式空間、1.5 KB RAM。v2.0 藍牙播放器＋遊戲已用到約 99%，所以各功能用建置選項切換：

|建置|巨集|內容|程式／RAM|
|---|---|---|---|
|主電路正式版|（不加）|SD 曲庫、藍牙上傳串流、遊戲|99.0%／94.7%|
|無 SD 測試版|`SONG_SOURCE_FLASH=1`|內建歌曲開頭、遊戲、MIC CHECK|97.2%／92.4%|
|虛擬螢幕版|`SONG_SOURCE_FLASH=1 TFT_UART_MIRROR=1`|同上，畫面經 UART 送到電腦|99.8%／92.9%|

- `BLUETOOTH_ENABLE`：預設在有 SD、沒有虛擬螢幕時為 1。藍牙需要 SD 卡和 EUSART，測試版自動關閉，選單不會出現 BLUETOOTH。
- `MIC_CHECK_ENABLE`：預設只在沒有藍牙的版本開啟。遊戲＋藍牙＋MIC CHECK 合計超過 32 KB，SD 版加 MIC CHECK 也放不下。
- `BT_SHARE_AUDIO_BUFFER`（固定 1）：藍牙的接收環形緩衝、封包與預讀快取共用麥克風的 `audio_samples`（256 byte）。藍牙模式不會同時收音，省下 228 byte RAM，否則合併後 RAM 不夠。
- 遊戲的歌曲位移是 16 bit，超過 64 KB 的藍牙歌曲只玩前 64 KB。
- 藍牙 UART 中斷設為低優先權（`IPR1bits.RCIP=0`），和 Timer1、Timer2 同一個向量；高優先權只給 ADC 取樣。

## 沒有 SD 卡時：歌曲放在 PIC flash
用一顆 PIC 單獨測遊戲、手邊沒有 SD 卡時，以 `SONG_SOURCE_FLASH=1` 建置。歌曲改從程式記憶體讀，選單、遊戲、畫面與按鍵流程完全相同，選單裡只有這一首歌。

```powershell
python tools/make_flash_song.py tools/output/love-story.json
```

產生 `firmware/music_player/flash_song_data.h` 後，在 MPLAB 的 XC8 巨集定義加入 `SONG_SOURCE_FLASH=1` 再建置（或命令列加 `-DSONG_SOURCE_FLASH=1`）。合併 v2.0 藍牙播放器後程式空間只剩約 1 KB，所以預設只存歌曲開頭 800 byte（約 26 秒，後面接結束標記）；`--max-bytes N` 可調整，超過約 1.6 KB 就放不下。SD 驅動在這個版本不會被呼叫，XC8 會列出 SD 函式「never called」的警告，屬正常。正式整合時改回 0，用 SD 卡曲庫。

## 麥克風測試（MIC CHECK）
模式選單第 4 項。每 0.2 秒更新一次，RB2 或 RC0 返回。
- 大字：偵測到的頻率（Hz），TM1637 同步顯示；下面是最接近的音名和偏差幾音分（±15 音分內為綠色）。
- 電平條：這 0.2 秒內 ADC 的最小值到最大值（0～255，中間刻度是 128）。安靜時應是 128 附近一條細線，吹奏時往兩邊張開；碰到 0 或 255 會變紅色。
- MIN／MAX／MID／P-P：最小值、最大值、中點、峰對峰值。
- 狀態列：

|顯示|意思|處理|
|---|---|---|
|PITCH OK|抓到音高|—|
|QUIET: BLOW NOW|有訊號但太小（P-P < 8）|吹大聲、靠近麥克風或把 MAX4466 增益調大|
|CLIP: TURN GAIN DN|波形頂到 0 或 255|把 MAX4466 背面的增益旋鈕逆時針轉小|
|NO CLEAR PITCH|有聲音但沒有穩定週期|換一個長音吹穩，或環境太吵|
|OUT 0V: CHECK VCC|輸出一直接近 0 V|MAX4466 的 VCC 沒接或 OUT 接錯腳|
|OUT 5V: CHECK GND|輸出一直接近 5 V|MAX4466 的 GND 沒接|
|MID FAR FROM 128|靜態偏壓不在 2.5 V|檢查 MAX4466 是否接 5 V 供電、OUT 是否直接接 RA0|
|NO ADC DATA|ADC 沒有產生取樣|韌體或時脈問題，回報給我|

麥克風接線：MAX4466 VCC → 5 V、GND → GND、OUT → RA0（第 2 腳）。RA0 不需要其他元件。

## 虛擬螢幕：只用 PIC＋USB 轉 TTL 測遊戲
以 `TFT_UART_MIRROR=1` 建置（通常一起加 `SONG_SOURCE_FLASH=1`）時，PIC 每次畫 TFT 都同時把指令經 EUSART 送到電腦，`build/game_sim.html` 按「連接 PIC（虛擬螢幕）」後畫出 **PIC 實際跑出來的畫面**，網頁的按鈕與鍵盤也會傳回 PIC。不需要 TFT、SD 卡、按鍵和麥克風。

|PIC 腳|接到|
|---|---|
|25（RC6／TX）|USB 轉 TTL 的 RX|
|26（RC7／RX）|USB 轉 TTL 的 TX（模組若有 5 V／3.3 V 跳線，選 5 V：RC7 是施密特輸入，3.3 V 可能讀不穩）|
|GND|USB 轉 TTL 的 GND|

- 115200 baud、8N1。畫面封包以 0xA5 開頭，格式寫在 `tft_mirror.h`；實測一局約占 115200 baud 的 5%。
- 「吹奏輸入」選自動吹奏時，PIC 自己產生目標音寫進取樣緩衝，**真正的 YIN 辨識、計分與畫面更新都在 PIC 上跑**；選麥克風則用 RA0 上的 MAX4466。Watch 每 0.5 秒顯示 PIC 回報的 `game_debug_max_analysis_ms`、`max_late_ms` 等數值，可判斷 PIC 跑不跑得動。
- 這個建置忽略實體 RC0（避免沒接上拉時浮接誤觸），只聽網頁的 RC0；RB0～RB2 實體按鍵仍可用。
- 正式整合時設回 0，EUSART 留給藍牙。

## 電腦上的 TFT 模擬器
不用上板就能看小螢幕畫面並玩完整一局：

```powershell
python tools/build_game_sim.py
Start-Process msedge build\game_sim.html
```

產生器直接讀 `tft_ui.h` 的字型、`config.h` 的參數和 `tools/output/*.json` 的歌曲，改了韌體參數後重跑一次即可。頁面以 3 倍大小畫出 128×160 畫面與 TM1637，按鈕可用滑鼠或鍵盤（← RB0、→ RB1、Enter RB2、空白 RC0）。

- 判分、音高辨識、音名與評級逐行移植自 `game_core.c`、`pitch_engine.c`，以 C 產生的 1,698 組測試向量比對過，結果完全相同。
- 「吹奏輸入」可選自動吹奏（準確、低半音、高八度、一半時間準）、不吹，或用電腦麥克風吹真的直笛；建議戴耳機，否則喇叭伴奏會被收進去。
- 「PIC 分析延遲」可填實機量到的 `game_debug_max_analysis_ms`，預覽判定變慢對得分的影響。
- 最高分存在瀏覽器（取代 EEPROM）。伴奏音色是近似的方波，不代表蜂鳴器實際音色；SPI 畫面更新時間也未模擬。

## 模組如何接
|檔案|責任與介面|
|---|---|
|music_player.c、sd_music_storage.h|選單、PMS1 目錄與 512 B 區塊讀取。GAME 和 SD CARD 共用選歌。Timer2 每 50 µs 驅動五聲道，Timer1 提供毫秒與按鍵節拍。|
|game_runtime.h|由播放器 include 一次。play_game 負責一局生命週期、事件期限、暫停、TFT 和結算。每次讓出主迴圈時間給 pitch_step。|
|game_core.c|可獨立在電腦編譯。game_reset 開局，game_middle_note 收五個聲道，game_target 開關計分區間，game_observe 接受帶採樣時間與目標代號的頻率，game_finish 結算。相同目標延續為同一段。|
|audio_capture.c|Timer3 + CCP2 啟動 AN0 ADC，高優先中斷存入 256 B 緩衝。audio_start 開一窗，audio_ready 後才讀，audio_stop 停止。|
|pitch_engine.c|pitch_begin 檢查振幅與削波，反覆呼叫 pitch_step，完成後讀 hz/status。可替換分析器並沿用 game_observe。|
|score_display.c|score_display_init、score_display_write 接整數分數。換顯示器只要保留這兩個入口。score_display_ack 提供最近一次傳輸的回應狀態。|

## 共用 config.h 調參
修改後重新建置。先只改一項並以同一首歌比較。下列組合為交付預設。

|參數|值與調整方法|
|---|---|
|GAME_MEDIAN_UPPER|0。聲道按實際移調後音高排序，偶數取中間偏低；1 取偏高。休止聲道不參與。|
|GAME_TRANSPOSE、PLAYER_LOW_NOTE_LIMIT|0 半音、57（A3）。移調後低於或等於門檻的音逐八度上移。影響實際伴奏與判分目標。|
|GAME_RECORDER_LOW_NOTE、GAME_RECORDER_HIGH_NOTE|72（C5）、95（B6），高音直笛。判分目標逐八度移進這個範圍，音名不變，伴奏不受影響。原本中間聲部多在 C4～E5，高音直笛大多吹不到。中音直笛改 65（F4）、88（E6）。設 0、127 關閉。|
|GAME_TEMPO_PERCENT|100。這是延遲倍率，200 半速、50 倍速，支援 40–200。|
|GAME_MIN_TARGET_MS、GAME_ONSET_GRACE_MS|180、60 ms。短於前者不計分；後者讓玩家起音，必須小於前者。|
|GAME_MIN_HITS、GAME_MAX_CREDIT_MS|3 個命中窗、80 ms。提高前者可減少偶然命中，降低後者可限制稀疏判定的權重。|
|GAME_POINTS_PER_TARGET、GAME_MAX_SCORE|10、9999。區段結束按命中時間占有效時間比例四捨五入。最後一筆有效辨識最多延伸半個取樣窗。通過最少命中數才計分。|
|GAME_TOLERANCE_PERMILLE|29，約 ±50 cents。提高可放寬音準，上下界用頻率比。|
|GAME_UI_INTERVAL_MS、GAME_TARGET_UI_MS|200、80 ms。狀態與分數輪流刷新，音高軌道更新優先。調高可減少 SPI 使用時間。|
|GAME_STOP_HOLD_MS|2000 ms，支援 100–5000。|
|GAME_SCROLL_MS_PER_PX、GAME_LEAD_IN_MS|40 ms／像素（每秒 25 像素，約可預看 3.9 秒）、3000 ms 前奏。數字越小捲得越快、預看時間越短。|
|PITCH_MIN_AMPLITUDE、PITCH_CLIP_LOW/HIGH|8、1／254，皆為 8-bit ADC 值。先用 Watch 看 pitch_debug.low/high。背景音峰對峰值超過門檻會進入辨識；玩家吹奏仍顯示 SILENT 才考慮降低門檻。經常 CLIP 先降低增益。|
|PITCH_YIN_THRESHOLD|38/256。提高更容易接受週期候選；調整後重測跳八度與伴奏誤判。|
|PITCH_MIN_HZ、PITCH_MAX_HZ|126、2400 Hz。超出範圍的目標不計分。擴大範圍前核對比較窗加最大 lag 是否能放進緩衝。|
|PITCH_SAMPLE_RATE、PITCH_SAMPLE_COUNT、PITCH_COMPARE_COUNT|16000 Hz、256、128。每窗 16 ms。擷取索引依賴 256 點回繞，改點數需同步修改驅動。改取樣率要重算 ADC 轉換時間與 lag。|
|PITCH_WORK_CHUNK、PITCH_CAPTURE_TIMEOUT_MS|每回合 16 個差值、100 ms。若排程落後可縮小每次工作量。ADC WAIT 表示超時重啟擷取。|
|SCORE_DISPLAY_ENABLED、SCORE_DISPLAY_BRIGHTNESS|1、2。關閉設 0，TFT 仍可看分數。亮度範圍 0–7。|
|SCORE_CLK_LAT/TRIS、SCORE_DIO_LAT/TRIS/PORT|對應 RA1、RA2，改腳時一起改 latch、方向與讀入腳位。DIO 釋放為輸入以讀 ACK。|
|_XTAL_FREQ、PLAYER_CHANNELS、AUDIO_TICK_IE/IF|32 MHz、5、Timer2 中斷。這些綁定時脈與硬體，改動須一起檢查 SPI、取樣和方波週期。|

## 除錯與驗證
- Watch：game_debug.target_note/target_hz/heard_hz、hits、credit_ms、score，pitch_debug.status（1 有音高、2 靜音、3 削波、4 無週期、5 擷取超時），game_debug_frames、game_debug_max_late_ms、game_debug_max_analysis_ms、game_debug_capture_timeouts。SD ERROR 15 表示停用種子且需要已建曲庫，16 表示事件流有誤。
- 電腦執行 `python tools/game_preview.py tools/output/stupid-song.json --csv build/targets.csv`，可對照時間、目標 MIDI、Hz 與可計分區段。此曲預設 193 個可計分區段。
- 已測純 C 計分與辨識核心、兩種中位數政策、慢速播放、2,000 組聲部及四首 repo 歌曲。TFT 可讀性、五聲道實際時序、伴奏漏音、接線和七段顯示需上板。
