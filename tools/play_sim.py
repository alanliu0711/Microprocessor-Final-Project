import argparse
import json
import sys
import time
import numpy as np
import sounddevice as sd

# 跨平台非阻塞鍵盤讀取工具
try:
    import msvcrt  # Windows
    def get_key():
        if msvcrt.kbhit():
            ch = msvcrt.getch()
            if ch in (b'\x00', b'\xe0'):
                ch2 = msvcrt.getch()
                return {b'H': 'UP', b'P': 'DOWN', b'K': 'LEFT', b'M': 'RIGHT'}.get(ch2, '')
            return ch.decode('utf-8', errors='ignore').lower()
        return None
except ImportError:
    import tty, termios, select  # Mac / Linux
    def get_key():
        dr, _, _ = select.select([sys.stdin], [], [], 0)
        if dr:
            return sys.stdin.read(1).lower()
        return None

class RealtimePicSimulator:
    def __init__(self, events, default_channels=3, sample_rate=44100):
        self.events = events
        self.sample_rate = sample_rate
        self.num_channels = default_channels

        # 讀取檔頭確認音軌數
        for val16, ch, note in events:
            if ch == 0xFD:
                self.num_channels = note
                break

        # === 模擬 PIC18F4520 的即時狀態變數 ===
        self.transpose = 0          # 升降調 (半音數, -12 ~ +12)
        self.tempo_scale = 1.0      # 播放速度倍率 (0.3x ~ 2.5x)
        self.vibrato_on = False     # 震音開關
        self.vibrato_phase = 0.0    # 震音 LFO 相位
        self.duty_cycle = 0.5       # 方波佔空比
        self.paused = False         # 暫停開關
        self.running = True

        # 播放引擎指標
        self.event_idx = 0
        self.delay_samples_left = 0
        self.current_notes = [0] * (self.num_channels + 1)
        self.osc_phases = [0.0] * (self.num_channels + 1)

        # 預先處理開頭所有「延遲為 0」的初始音符
        self._process_due_events()

    def _apply_event(self, ch, note):
        if ch == 0xFD:
            return
        if ch == 0xFE:
            self.running = False
            return
        if 1 <= ch <= self.num_channels:
            self.current_notes[ch] = note

    def _process_due_events(self):
        """推進事件指標，直到遇到下一個需要等待 (delay > 0) 的事件為止"""
        while self.event_idx < len(self.events) and self.running:
            val16, ch, note = self.events[self.event_idx]

            if ch == 0xFD:
                self.event_idx += 1
                continue
            if ch == 0xFE:
                self.event_idx += 1
                self.running = False
                break

            if val16 > 0:
                # 遇到需要等待的事件：先設定倒數取樣數，等時間到了再套用它的音符！
                scaled_ms = val16 / self.tempo_scale
                self.delay_samples_left = int((scaled_ms / 1000.0) * self.sample_rate)
                break
            else:
                # 延遲為 0 的事件：立刻生效，並繼續檢查下一筆是不是也同時發生
                self.event_idx += 1
                self._apply_event(ch, note)

    def audio_callback(self, outdata, frames, time_info, status):
        if not self.running or self.paused:
            outdata.fill(0)
            return

        buffer = np.zeros(frames, dtype=np.float32)
        pos = 0

        while pos < frames and self.running:
            # 如果上一筆事件的等待時間已經倒數完畢，就正式執行該事件，並連帶執行後續 delay=0 的事件
            if self.delay_samples_left <= 0:
                if self.event_idx < len(self.events):
                    val16, ch, note = self.events[self.event_idx]
                    self.event_idx += 1
                    self._apply_event(ch, note)
                    self._process_due_events()
                else:
                    self.running = False
                    break

            if not self.running:
                break

            # 計算這一段要合成多少個取樣點
            step = frames - pos if self.delay_samples_left <= 0 else min(frames - pos, self.delay_samples_left)

            # 震音調變 (Vibrato)
            if self.vibrato_on:
                lfo_t = (self.vibrato_phase + np.arange(step)) / self.sample_rate
                vib_mod = 1.0 + 0.02 * np.sin(2 * np.pi * 6.0 * lfo_t)
                self.vibrato_phase = (self.vibrato_phase + step) % self.sample_rate
            else:
                vib_mod = 1.0

            # 合成所有開啟中的蜂鳴器方波
            for ch in range(1, self.num_channels + 1):
                base_note = self.current_notes[ch]
                if base_note > 0:
                    actual_note = np.clip(base_note + self.transpose, 1, 127)
                    freq = 440.0 * (2.0 ** ((actual_note - 69) / 12.0))

                    phase_inc = (freq * vib_mod) / self.sample_rate
                    if np.isscalar(phase_inc):
                        phases = (self.osc_phases[ch] + np.arange(1, step + 1) * phase_inc) % 1.0
                    else:
                        phases = (self.osc_phases[ch] + np.cumsum(phase_inc)) % 1.0
                    self.osc_phases[ch] = phases[-1]

                    wave = np.where(phases < self.duty_cycle, 1.0, -1.0) * (0.25 / self.num_channels)
                    buffer[pos:pos + step] += wave

            pos += step
            self.delay_samples_left -= step

        outdata[:, 0] = buffer

    def print_status(self):
        vib_str = "開啟 (ON) " if self.vibrato_on else "關閉 (OFF)"
        pause_str = " [已暫停]" if self.paused else ""
        sys.stdout.write(
            f"\r音軌:{self.num_channels} | "
            f"升降調:{self.transpose:+3d} 半音 | "
            f"速度(Tempo):{self.tempo_scale:4.2f}x | "
            f"震音(V):{vib_str} | "
            f"音色佔空比(T):{int(self.duty_cycle*100):2d}%{pause_str}   "
        )
        sys.stdout.flush()

    def run(self):
        print("=" * 75)
        print("🎛️  PIC18F4520 即時蜂鳴器音效模擬器已啟動！")
        print("操作按鍵說明（播放時直接按鍵即可即時生效）：")
        print("  [W / S] : 升半音 (+1) / 降半音 (-1)   |  [R] : 重置所有音效")
        print("  [A / D] : 減慢速度 (-0.1x) / 加快 (+0.1x)")
        print("  [V]     : 切換「魔性震音 (Vibrato)」開關")
        print("  [T]     : 切換「方波音色 (50% 飽滿 / 25% 鼻音 / 12.5% 紅白機尖銳)」")
        print("  [空白鍵]: 暫停 / 繼續                  |  [Q] : 結束播放")
        print("=" * 75)

        duty_modes = [0.5, 0.25, 0.125]
        duty_idx = 0

        old_settings = None
        if 'termios' in sys.modules:
            old_settings = termios.tcgetattr(sys.stdin)
            tty.setcbreak(sys.stdin.fileno())

        try:
            with sd.OutputStream(samplerate=self.sample_rate, channels=1, callback=self.audio_callback, blocksize=1024):
                self.print_status()
                while self.running:
                    key = get_key()
                    if key:
                        if key == 'w':
                            self.transpose = min(12, self.transpose + 1)
                        elif key == 's':
                            self.transpose = max(-12, self.transpose - 1)
                        elif key == 'd':
                            self.tempo_scale = min(2.5, round(self.tempo_scale + 0.1, 1))
                        elif key == 'a':
                            self.tempo_scale = max(0.3, round(self.tempo_scale - 0.1, 1))
                        elif key == 'v':
                            self.vibrato_on = not self.vibrato_on
                        elif key == 't':
                            duty_idx = (duty_idx + 1) % len(duty_modes)
                            self.duty_cycle = duty_modes[duty_idx]
                        elif key == 'r':
                            self.transpose = 0
                            self.tempo_scale = 1.0
                            self.vibrato_on = False
                            duty_idx = 0
                            self.duty_cycle = 0.5
                        elif key == ' ':
                            self.paused = not self.paused
                        elif key == 'q':
                            self.running = False
                            break
                        self.print_status()
                    time.sleep(0.03)
        finally:
            if old_settings:
                termios.tcsetattr(sys.stdin, termios.TCSADRAIN, old_settings)
            print("\n■ 播放結束！")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="即時互動式 PIC18F4520 多聲道音效模擬器")
    parser.add_argument("json_file", help="轉譯好的 JSON 檔案路徑 (例如: output/test.json)")
    args = parser.parse_args()

    try:
        with open(args.json_file, "r", encoding="utf-8") as f:
            data = json.load(f)

        sim = RealtimePicSimulator(data["events"], default_channels=data.get("num_channels", 3))
        sim.run()
    except FileNotFoundError:
        print(f"找不到檔案 '{args.json_file}'，請先執行 translate.py 產生檔案。")
