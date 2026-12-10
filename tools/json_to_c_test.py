import argparse
import json
import os

MAX_SAFE_BYTES = 24000

def convert_json_to_c_txt(json_path):
    with open(json_path, "r", encoding="utf-8") as f:
        data = json.load(f)

    events = data["events"]
    source_name = data.get("source_file", os.path.basename(json_path))
    num_channels = data.get("num_channels", 5)

    output_dir = "output"
    os.makedirs(output_dir, exist_ok=True)
    base_name = os.path.splitext(os.path.basename(json_path))[0]
    txt_path = os.path.join(output_dir, f"{base_name}_c_array.txt")

    lines = []
    lines.append(f"// 來源樂曲: {source_name} | 設定音軌數: {num_channels}")
    lines.append("const uint8_t test_song_stream[] = {")

    byte_count = 0
    truncated = False

    for idx, (val16, ch, note) in enumerate(events):
        if byte_count + 8 > MAX_SAFE_BYTES and ch != 0xFE:
            truncated = True
            break

        b0 = (val16 >> 8) & 0xFF
        b1 = val16 & 0xFF
        b2 = ch & 0xFF
        b3 = note & 0xFF

        if b2 == 0xFD:
            comment = f"// 檔頭: 宣告 {b3} 音軌"
        elif b2 == 0xFE:
            comment = "// 曲終結束碼"
        elif b2 == 0x00:
            comment = f"// 純延遲 {val16} ms"
        else:
            action = f"音符 {b3:3d}" if b3 > 0 else "靜音 OFF"
            comment = f"// 延遲 {val16:5d}ms -> 蜂鳴器 #{b2} {action}"

        lines.append(f"    0x{b0:02X}, 0x{b1:02X}, 0x{b2:02X}, 0x{b3:02X},  {comment}")
        byte_count += 4

    if truncated:
        lines.append("    0x00, 0x00, 0xFE, 0x00   // [自動截斷] 達 PIC18F4520 記憶體安全上限，強制結束")
        byte_count += 4

    lines.append("};")

    with open(txt_path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))

    print(f"✅ 轉換完成！已產生 C 語言陣列檔：'{txt_path}'（共 {byte_count} Bytes）")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="將 JSON 轉為 C 陣列 .txt 檔")
    parser.add_argument("json_file", help="輸入的 JSON 檔案路徑")
    args = parser.parse_args()

    try:
        convert_json_to_c_txt(args.json_file)
    except FileNotFoundError:
        print(f"找不到檔案 '{args.json_file}'")
