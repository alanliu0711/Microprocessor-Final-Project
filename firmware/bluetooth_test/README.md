# HC-05與TM1637獨立測試

兩個PIC18F4520測試各自有`main()`及組態位元，請分開編譯。雙向通訊版可只接HC-05，七段顯示指令原型需另外接四位TM1637模組（HW-069）。

## 接線

斷電後接線。PIC的第11、32腳接5V，第12、31腳接GND。使用實測的1428電平轉換板時，`HV`接5V，`LV`接3.3V，PIC、電平轉換板、HC-05和顯示器共地。HC-05使用標示3.6～6V供電、3.3V UART的轉接板，`VCC`接5V，`EN`與`STATE`留空。

| 路徑 | 接法 |
| --- | --- |
| HC-05送給PIC | HC-05 `TXD` → 轉換板Chan1 `TXI` → 同組`TXO` → PIC第26腳`RC7/RX` |
| PIC送給HC-05 | PIC第25腳`RC6/TX` → 轉換板Chan2 `TXO` → 同組`TXI` → HC-05 `RXD` |
| TM1637顯示器 | `CLK`接PIC第19腳`RD0`，`DIO`接第20腳`RD1`，`VCC`接5V，`GND`共地 |

轉換板的`RXI`、`RXO`留空。接PIC前先拆掉迴路測試的短接線。正式播放器把`RD0`和`RD1`分配給蜂鳴器，測顯示器時請將這兩腳與蜂鳴器斷開。整合腳位請見[腳位與硬體資源分配](../../PINS.md)。

## 建置與燒錄

1. 在MPLAB X建立獨立的PIC18F4520專案，選XC8 4.00及PIC18Fxxxx_DFP 1.8.178。雙向測試在Source Files只加入`hc05_display_norst.c`，顯示測試只加入`hc05_show.c`。
2. 將最佳化設為`-O0`。在 **XC8 Linker → Additional options → Extra linker options** 加入 `-Wl,-pinit=04h`。兩份韌體使用內部8MHz，並在原始碼設定`MCLRE=OFF`。整合時依播放器的組態設定統一。
3. 使用PICkit 4，將 **Program Speed** 設為 **Low**。目標板使用外部5V時，保持PICkit供電關閉。按 **Make and Program Device Main Project**，等Output顯示`Programming/Verify complete`後再測試。

## 實機測試

先在Windows配對HC-05，找出它的**傳出（Outgoing）COM埠**。以下用`COM14`示範，執行時請填入你自己的埠號。兩組測試均使用UART 9600 baud、8N1，指令以LF或CRLF結尾。

| 韌體 | 電腦端指令 |
| --- | --- |
| `hc05_display_norst.c` | `.\test.ps1 -PortName COM14` |
| `hc05_show.c` | `.\test_show.ps1 -PortName COM14` |

雙向通訊版已用500毫秒指令間隔實測`PING`、`PINK`、`PING`，回覆依序為`PONG`、`ERR`、`PONG`。想先單測HC-05，可在PIC與轉換板斷開時，斷電短接HC-05的`TXD`與`RXD`。重新上電後使用`.\test.ps1 -PortName COM14 -Loopback`，預期收到原字串。

顯示原型開機先顯示`88:88`，接著顯示`0000`。以下指令的回覆與實際畫面均已確認。

| 指令 | 回覆 | 畫面 |
| --- | --- | --- |
| `SHOW 1234` | `OK` | `1234` |
| `SHOW 0042` | `OK` | `0042` |
| `SHOW ABCD` | `ERR` | 維持`0042` |

顯示原型也支援`PING`。主機每次等收到回覆後再送下一筆。`OK`表示PIC接受指令並送出顯示資料，執行腳本時仍要目視核對畫面。若逾時發生在開啟COM埠，先確認HC-05通電、配對與傳出埠。正式版的曲目傳輸、SD 寫入與播放器整合見 [`music_player/`](../music_player/)；此資料夾僅保留獨立硬體測試。

