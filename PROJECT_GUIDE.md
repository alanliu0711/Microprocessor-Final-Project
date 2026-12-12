# 整合版交接

## 從哪裡開始
先讀 GAME_GUIDE.md 的 MPLAB APPLY 表。本版沿用同五個 C 編譯單元，另把 project_modes.h 與 song_receive.h 放在 music_player.c 同一目錄。GAME、SD CARD、BLUETOOTH、MIC CHECK 共用 TFT 選單及同一組操作鍵。

## 麥克風擺位
直接選 MIC CHECK。此頁不讀 SD，蜂鳴器靜音。三個數字依序為頻率 Hz、8-bit ADC 最低值、最高值。先量背景，再以固定音高連吹，記錄兩者峰對峰差值。依 GAME_GUIDE.md 調 PITCH_MIN_AMPLITUDE。若兩端貼近 0 或 255，先降 MAX4466 增益。按住 RC0 直到回到選單。之後用 GAME 做只有伴奏、再加入直笛的對照。

## 建立曲庫映像
已有 PMS1 曲庫可直接使用。以下命令在 repo 根目錄，使用既有轉譯 JSON 即可。
```powershell
python tools/pack_card.py demo.img tools/output/star.json tools/output/love-story.json
python tools/pack_card.py empty.img
```
輸出是原始磁區映像，只建立新檔。若要用空卡，請用磁碟映像工具將映像寫到可清除的專用卡，先確認磁碟及備份，這會取代卡片原有目錄。每首名稱取檔名開頭 15 個 ASCII 字元，截短後重名會拒絕。映像內的空白扇區會補齊到 512 B。上限 12 首、每首 65,532 B。兩版都能使用含歌曲的映像。

## 藍牙上傳
HC-05 沿用 PINS.md 的雙向電平轉換，PIC RC6/TX 到模組 RX，模組 TX 到 RC7/RX。使用 9600 baud、8N1。插入有效 PMS1 卡，在 TFT 選 BLUETOOTH，等 WAITING FOR PC 再送檔。選 Windows 藍牙配對的傳出 COM 埠。
```powershell
python -m pip install pyserial
python tools/upload_song.py tools/output/stupid-song.json --name demo1 --port COM14
```
COM14 換成自己的埠。SAVED 表示韌體已讀回資料核對 CRC 並重新讀取目錄，按 RC0 返回後可在 SD CARD 或 GAME 選到新歌。重名請換新名稱。若輸入原始 MIDI，在 tools 目錄先依 tools/README.md 執行 translate.py 的檔案輸出模式；舊實驗傳輸模式與新協定不同。

|階段|主機與 PIC 行為|
|---|---|
|開始|主機送 U、16 B 補零名稱、2 B 大端長度、2 B 大端 CRC16-CCITT（初值 FFFF）。PIC 檢查容量和名稱，回 READY。|
|寫資料|主機每次最多送 512 B，PIC 核對事件，寫一個磁區，回 ACK 後主機才送下一塊。|
|完成|PIC 從 SD 全曲讀回計算 CRC，最後提交第 0 磁區，回 SAVED 或 ERR。|
|失敗|RC0 取消、斷線、逾時、CRC 錯誤可重新進選單重傳。目錄提交前寫入的尾端資料尚未被引用。若在第 0 磁區更新時斷電，單副本目錄仍有損壞風險。|

## 已檢查及待驗
執行 test_game.ps1 同時驗證遊戲、映像、Python 端 ACK 流程、同一份 firmware 接收函式在模擬磁區上的中斷、CRC 錯誤、成功提交與重名拒絕。接下來上板依序測 MIC CHECK、原 SD 播放、上傳新曲、重開機後選曲及 GAME。TFT、ADC、實際 HC-05／SD 延遲與錄音辨識率均需實測。建置與失敗紀錄見 build_game.ps1 和 build/game/build.log。
