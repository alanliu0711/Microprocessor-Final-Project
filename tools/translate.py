import argparse
import json
import os
import time
import mido
import serial

class PicMidiTranslator:
    def __init__(self, num_channels=3, steal_mode='oldest'):
        self.num_channels = num_channels
        self.steal_mode = steal_mode
        self.channels = [None] * num_channels
        self.usage_order = []

    def allocate_channel(self, note):
        if note in self.channels:
            return self.channels.index(note)

        for ch in range(self.num_channels):
            if self.channels[ch] is None:
                self.channels[ch] = note
                self.usage_order.append(ch)
                return ch

        if self.steal_mode == 'oldest' and self.usage_order:
            oldest_ch = self.usage_order.pop(0)
            self.channels[oldest_ch] = note
            self.usage_order.append(oldest_ch)
            return oldest_ch

        return None

    def release_channel(self, note):
        if note in self.channels:
            ch = self.channels.index(note)
            self.channels[ch] = None
            if ch in self.usage_order:
                self.usage_order.remove(ch)
            return ch
        return None

    def translate_file(self, midi_path):
        mid = mido.MidiFile(midi_path)
        events = []

        # ★ 第 0 筆：加入 4-Byte 檔頭封包 [0x48('H'), 0x44('D'), 0xFD(檔頭碼), 總音軌數]
        # 0x4844 換算成十進位整數是 18500
        events.append([0x4844, 0xFD, self.num_channels])

        pending_delay_sec = 0.0
        seen_at_tick = set()

        for msg in mid:
            pending_delay_sec += msg.time
            if msg.time > 0:
                seen_at_tick.clear()

            # 過濾掉打擊樂器頻道 (Channel 10 / 索引 9)
            if hasattr(msg, 'channel') and msg.channel == 9:
                continue

            if msg.type == 'note_on' and msg.velocity > 0:
                key = ('on', msg.note)
                if key in seen_at_tick:
                    continue
                seen_at_tick.add(key)
                ch = self.allocate_channel(msg.note)
                if ch is not None:
                    self._append_events_with_delay(events, pending_delay_sec, ch + 1, msg.note)
                    pending_delay_sec = 0.0

            elif msg.type == 'note_off' or (msg.type == 'note_on' and msg.velocity == 0):
                key = ('off', msg.note)
                if key in seen_at_tick:
                    continue
                seen_at_tick.add(key)
                ch = self.release_channel(msg.note)
                if ch is not None:
                    self._append_events_with_delay(events, pending_delay_sec, ch + 1, 0)
                    pending_delay_sec = 0.0

        # ★ 最後一筆：加上曲終結束碼 [0x00, 0x00, 0xFE(結束碼), 0x00]
        events.append([0, 0xFE, 0])
        return events

    def _append_events_with_delay(self, events, delay_sec, ch, note):
        delay_ms = int(round(delay_sec * 1000))
        while delay_ms > 65535:
            events.append([65535, 0, 0])
            delay_ms -= 65535
        events.append([delay_ms, ch, note])

def save_to_output_folder(midi_path, num_channels, events):
    output_dir = "output"
    os.makedirs(output_dir, exist_ok=True)

    base_name = os.path.splitext(os.path.basename(midi_path))[0]
    output_path = os.path.join(output_dir, f"{base_name}.json")

    output_data = {
        "source_file": os.path.basename(midi_path),
        "num_channels": num_channels,
        "total_events": len(events),
        "format": "4-Byte: [Delay_H/0x48, Delay_L/0x44, Channel/0xFD/0xFE, Note/Channels]",
        "events": events
    }

    with open(output_path, "w", encoding="utf-8") as f:
        json.dump(output_data, f, indent=2)

    print(f"[模式 0] 轉譯成功！共 {len(events)} 筆指令 (含檔頭與結束碼)，已儲存至 '{output_path}'。")

def send_to_bluetooth(events, port, baudrate=115200):
    try:
        ser = serial.Serial(port, baudrate, timeout=1)
        print(f"[模式 1] 成功連線至藍牙 {port} (Baudrate: {baudrate})，2秒後開始傳輸...")
        time.sleep(2)
    except Exception as e:
        print(f"無法開啟藍牙序列埠 {port}: {e}")
        return

    try:
        total = len(events)
        for idx, (val16, ch, note) in enumerate(events, 1):
            byte0 = (val16 >> 8) & 0xFF
            byte1 = val16 & 0xFF
            packet = bytes([byte0, byte1, ch, note])
            ser.write(packet)
            time.sleep(0.002)

            if idx % 100 == 0 or idx == total:
                print(f"\r傳輸進度: {idx}/{total} 筆 ({idx*100//total}%)", end="")

        print("\n樂譜傳輸完成！PIC18F4520 已收到完整音軌資訊並正在播放。")

    except KeyboardInterrupt:
        print("\n傳輸手動中斷！發送結束碼...")
        ser.write(bytes([0x00, 0x00, 0xFE, 0x00]))
    finally:
        ser.close()

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="將 MIDI 轉譯為 PIC18F4520 專用的 4-Byte 樂譜資料")
    parser.add_argument("midi_file", help="輸入的 MIDI 檔案路徑 (例如: song.mid)")
    parser.add_argument("channels", type=int, help="要轉換的音軌/蜂鳴器數量 (1~5)")
    parser.add_argument("mode", type=int, nargs="?", default=0, choices=[0, 1],
                        help="功能選擇: 0 = 輸出至 output 資料夾 (預設), 1 = 透過藍牙傳送")
    parser.add_argument("-p", "--port", type=str, default="COM5", help="藍牙 COM Port (預設: COM5)")
    parser.add_argument("-b", "--baud", type=int, default=115200, help="藍牙 UART 鮑率 (預設: 115200)")

    args = parser.parse_args()

    if args.channels < 1 or args.channels > 5:
        print("錯誤：目前五蜂鳴器韌體支援 1 ~ 5 軌！")
        exit(1)

    try:
        print(f"正在解析 '{args.midi_file}' -> 目標 {args.channels} 音軌...")
        translator = PicMidiTranslator(num_channels=args.channels, steal_mode='oldest')
        pic_events = translator.translate_file(args.midi_file)

        if args.mode == 0:
            save_to_output_folder(args.midi_file, args.channels, pic_events)
        elif args.mode == 1:
            send_to_bluetooth(pic_events, port=args.port, baudrate=args.baud)

    except FileNotFoundError:
        print(f"找不到檔案 '{args.midi_file}'，請確認路徑是否正確。")
