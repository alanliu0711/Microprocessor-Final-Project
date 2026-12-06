# 第 19 組 PIC18F4520 直笛音準遊戲

兩顆 PIC18F4520 分別負責示範音播放與遊戲主控，讓玩家先聽後吹，依直笛音準獲得提示與分數。

- [專題大綱 PDF](<19_PIC18F4520直笛音準遊戲_專題大綱.pdf>)
- [專題大綱 DOCX](<19_PIC18F4520直笛音準遊戲_專題大綱.docx>)
- [專題大綱 Markdown](<專題大綱.md>)
- [大綱要求檢查](<大綱要求檢查.md>)

已填入第 19 組五位組員姓名及學號。PDF 由確認版 DOCX 直接匯出，已檢查為 A4 一頁，包含完整架構圖與預計分工。

## 目前進度（2026/12/06）

已整理雙 PIC 韌體、兩個 MPLAB X 專案、MIDI 轉換與測試工具。兩份韌體已用 XC8 4.00 建置成功；13 項 Python 測試與同一份韌體 C 核心測試通過。**目前尚未接線，未完成實機驗收。**

本版以 PIC18F4520 DIP-40、5 V、內部 8 MHz ×4 PLL、平行介面 LCD1602 為預設。LCD 型號、麥克風與放大器模組尚未確認，請先核對零件再接線。程式先支援單聲部 C5～C7，播放方波示範音。

- [接線表與材料](docs/HARDWARE.md)
- [從零接板與逐步驗收](docs/BRINGUP.md)
- [軟體設計、計時與 UART 協定](docs/DESIGN.md)
- [驗證結果與實機待辦](docs/VALIDATION.md)

## 協作分工與硬體交接

**硬體接線由其他組員負責。** 目前軟體端已提供韌體、建置腳本、UART 測試工具、腳位表與接板驗收步驟，供負責硬體的組員使用。

| 工作 | 負責與交接內容 |
| --- | --- |
| 軟體與整合 | 維護雙 PIC 韌體、遊戲流程、音高辨識、通訊協定與電腦端測試；依實測結果修正程式 |
| 硬體接線 | 由其他組員確認零件型號、搭建供電／ICSP／LCD／UART／收音與播放電路，依接板文件分階段驗證 |
| 實機驗收 | 接線完成後共同驗證；硬體端回傳零件型號、接線照片、燒錄結果及量測／異常紀錄，再更新驗收表 |

負責接線的組員請先看 [材料與腳位表](docs/HARDWARE.md)，再依 [逐步接板流程](docs/BRINGUP.md) 測試。若零件與目前預設不同，先回報 LCD 介面、麥克風與放大器型號，讓軟體端確認是否需要調整驅動或設定。個別組員姓名與實際細項分工尚未指定，專題大綱中的個人分工仍屬提案階段的預計分工。

## 建置與燒錄

在本資料夾開啟 PowerShell：

```powershell
.\build.ps1
# 也可分別建置
.\build.ps1 -Role player
.\build.ps1 -Role controller
```

腳本先檢查 `pic18f4520.h`，再以 `-mdfp=C:/Users/alanl/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8` 編譯。換電腦可傳入 `-Compiler`、`-Dfp`。本機沙箱執行曾使 XC8 無診斷結束，一般環境建置成功；遇到此情形先用一般 PowerShell 執行。每次建置會移除所選角色的舊 HEX/ELF，避免誤用過期產物。

| 晶片 | MPLAB X 開啟專案 | 腳本輸出 |
| --- | --- | --- |
| PIC A：播放端 | `mplab/Player.X` | `build/player/player.hex` |
| PIC B：遊戲主控 | `mplab/Controller.X` | `build/controller/controller.hex` |

兩個專案各有一個 `main()`，沿用既有由 IDE 產生且含有效 `-mdfp` 的 Makefile。使用 IDE 時確認 XC8 4.00，燒錄工具由 Simulator 改成現場 PICkit。IDE 產物位於各 `.X/dist/default/production/`。也可用 MPLAB IPE 匯入腳本產生的 HEX。**兩個 HEX 不可對調。**

## 遊戲操作

1. 上電顯示 `Recorder game / Press to start`，按鍵開始。
2. PIC B 要求 PIC A 停止並回覆，確認連線後播放第一音。
3. `Listen` 聽示範，完成後等待 250 ms；`Blow` 時才開始收音評分。
4. `Too low`／`Too high` 表示偏低／偏高；`In tune - hold` 表示保持音準。
5. 連續五個視窗在 ±2% 內得 10 分，三秒未完成則該題 0 分，之後換題。
6. 預設〈小星星〉開頭 14 題，最高 140 分，休止不計分。按鍵可隨時停止並重新開始。

本版是逐音「先聽再吹」，MIDI 時值用於示範音，整局不維持原曲的連續節奏。辨識目前採週期交點估測，仍須用真實直笛確認諧波、氣音與環境聲的影響。

## 電腦端驗證

```powershell
.\test.ps1
python tools/player_cli.py play --note 72 --ms 500 --dry-run
```

核心測試需 Python 3.10+ 與 Visual Studio C++ Build Tools，直接編譯韌體共用的 C 程式。UART 工具的 `--dry-run` 不需接板；實際使用 `--port COM5` 才需要安裝 `pyserial`，完整步驟見接板文件。

## 換曲

```powershell
python tools/midi_to_song.py songs/twinkle.mid -o songs/song.h
python tools/midi_to_song.py "旋律.mid" --track 1 --channel 0 --transpose 12 -o songs/song.h
.\build.ps1 -Role controller
```

支援 SMF 0/1、PPQN、tempo map、running status 與休止；軌道／通道從 0 編號。音域 C5～C7（72～96），音長 40～5000 ms，最多 512 個事件。不支援複音、延音踏板、非中心 pitch bend、SMPTE、打擊樂通道。MIDI 在電腦轉成 Flash 表，執行遊戲時不需電腦。
