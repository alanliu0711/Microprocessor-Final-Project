import argparse
import json
import os
import struct

try:
    import mido
except ImportError:
    mido = None


def _read_vlq(data, pos):
    val = 0
    while True:
        b = data[pos]
        pos += 1
        val = (val << 7) | (b & 0x7F)
        if not (b & 0x80):
            return val, pos


def _load_midi_tracks_smf(midi_path):
    """純標準函式庫 Standard MIDI File (SMF) 解析器，供未安裝 mido 時作為 fallback。"""
    with open(midi_path, "rb") as f:
        data = f.read()

    if len(data) < 14 or data[:4] != b"MThd":
        raise ValueError(f"無效的 MIDI 檔頭: {midi_path}")

    header_len, _fmt, num_tracks, division = struct.unpack(">IHHH", data[4:14])
    if division & 0x8000:
        raise ValueError("不支援 SMPTE 時間分割格式 (請改用 ticks-per-beat MIDI 或安裝 mido)")

    pos = 8 + header_len
    raw_events = []
    order = 0

    for track_idx in range(num_tracks):
        if pos + 8 > len(data) or data[pos:pos + 4] != b"MTrk":
            raise ValueError(f"MIDI 音軌 {track_idx} 檔頭損毀: {midi_path}")
        track_len = struct.unpack(">I", data[pos + 4:pos + 8])[0]
        end = pos + 8 + track_len
        p = pos + 8
        tick = 0
        running_status = None

        while p < end:
            delta, p = _read_vlq(data, p)
            tick += delta
            if p >= end:
                break
            b = data[p]
            if b == 0xFF:
                p += 1
                meta_type = data[p]
                p += 1
                meta_len, p = _read_vlq(data, p)
                meta_data = data[p:p + meta_len]
                p += meta_len
                if meta_type == 0x51 and meta_len == 3:
                    tempo = (meta_data[0] << 16) | (meta_data[1] << 8) | meta_data[2]
                    raw_events.append((tick, order, track_idx, "set_tempo", None, tempo, 0))
                    order += 1
                else:
                    raw_events.append((tick, order, track_idx, "meta", None, meta_type, 0))
                    order += 1
            elif b in (0xF0, 0xF7):
                p += 1
                sysex_len, p = _read_vlq(data, p)
                p += sysex_len
                running_status = None
                raw_events.append((tick, order, track_idx, "sysex", None, 0, 0))
                order += 1
            elif b >= 0xF0:
                p += 1
                if b in (0xF1, 0xF3):
                    p += 1
                elif b == 0xF2:
                    p += 2
                if b < 0xF8:
                    running_status = None
                raw_events.append((tick, order, track_idx, "other", None, b, 0))
                order += 1
            else:
                if b & 0x80:
                    status = b
                    p += 1
                    running_status = status
                else:
                    if running_status is None:
                        raise ValueError(f"MIDI 音軌 {track_idx} 出現無效的 running status")
                    status = running_status
                hi = status & 0xF0
                ch = status & 0x0F
                if hi in (0xC0, 0xD0):
                    d1 = data[p]
                    p += 1
                    d2 = 0
                else:
                    d1 = data[p]
                    d2 = data[p + 1]
                    p += 2
                if hi == 0x90:
                    raw_events.append((tick, order, track_idx, "note_on", ch, d1, d2))
                elif hi == 0x80:
                    raw_events.append((tick, order, track_idx, "note_off", ch, d1, d2))
                else:
                    raw_events.append((tick, order, track_idx, "other", ch, d1, d2))
                order += 1

        pos = end

    raw_events.sort(key=lambda e: (e[0], e[1]))
    tempo = 500000
    last_tick = 0
    abs_sec = 0.0
    timed_events = []
    for tick, ev_order, track_idx, kind, ch, d1, d2 in raw_events:
        dt = tick - last_tick
        delta_sec = ((tempo * 1e-6) / division) * dt if dt > 0 else 0.0
        abs_sec += delta_sec
        last_tick = tick
        if kind == "set_tempo":
            tempo = d1
        timed_events.append((abs_sec, delta_sec, tick, ev_order, track_idx, kind, ch, d1, d2))

    return num_tracks, timed_events


def _load_midi_tracks(midi_path):
    """載入 MIDI 並保留音軌編號與精確時間，優先使用 mido，未安裝時改用 stdlib SMF fallback。"""
    if mido is None:
        return _load_midi_tracks_smf(midi_path)

    mid = mido.MidiFile(midi_path)
    ticks_per_beat = mid.ticks_per_beat
    raw_events = []
    order = 0
    for track_idx, track in enumerate(mid.tracks):
        tick = 0
        for msg in track:
            tick += msg.time
            if msg.type == "set_tempo":
                raw_events.append((tick, order, track_idx, "set_tempo", None, msg.tempo, 0))
            elif msg.type == "note_on":
                raw_events.append((tick, order, track_idx, "note_on", msg.channel, msg.note, msg.velocity))
            elif msg.type == "note_off":
                raw_events.append((tick, order, track_idx, "note_off", msg.channel, msg.note, msg.velocity))
            else:
                ch = getattr(msg, "channel", None)
                raw_events.append((tick, order, track_idx, msg.type, ch, 0, 0))
            order += 1

    raw_events.sort(key=lambda e: (e[0], e[1]))
    tempo = 500000
    last_tick = 0
    abs_sec = 0.0
    timed_events = []
    for tick, ev_order, track_idx, kind, ch, d1, d2 in raw_events:
        dt = tick - last_tick
        delta_sec = ((tempo * 1e-6) / ticks_per_beat) * dt if dt > 0 else 0.0
        abs_sec += delta_sec
        last_tick = tick
        if kind == "set_tempo":
            tempo = d1
        timed_events.append((abs_sec, delta_sec, tick, ev_order, track_idx, kind, ch, d1, d2))

    return len(mid.tracks), timed_events


def _extract_note_spans(timed_events, track_filter=None):
    """將 MIDI 事件配對成 (start_sec, end_sec, track_idx, ch, note, order) 音符區間，過濾鼓組 (ch=9)。"""
    active = {}
    spans = []
    last_sec = timed_events[-1][0] if timed_events else 0.0

    for abs_sec, _delta_sec, _tick, ev_order, track_idx, kind, ch, d1, d2 in timed_events:
        if track_filter is not None and not track_filter(track_idx):
            continue
        if ch == 9:
            continue
        if kind == "note_on" and d2 > 0:
            key = (track_idx, ch, d1)
            active.setdefault(key, []).append((abs_sec, ev_order))
        elif kind == "note_off" or (kind == "note_on" and d2 == 0):
            key = (track_idx, ch, d1)
            stack = active.get(key)
            if stack:
                start_sec, start_order = stack.pop(0)
                if abs_sec > start_sec:
                    spans.append((start_sec, abs_sec, track_idx, ch, d1, start_order))

    for (track_idx, ch, note), stack in active.items():
        for start_sec, start_order in stack:
            end_sec = max(last_sec, start_sec)
            if end_sec > start_sec:
                spans.append((start_sec, end_sec, track_idx, ch, note, start_order))

    spans.sort(key=lambda s: (s[0], s[5]))
    return spans


def _subtract_melody_spans(main_spans, melody_spans, tolerance_sec=0.030):
    """從主 MIDI 音符區間扣除與主旋律 (同音高、起音誤差 <= tolerance_sec) 對應的音符。"""
    used_main = set()
    for ms, me, _mt, _mc, mp, _mo in melody_spans:
        best_idx = None
        best_key = None
        for idx, (ns, ne, _nt, _nc, np, _no) in enumerate(main_spans):
            if idx in used_main or np != mp:
                continue
            start_diff = abs(ns - ms)
            if start_diff <= tolerance_sec:
                cand_key = (start_diff, abs(ne - me))
                if best_key is None or cand_key < best_key:
                    best_key = cand_key
                    best_idx = idx
        if best_idx is not None:
            used_main.add(best_idx)

    remaining = [s for idx, s in enumerate(main_spans) if idx not in used_main]
    return remaining, len(used_main)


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

    def translate_file(self, midi_path, melody_midi_path=None, melody_track=None, match_tolerance_ms=30.0):
        if melody_midi_path is not None and melody_track is not None:
            raise ValueError("--melody-midi 與 --melody-track 不可同時指定")
        if melody_midi_path is not None:
            return self._translate_with_melody_midi(midi_path, melody_midi_path, match_tolerance_ms)
        if melody_track is not None:
            return self._translate_with_melody_track(midi_path, melody_track)
        return self._translate_default(midi_path)

    def _translate_default(self, midi_path):
        events = []

        # ★ 第 0 筆：加入 4-Byte 檔頭封包 [0x48('H'), 0x44('D'), 0xFD(檔頭碼), 總音軌數]
        # 0x4844 換算成十進位整數是 18500
        events.append([0x4844, 0xFD, self.num_channels])

        pending_delay_sec = 0.0
        seen_at_tick = set()

        if mido is not None:
            mid = mido.MidiFile(midi_path)
            msg_iter = (
                (msg.time, msg.type, getattr(msg, 'channel', None),
                 getattr(msg, 'note', 0), getattr(msg, 'velocity', 0))
                for msg in mid
            )
        else:
            _ntrks, timed = _load_midi_tracks_smf(midi_path)
            msg_iter = (
                (delta_sec, kind, ch, d1, d2)
                for _abs_sec, delta_sec, _tick, _ord, _ti, kind, ch, d1, d2 in timed
            )

        for msg_time, msg_type, msg_channel, msg_note, msg_velocity in msg_iter:
            pending_delay_sec += msg_time
            if msg_time > 0:
                seen_at_tick.clear()

            # 過濾掉打擊樂器頻道 (Channel 10 / 索引 9)
            if msg_channel == 9:
                continue

            if msg_type == 'note_on' and msg_velocity > 0:
                key = ('on', msg_note)
                if key in seen_at_tick:
                    continue
                seen_at_tick.add(key)
                ch = self.allocate_channel(msg_note)
                if ch is not None:
                    self._append_events_with_delay(events, pending_delay_sec, ch + 1, msg_note)
                    pending_delay_sec = 0.0

            elif msg_type == 'note_off' or (msg_type == 'note_on' and msg_velocity == 0):
                key = ('off', msg_note)
                if key in seen_at_tick:
                    continue
                seen_at_tick.add(key)
                ch = self.release_channel(msg_note)
                if ch is not None:
                    self._append_events_with_delay(events, pending_delay_sec, ch + 1, 0)
                    pending_delay_sec = 0.0

        # ★ 最後一筆：加上曲終結束碼 [0x00, 0x00, 0xFE(結束碼), 0x00]
        events.append([0, 0xFE, 0])
        return events

    def _translate_with_melody_midi(self, midi_path, melody_midi_path, match_tolerance_ms=30.0):
        _main_tracks, main_timed = _load_midi_tracks(midi_path)
        _mel_tracks, mel_timed = _load_midi_tracks(melody_midi_path)

        main_spans = _extract_note_spans(main_timed)
        melody_spans = _extract_note_spans(mel_timed)
        accomp_spans, matched_count = _subtract_melody_spans(
            main_spans, melody_spans, tolerance_sec=match_tolerance_ms / 1000.0
        )
        print(
            f"主旋律鎖定 (ch 1): {len(melody_spans)} 音符；"
            f"自伴奏扣除重複主旋律 {matched_count} 音符，剩餘伴奏 {len(accomp_spans)} 音符 (ch 2..{self.num_channels})。"
        )
        return self._merge_melody_and_accomp(melody_spans, accomp_spans)

    def _translate_with_melody_track(self, midi_path, melody_track):
        num_tracks, timed = _load_midi_tracks(midi_path)
        if melody_track < 0 or melody_track >= num_tracks:
            raise ValueError(
                f"--melody-track {melody_track} 超出範圍，檔案 '{midi_path}' 共有 {num_tracks} 軌 (0..{num_tracks - 1})"
            )

        melody_spans = _extract_note_spans(timed, track_filter=lambda ti: ti == melody_track)
        accomp_spans = _extract_note_spans(timed, track_filter=lambda ti: ti != melody_track)
        print(
            f"主旋律音軌鎖定 (track {melody_track} -> ch 1): {len(melody_spans)} 音符；"
            f"其餘非鼓組音軌伴奏 {len(accomp_spans)} 音符 (ch 2..{self.num_channels})。"
        )
        return self._merge_melody_and_accomp(melody_spans, accomp_spans)

    def _merge_melody_and_accomp(self, melody_spans, accomp_spans):
        """將主旋律鎖定在 ch 1 (單音/和弦取最高音)，其餘伴奏分配到 ch 2..N 且絕不重複或搶佔 ch 1。"""
        buckets = {}

        def get_bucket(sec):
            key = int(round(sec * 1_000_000))
            b = buckets.get(key)
            if b is None:
                b = {"sec": sec, "mel_off": [], "mel_on": [], "acc_off": [], "acc_on": []}
                buckets[key] = b
            return b

        for start_sec, end_sec, _ti, _ch, note, _ord in melody_spans:
            get_bucket(start_sec)["mel_on"].append(note)
            get_bucket(end_sec)["mel_off"].append(note)

        for start_sec, end_sec, _ti, _ch, note, _ord in accomp_spans:
            get_bucket(start_sec)["acc_on"].append(note)
            get_bucket(end_sec)["acc_off"].append(note)

        events = [[0x4844, 0xFD, self.num_channels]]
        accomp_channels = max(0, self.num_channels - 1)
        accomp_alloc = PicMidiTranslator(num_channels=accomp_channels, steal_mode=self.steal_mode)
        mel_note = None
        emitted_ms = 0

        def emit(target_ms, ch, note):
            nonlocal emitted_ms
            delay_ms = max(0, target_ms - emitted_ms)
            emitted_ms += delay_ms
            while delay_ms > 65535:
                events.append([65535, 0, 0])
                delay_ms -= 65535
            events.append([delay_ms, ch, note])

        for time_us in sorted(buckets):
            bucket = buckets[time_us]
            target_ms = int(round(bucket["sec"] * 1000))

            # 1. 先處理同一時間點的 note_off (釋放聲道並避免殘留重複音)
            if accomp_channels > 0 and bucket["acc_off"]:
                seen_off = set()
                for note in bucket["acc_off"]:
                    if note in seen_off:
                        continue
                    seen_off.add(note)
                    slot = accomp_alloc.release_channel(note)
                    if slot is not None:
                        emit(target_ms, slot + 2, 0)

            if mel_note is not None and mel_note in bucket["mel_off"]:
                emit(target_ms, 1, 0)
                mel_note = None

            # 2. 主旋律 note_on 鎖定於 ch 1 (單音；同拍和弦取最高音；取代舊音時先 note_off 再 note_on)
            if bucket["mel_on"]:
                new_mel = max(bucket["mel_on"])
                if mel_note is not None:
                    emit(target_ms, 1, 0)
                    mel_note = None
                if accomp_channels > 0:
                    dup_slot = accomp_alloc.release_channel(new_mel)
                    if dup_slot is not None:
                        emit(target_ms, dup_slot + 2, 0)
                emit(target_ms, 1, new_mel)
                mel_note = new_mel

            # 3. 伴奏 note_on 僅分配於 ch 2..N，絕不搶佔 ch 1 且不與 ch 1 同時重複同音高
            if accomp_channels > 0 and bucket["acc_on"]:
                seen_on = set()
                for note in bucket["acc_on"]:
                    if note in seen_on or note == mel_note:
                        continue
                    seen_on.add(note)
                    slot = accomp_alloc.allocate_channel(note)
                    if slot is not None:
                        emit(target_ms, slot + 2, note)

        events.append([0, 0xFE, 0])
        return events

    def _append_events_with_delay(self, events, delay_sec, ch, note):
        delay_ms = int(round(delay_sec * 1000))
        while delay_ms > 65535:
            events.append([65535, 0, 0])
            delay_ms -= 65535
        events.append([delay_ms, ch, note])


def save_to_output_folder(midi_path, num_channels, events, output_path=None):
    if output_path is None:
        output_dir = "output"
        os.makedirs(output_dir, exist_ok=True)
        base_name = os.path.splitext(os.path.basename(midi_path))[0]
        output_path = os.path.join(output_dir, f"{base_name}.json")
    else:
        out_dir = os.path.dirname(output_path)
        if out_dir:
            os.makedirs(out_dir, exist_ok=True)

    output_data = {
        "source_file": os.path.basename(midi_path),
        "num_channels": num_channels,
        "total_events": len(events),
        "format": "4-Byte: [Delay_H/0x48, Delay_L/0x44, Channel/0xFD/0xFE, Note/Channels]",
        "events": events
    }

    with open(output_path, "w", encoding="utf-8") as f:
        json.dump(output_data, f, indent=2)

    print(f"轉譯成功！共 {len(events)} 筆指令 (含檔頭與結束碼)，已儲存至 '{output_path}'。")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="將 MIDI 轉譯為 PIC18F4520 專用的 4-Byte 樂譜資料")
    parser.add_argument("midi_file", help="輸入的 MIDI 檔案路徑 (例如: song.mid)")
    parser.add_argument("channels", type=int, help="要轉換的音軌/蜂鳴器數量 (1~5)")
    melody_group = parser.add_mutually_exclusive_group()
    melody_group.add_argument(
        "--melody-midi",
        help="手動擷取的主旋律 MIDI 路徑；將主旋律鎖定於 ch 1，並自伴奏扣除重複主旋律音符後分配至 ch 2..N"
    )
    melody_group.add_argument(
        "--melody-track",
        type=int,
        help="主 MIDI 中已分離主旋律的音軌索引 (0 起算)；將該音軌鎖定於 ch 1，其餘非鼓組音軌分配至 ch 2..N"
    )
    parser.add_argument(
        "--output",
        help="自訂輸出 JSON 檔案路徑 (預設為 output/<檔名>.json)"
    )
    args = parser.parse_args()

    if args.channels < 1 or args.channels > 5:
        print("錯誤：目前五蜂鳴器韌體支援 1 ~ 5 軌！")
        exit(1)

    try:
        print(f"正在解析 '{args.midi_file}' -> 目標 {args.channels} 音軌...")
        translator = PicMidiTranslator(num_channels=args.channels, steal_mode='oldest')
        pic_events = translator.translate_file(
            args.midi_file,
            melody_midi_path=args.melody_midi,
            melody_track=args.melody_track,
        )

        save_to_output_folder(args.midi_file, args.channels, pic_events, output_path=args.output)

    except FileNotFoundError as exc:
        missing = exc.filename or args.midi_file
        print(f"找不到檔案 '{missing}'，請確認路徑是否正確。")
        exit(1)
    except ValueError as exc:
        print(f"錯誤：{exc}")
        exit(1)
