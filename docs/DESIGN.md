# 系統設計

## 系統架構

```mermaid
flowchart LR
  R[直笛] --> M[麥克風放大與偏壓/低通]
  M -->|AN0 ADC| B[PIC B 遊戲主控]
  BTN[開始/重玩按鍵] --> B
  B --> LCD[LCD1602]
  B -->|UART PLAY: 序號/音符/時值| A[PIC A 播放端]
  A -->|UART DONE: 同序號/音符/時值| B
  A -->|CCP1 方波| AMP[隔直/音量/音訊放大器]
  AMP --> S[喇叭]
```

## 周邊資源與計時

兩顆 PIC 都用內部 8 MHz 振盪器、PLLEN=1 得 32 MHz；指令時脈 Fosc/4=8 MHz。內部振盪器存在誤差，ADC 頻率與示範音頻率均受影響；實機需對兩顆晶片分別量測，不可用 A 的聲音測 B 後就認定絕對音準正確。

| 主體 | 周邊 | 設定／公式 |
| --- | --- | --- |
| PIC A | Timer1 | Fosc/4、1:8 prescale，1 tick=1 µs，自由運行 |
| PIC A | CCP1 Compare | toggle 模式 0b0010；每次中斷以「上一個比較值＋半週期」排程下一次邊緣，避免把 ISR 延遲累加進音高 |
| PIC A | Timer2 | prescale 16、PR2=249、postscale 2，1 ms 音長計時 |
| PIC B | Timer2 | prescale 4、PR2=249、postscale 1，8 kHz；每八次中斷累加 1 ms |
| PIC B | ADC | AN0，Vref=VDD/VSS，Fosc/32，4 TAD acquisition，左對齊、取 ADRESH 的 8 bits |
| A/B | EUSART | BRG16=1、BRGH=1、SPBRG=207；32 MHz/[4×(207+1)]=38461.54 baud |

中斷只負責計時、搬移 ADC 樣本、UART 收資料與更新下一個比較時刻。音高估測、UART 封包解析、狀態機與 LCD 在主迴圈執行。UART 32-byte ring buffer 可在 LCD 更新期間保存回覆；FERR/OERR 或 buffer overflow 會丟棄損壞接收資料，等待新封包，遊戲另有逾時保護。

PIC A 用 MIDI 音符表（A4=440 Hz、平均律）換算頻率；半週期 ticks=round(500000/f_Hz)，約 239～956 µs。由 CCP 硬體翻轉 RC2，音長到了先關閉 CCP/Timer1、拉低 RC2，然後才送 DONE。休止 note=0 只計時不發聲。方波帶有諧波，這不是還原 MIDI 樂器音色的合成器；本版只播放單聲部旋律。

## 音高估測與計分

每窗 256 samples（32 ms），收滿後暫停收樣，主迴圈計算完成再啟動下一窗，因此不是無縫錄音。使用單一 256-byte buffer，控制 SRAM 使用量。

1. 計算平均值、最小值、最大值；峰對峰不足 24 或接近 ADC 上下限就排除。
2. 波形先低於平均值 6 counts 才 armed，再找向上穿越平均值的交點，並線性內插成 Q8 樣本位置。
3. 至少八個交點，逐週期最長與最短差不得超過最長的 20%；以首末交點間隔平均，算 `f=Fs×週期數/樣本距離`。
4. 接受約 490～2200 Hz 的估測值，作為 C5～C7 邊界附近的提示範圍。
5. 與目前題目的同一個 note 查表比較：±2%（約 -35/+34 音分）內為正確，低於／高於為方向提示；五個連續有效視窗正確得 10 分，中途無效或偏音會歸零連續計數。

固定門檻集中在 `pitch.c`，計分與等待時間集中在 `game.c`，取樣率設定在 `core.h` 與 `controller/main.c`。改取樣率時需一併修改 Timer2、1 ms 累計分頻與 `pitch.c` 的換算常數，再重跑測試。

演算法假設直笛接近單一週期訊號。諧波過強、氣音、雙音、混疊、混響或附近其他樂器都可能造成誤判；不能把合成正弦波的誤差當成直笛實測誤差。若實機發生倍頻誤判，下一步應改成有週期候選驗證的 autocorrelation/AMDF，而不是放寬計分門檻。

## 遊戲流程

```mermaid
stateDiagram-v2
  [*] --> IDLE
  IDLE --> SYNC: 按鍵 / STOP
  SYNC --> DEMO: 收到 STOP 的 DONE / PLAY
  DEMO --> QUIET: 收到同序號音符時值的 DONE
  QUIET --> LISTEN: 等待 250ms / 清除舊 ADC 資料
  LISTEN --> FEEDBACK: 五窗吹準 +10 或三秒逾時
  FEEDBACK --> DEMO: 等待 600ms / 下一題
  FEEDBACK --> FINISHED: 已完成全部事件
  QUIET --> DEMO: 休止不作答 / 下一事件
  SYNC --> FAULT: 500ms 連線逾時
  DEMO --> FAULT: 音長+1000ms 未完成或 ERROR
  FINISHED --> SYNC: 重玩
  FAULT --> SYNC: 按鍵重試
```

任意狀態按下按鍵都重新送 STOP，收到完成回覆才開始新遊戲；同時清分數與題目索引。按鍵低有效，30 ms 去彈跳，每次按下只觸發一次，須放開後再按。16-bit 毫秒時鐘用無號差值計時，可處理約 65.5 秒的回捲；單一狀態等待都小於此界限。

LISTEN 之前會清除殘留樣本，DEMO/QUIET 不開 ADC 收集。播放完成後等待 250 ms，再採用玩家聲音。QUIET 只保護指定時間內的示範尾音，不保證消除較長殘響或持續環境音。

## UART 協定

固定 7 bytes，毫秒值 little-endian：

| byte | 內容 |
| --- | --- |
| 0 | 0xA5 起始 |
| 1 | type：PLAY=0x01、STOP=0x02、DONE=0x81、ERROR=0xE0 |
| 2 | seq：每個新命令遞增，uint8 回捲 |
| 3 | note：72～96，0 表示休止；STOP 使用 0 |
| 4、5 | duration_ms 低位、高位；PLAY=40～5000，STOP=0 |
| 6 | CRC-8，poly=0x07、init=0、非 reflected、xorout=0，計算 byte 1～5 |

DONE/ERROR 回傳原請求的 seq、note、duration，不新增另一個目標音符來源。主控只有在等待狀態且三者皆吻合才接受 DONE。PIC A 對不支援音域／時值與播放中收到新 PLAY 回 ERROR；不自動中斷舊 PLAY。相同的正在播放命令會被忽略，最近完成的相同命令會重新回 DONE；STOP 永遠優先停止並回 DONE。

封包解析有 30 ms byte gap timeout；CRC 錯誤時搜尋剩餘資料的下一個 SOF 重新同步。SOF 可以合法出現在 payload。上層不自動重試 PLAY，以免不明狀態下重播；通訊故障送 STOP 並顯示錯誤，由使用者按鍵重新握手。沒有收到 STOP 不代表播放器一定立即停止，但 PIC A 自身的 5000 ms 音長上限可避免無限持續發聲。UART 並無保證送達功能。

## 開發介面

`core.h` 為不依賴晶片暫存器的介面：`packet_encode/packet_feed`、`note_hz10`、`pitch_hz10`、`game_init/game_step`。`game_step` 每次輸入時間、一次按鍵事件、可選回覆與可選音高，輸出狀態及 `send/tx`，方便電腦端測試。硬體層是 `board.h` 的初始化、UART I/O，以及主控的 ADC/LCD。

韌體使用 XC8 提供的 `<xc.h>` 與標準整數／字串函式，沒有外接韌體 library。MIDI 轉換只用 Python 標準函式庫；電腦端 `player_cli.py` 在實際開啟 UART 時使用 pyserial，dry-run 不需額外套件。進階功能如 SD 卡、USB、複音、即時 MIDI 串流與音色合成沒有納入本版。

暫存器與 DIP-40 腳位依 [Microchip PIC18F2420/2520/4420/4520 原廠資料表 DS39631E](https://ww1.microchip.com/downloads/aemDocuments/documents/OTH/ProductDocuments/DataSheets/39631E.pdf) 核對；CCP1CON 的 0010 為比較符合時翻轉輸出（第 16 章）。
