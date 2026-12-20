# PIC18F4520 正式版腳位（DIP-40）

此表對應 `firmware/music_player/` 的 **SD＋藍牙＋直笛遊戲整合版**。供電：PIC 5 V，VDD 腳 11／32、VSS 腳 12／31；MCLR 腳 1 以 10 kΩ 上拉至 5 V。所有模組共地。

## 目錄

- [PIC 腳位總表](#pic-腳位總表)
- [PIC 主電源與重置](#pic-主電源與重置)
- [PICkit 4 燒錄器](#pickit-4-燒錄器icsp)
- [microSD 模組](#microsd-模組spi)
- [TFT 顯示器](#tft-顯示器spi)
- [HC-05 藍牙模組](#hc-05-藍牙模組)
- [五個無源蜂鳴器](#五個無源蜂鳴器)
- [四顆按鍵](#四顆按鍵)
- [麥克風](#麥克風)
- [計時器與介面](#計時器與介面)
- [建置與實機驗證](#建置與實機驗證)

## PIC 腳位總表

| PIC 腳號 | 腳位 | 正式版用途 |
| --- | --- | --- |
| 2 | RA0／AN0 | MAX4466 OUT，類比直笛收音 |
| 3 | RA1 | 保留，七段顯示器已移除 |
| 4 | RA2 | 保留，七段顯示器已移除 |
| 15 | RC0 | 返回、暫停／繼續、長按終止；低電位按下 |
| 17 | RC2 | microSD CS |
| 18 | RC3／SCK | microSD 與 TFT 共用 SPI 時脈 |
| 19～22、27 | RD0～RD4 | 五個無源蜂鳴器的訊號腳 |
| 23 | RC4／SDI | microSD MISO |
| 24 | RC5／SDO | microSD 與 TFT 共用 SPI MOSI |
| 25 | RC6／TX | 經電平轉換接 HC-05 RXD |
| 26 | RC7／RX | 經電平轉換接 HC-05 TXD |
| 28 | RD5 | TFT CS，需 3.3 V 電平轉換或合適分壓 |
| 29 | RD6 | TFT DC，需 3.3 V 電平轉換 |
| 30 | RD7 | TFT RES，需 3.3 V 電平轉換 |
| 33～35 | RB0～RB2 | 上一項、下一項、確定及播放效果鍵；低電位按下 |
| 39～40 | RB6／PGC、RB7／PGD | PICkit 燒錄，保留 |

MAX4466 與 HC-05 轉接板的供電依各自模組規格；專案使用的 MAX4466 與標示 3.6～6 V 供電的 HC-05 轉接板接 5 V。PIC 與 TFT、藍牙 UART 之間維持原已實測的電平轉換接法。TFT CS 不可接地，也不可直接接 PIC 的 5 V 輸出。

**兩個 SPI 裝置共用 RC3／RC5**，各有獨立 CS。讀 SD 時 TFT CS 必須為高；畫 TFT 時 SD CS 必須為高。TFT 不接 RC4，不會驅動 SD 的 MISO。七段顯示器已從整合版移除，RA1／RA2 不需接線。

## 各模組接線

請斷電接線。下列 PIC 腳號皆為 PIC18F4520 的 DIP-40 實體腳號。模組端依板上的標示對照，並將所有電源與模組的 GND 接到同一地線。

圖上的箭頭表示訊號方向，直線表示實體連接。每一張圖下方可查模組端的腳位名稱與接法。

### PIC 主電源與重置

```mermaid
flowchart LR
    V5["板端 5 V"] --- VDD["PIC VDD · 11、32"]
    GND["共地 GND"] --- VSS["PIC VSS · 12、31"]
    V5 --- R["10 kΩ 上拉"] --- MCLR["PIC MCLR／VPP · 1"]
    VPP["PICkit 4 VPP · 1"] --- MCLR
```

| PIC 腳位 | 接法 |
| --- | --- |
| VDD（11、32） | 兩腳都接板端 5 V |
| VSS（12、31） | 兩腳都接 GND |
| MCLR／VPP（1） | 經 10 kΩ 電阻上拉至 5 V，並接到 PICkit 的 VPP |

正式韌體使用 PIC 內部振盪器，無須外接晶振。

### PICkit 4 燒錄器（ICSP）

```mermaid
flowchart LR
    VPP["PICkit 1 · VPP／MCLR"] --> MCLR["PIC MCLR／VPP · 1"]
    VDD["PICkit 2 · VDD 感測"] --- PWR["板端 5 V"]
    VSS["PICkit 3 · VSS"] --- GND["共地 GND"]
    PGD["PICkit 4 · PGD"] <--> RB7["PIC RB7／PGD · 40"]
    PGC["PICkit 5 · PGC"] --> RB6["PIC RB6／PGC · 39"]
    AUX["PICkit 6 AUX、7、8｜留空"]
```

| PICkit 4 腳位 | 目標板接法 |
| --- | --- |
| 1 VPP／MCLR | PIC 第 1 腳 MCLR／VPP |
| 2 VDD | 板端 5 V，供 PICkit 感測目標板電壓 |
| 3 VSS／GND | 板端 GND |
| 4 PGD | PIC 第 40 腳 RB7／PGD |
| 5 PGC | PIC 第 39 腳 RB6／PGC |
| 6 AUX、7、8 | 留空 |

使用外接 5 V 電源供電時，在 MPLAB X 關閉 PICkit 的 `Power target circuit`，並保留 VDD 感測與共地接線。PICkit 端以接頭的第 1 腳標記確認方向。 [Microchip PICkit 4 接腳表](https://onlinedocs.microchip.com/oxy/GUID-CE8CBDF8-D51B-4BC5-8EF8-F01B7427113D-en-US-4/GUID-A03031A3-B98D-4579-BE3C-399B78B72D3A.html)

### microSD 模組（SPI）

```mermaid
flowchart LR
    VCC["模組規格電源"] --- SDVCC["microSD VCC"]
    GND["共地 GND"] --- SDGND["microSD GND"]
    RC2["PIC RC2 · 17"] -->|依板規格轉換| CS["microSD CS／SS"]
    RC3["PIC RC3／SCK · 18"] -->|依板規格轉換| SCK["microSD SCK／CLK"]
    RC5["PIC RC5／SDO · 24"] -->|依板規格轉換| MOSI["microSD DI／MOSI"]
    MISO["microSD DO／MISO"] --> RC4["PIC RC4／SDI · 23"]
```

| 模組腳位 | 接法 |
| --- | --- |
| VCC | 依轉接板規格接電源。支援 5 V 供電的轉接板可接 5 V，僅支援 3.3 V 的板接 3.3 V |
| GND | 板端 GND |
| CS／SS | PIC 第 17 腳 RC2 → microSD |
| SCK／CLK | PIC 第 18 腳 RC3／SCK → microSD，與 TFT 共用 PIC 的輸出 |
| DI／MOSI | PIC 第 24 腳 RC5／SDO → microSD，與 TFT 共用 PIC 的輸出 |
| DO／MISO | microSD → PIC 第 23 腳 RC4／SDI |

依轉接板規格核對供電與 SPI 訊號電平。對於只接受 3.3 V 邏輯的輸入，PIC 的 CS、SCK、MOSI 需降為 3.3 V。MISO 由模組輸出，需符合 PIC 的輸入電平要求。

### TFT 顯示器（SPI）

```mermaid
flowchart LR
    VCC["模組規格電源"] --- TFTVCC["TFT VCC"]
    GND["共地 GND"] --- TFTGND["TFT GND"]
    RC3["PIC RC3／SCK · 18"] -->|轉為 3.3 V 邏輯| SCK["TFT SCK／SCL／CLK"]
    RC5["PIC RC5／SDO · 24"] -->|轉為 3.3 V 邏輯| MOSI["TFT MOSI／SDA／DIN"]
    RD5["PIC RD5 · 28"] -->|電平轉換或分壓| CS["TFT CS"]
    RD6["PIC RD6 · 29"] -->|轉為 3.3 V 邏輯| DC["TFT DC／D-C"]
    RD7["PIC RD7 · 30"] -->|轉為 3.3 V 邏輯| RST["TFT RES／RST"]
    BL["依背光規格接線"] --- LED["TFT BL／BLK／LED（若有）"]
    SDO["TFT SDO／MISO（若有）｜留空"]
```

| 模組腳位 | 接法 |
| --- | --- |
| VCC | 依 TFT 轉接板規格接電源。若標示僅支援 3.3 V，就接 3.3 V |
| GND | 板端 GND |
| SCK／SCL／CLK | PIC 第 18 腳 RC3／SCK → 3.3 V 電平轉換 → TFT |
| MOSI／SDA／DIN | PIC 第 24 腳 RC5／SDO → 3.3 V 電平轉換 → TFT |
| CS | PIC 第 28 腳 RD5 → 3.3 V 電平轉換或下述分壓 → TFT |
| DC／D-C | PIC 第 29 腳 RD6 → 3.3 V 電平轉換 → TFT |
| RES／RST | PIC 第 30 腳 RD7 → 3.3 V 電平轉換 → TFT |
| BL／BLK／LED（若有） | 依該模組的背光供電、限流或使能腳規格接線。韌體未分配 PIC 控制腳 |
| SDO／MISO（若有） | 留空 |

TFT 的 CS 可使用第 5 路電平轉換。若沿用專案的電阻分壓接法，RD5 經 1 kΩ 接到 TFT CS，TFT CS 再經 2 kΩ 接 GND。microSD 與 TFT 各有獨立的 CS。

#### TFT CS 電阻分壓接法

```mermaid
flowchart LR
    RD5["PIC RD5 · 28"] --- R1["1 kΩ"] --- CS["TFT CS 分壓點"]
    CS --- R2["2 kΩ"] --- GND["共地 GND"]
```

### HC-05 藍牙模組

```mermaid
flowchart LR
    PWR["板端 5 V（本專題轉接板）"] --- VCC["HC-05 VCC"]
    GND["共地 GND"] --- HCGND["HC-05 GND"]
    RC6["PIC RC6／TX · 25"] -->|電平轉換| RXD["HC-05 RXD"]
    TXD["HC-05 TXD"] -->|電平轉換| RC7["PIC RC7／RX · 26"]
    MODE["HC-05 KEY／EN、STATE（若有）｜未分配 PIC 腳位"]
```

| 模組腳位 | 接法 |
| --- | --- |
| VCC | 專題使用的 3.6～6 V 轉接板接 5 V。其他版本依板規格供電 |
| GND | 板端 GND |
| RXD | PIC 第 25 腳 RC6／TX → 電平轉換 → HC-05 RXD |
| TXD | HC-05 TXD → 電平轉換 → PIC 第 26 腳 RC7／RX |
| KEY／EN、STATE（若有） | 使用正常資料傳輸模式，韌體未分配 PIC 腳位給這些訊號 |

沿用專題已測的 UART 電平轉換接法。轉接板的供電規格與 RXD／TXD 的邏輯電平須分別確認。

### 五個無源蜂鳴器

```mermaid
flowchart LR
    RD0["PIC RD0 · 19"] --- B1["蜂鳴器 1（＋ → −）"] --- GND["共地 GND"]
    RD1["PIC RD1 · 20"] --- B2["蜂鳴器 2（＋ → −）"] --- GND
    RD2["PIC RD2 · 21"] --- B3["蜂鳴器 3（＋ → −）"] --- GND
    RD3["PIC RD3 · 22"] --- B4["蜂鳴器 4（＋ → −）"] --- GND
    RD4["PIC RD4 · 27"] --- B5["蜂鳴器 5（＋ → −）"] --- GND
```

| 蜂鳴器 | 訊號端 | 回路端 |
| --- | --- | --- |
| 1 | PIC 第 19 腳 RD0 | GND |
| 2 | PIC 第 20 腳 RD1 | GND |
| 3 | PIC 第 21 腳 RD2 | GND |
| 4 | PIC 第 22 腳 RD3 | GND |
| 5 | PIC 第 27 腳 RD4 | GND |

每顆蜂鳴器各用一路輸出。若本體有正負標記，正端接訊號腳，負端接 GND。

### 四顆按鍵

```mermaid
flowchart LR
    RB0["PIC RB0 · 33（內部上拉）"] --- S1["上一項"] --- GND["共地 GND"]
    RB1["PIC RB1 · 34（內部上拉）"] --- S2["下一項"] --- GND
    RB2["PIC RB2 · 35（內部上拉）"] --- S3["確定"] --- GND
    V5["板端 5 V"] --- R["10 kΩ 上拉"] --- RC0["PIC RC0 · 15"]
    RC0 --- S4["返回／暫停"] --- GND
```

| 按鍵 | 開關一端 | 開關另一端 | 放開時的上拉 |
| --- | --- | --- | --- |
| 上一項 | PIC 第 33 腳 RB0 | GND | PORTB 內部上拉 |
| 下一項 | PIC 第 34 腳 RB1 | GND | PORTB 內部上拉 |
| 確定 | PIC 第 35 腳 RB2 | GND | PORTB 內部上拉 |
| 返回／暫停／繼續，長按終止 | PIC 第 15 腳 RC0 | GND | RC0 經外部 10 kΩ 電阻接 5 V |

按下時，開關將輸入接到 GND。若使用四腳輕觸開關，選擇兩個在按下時才導通的端子。

### 麥克風

#### 正式版 MAX4466

```mermaid
flowchart LR
    PWR["板端 5 V"] --- VCC["MAX4466 VCC"]
    GND["共地 GND"] --- MICGND["MAX4466 GND"]
    OUT["MAX4466 OUT"] --> RA0["PIC RA0／AN0 · 2"]
```

| 模組腳位 | 接法 |
| --- | --- |
| OUT | PIC 第 2 腳 RA0／AN0 |
| VCC | 專題使用的 MAX4466 模組接 5 V |
| GND | 板端 GND |

#### 有 AO／DO 的四腳麥克風板

僅適用於板上標有 `AO`、`DO`、`VCC`、`GND` 或下列對應標示的類比聲音模組，例如 KY-038。以板上印字辨識各腳。

```mermaid
flowchart LR
    PWR["模組規格電源"] --- VCC["模組 VCC／＋"]
    GND["共地 GND"] --- MICGND["模組 GND／G"]
    AO["模組 AO／A0"] --> RA0["PIC RA0／AN0 · 2"]
    DO["模組 DO／D0｜留空"]
```

| 模組腳位 | 接法 |
| --- | --- |
| AO／A0 | PIC 第 2 腳 RA0／AN0 |
| DO／D0 | 留空 |
| VCC／+ | 依模組規格供電，確認支援 5 V 才接板端 5 V |
| GND／G | 板端 GND |

四腳板的 AO 是音高辨識使用的類比訊號，DO 只提供比較器的門檻結果。使用四腳板替換 MAX4466 時，音高辨識效果需上板驗證。 [KY-038 訊號說明](https://www.sensorkit.joy-it.net/en/sensors/ky-038)

## 計時器與介面

| 資源 | 正式版用途 |
| --- | --- |
| Timer1 | 1 ms 歌曲／按鍵／遊戲時間基準 |
| Timer2 | 50 µs 五聲道蜂鳴器波形中斷 |
| Timer3＋CCP2 | 16／8／4 kHz 硬體定時啟動 ADC 收音 |
| ADC AN0 | MAX4466 10-bit 音訊取樣；`audio_start()` 將 AN0 切為類比 |
| MSSP SPI | SD 與 TFT，在主迴圈依 CS 分時使用 |
| EUSART | HC-05 9600 baud；虛擬螢幕測試版改供電腦使用，不能同時接藍牙 |
| PIC EEPROM | 目前整合建置未使用；最高分保存因 XC8 3.00 容量限制暫停 |

## 建置與實機驗證

整合建置已用 XC8 3.00 `-O2` 編譯成功，程式空間 99.97%、RAM 91.54%（來源 06ac536）。`SONG_SOURCE_FLASH=1` 是沒有 SD 的獨立遊戲測試建置；`TFT_UART_MIRROR=1` 是虛擬螢幕建置。兩者不代表整合版接線。詳細建置方式見 [遊戲說明](firmware/music_player/GAME_GUIDE.md)。

整合版已完成實機測試，涵蓋 TFT／SD／藍牙／蜂鳴器及外接麥克風遊戲。團隊實測未發現蜂鳴器伴奏干擾音高辨識。
