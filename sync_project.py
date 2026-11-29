import json
import re
import sys
from pathlib import Path


# ★ 2026-11-29 独立工作区版：本工具已从各固件仓库里抽出来放在单独目录，
#   所以不再靠 __file__ 的 parents[2] 反推仓库根 —— 改成命令行传仓库路径。
#   用法： python sync_project.py E:\music_dj_idf6
if len(sys.argv) > 1:
    ROOT = Path(sys.argv[1]).resolve()
else:
    ROOT = Path(__file__).resolve().parents[2]
    if not (ROOT / "main" / "display" / "roboeyes_adapter.cc").exists():
        print("用法: python sync_project.py <固件仓库根目录>")
        print("例如: python sync_project.py E:\\music_dj_idf6")
        sys.exit(1)
SOURCE = ROOT / "main" / "display" / "roboeyes_adapter.cc"
OUTPUT = Path(__file__).resolve().parent / "blogger_emotions.js"

MOODS = {
    "DEFAULT": 0,
    "TIRED": 1,
    "ANGRY": 2,
    "HAPPY": 3,
    "SURPRISED": 4,
    "SLEEPY": 5,
    "EVIL": 6,
    "LOVING": 7,
    "LAUGHING": 8,
    "FUNNY": 9,
    "SAD": 10,
    "CRYING": 11,
    "EMBARRASSED": 12,
    "SHOCKED": 13,
    "THINKING": 14,
    "WINKING": 15,
    "COOL": 16,
    "DELICIOUS": 17,
    "KISSY": 18,
    "SILLY": 19,
    "CONFUSED": 20,
    "SPEAKING": 21,
}


def split_values(initializer):
    values = []
    start = 0
    depth = 0
    for index, char in enumerate(initializer):
        if char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
        elif char == "," and depth == 0:
            value = initializer[start:index].strip()
            if value:
                values.append(value)
            start = index + 1
    tail = initializer[start:].strip()
    if tail:
        values.append(tail)
    return values


def table_rows(source, name):
    match = re.search(
        rf"\bstatic\s+const\s+\w+\s+{re.escape(name)}\s*\[\s*\]\s*=\s*\{{",
        source,
    )
    if not match:
        raise ValueError(f"Could not find {name} initializer in {SOURCE}")

    opening = source.find("{", match.start())
    depth = 0
    closing = None
    for index in range(opening, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                closing = index
                break
    if closing is None:
        raise ValueError(f"Unclosed initializer for {name}")

    body = source[opening + 1 : closing]
    rows = []
    for row in split_values(body):
        row = row.strip()
        if not (row.startswith("{") and row.endswith("}")):
            raise ValueError(f"Unexpected row in {name}: {row[:80]}")
        rows.append(split_values(row[1:-1]))
    return rows


def scalar(value):
    value = value.strip()
    if value in MOODS:
        return MOODS[value]
    return int(value, 0)


def aggregate(value):
    value = value.strip()
    if not (value.startswith("{") and value.endswith("}")):
        raise ValueError(f"Expected aggregate initializer, got {value}")
    return [scalar(part) for part in split_values(value[1:-1])]


def assign_eye(style, eye, right=False):
    keys = [
        "eyeW", "eyeH", "rTop", "rBot", "sTop", "sBot",
        "pupilSize", "pupilX", "pupilY", "pShape", "pW", "pH",
        "pRadius", "heart", "heartLobe", "heartGap", "heartLobeY", "heartTip",
    ]
    if len(eye) != len(keys):
        raise ValueError(f"Expected {len(keys)} eye values, got {len(eye)}")
    suffix = "R" if right else ""
    for key, value in zip(keys, eye):
        style[key + suffix] = value


def assign_lid(style, prefix, lid, right=False):
    keys = ["", "W", "H", "X", "Y", "Rad"]
    if len(lid) != len(keys):
        raise ValueError(f"Expected {len(keys)} lid values, got {len(lid)}")
    suffix = "R" if right else ""
    for field, value in zip(keys, lid):
        style[prefix + field + suffix] = value


def main():
    source = SOURCE.read_text(encoding="utf-8")
    source = re.sub(r"/\*.*?\*/|//[^\n]*", "", source, flags=re.DOTALL)
    styles = {}

    for row in table_rows(source, "kEyeStyles"):
        if len(row) != 14:
            raise ValueError(f"Unexpected kEyeStyles row length: {len(row)}")
        mood = scalar(row[0])
        style = {}
        assign_eye(style, aggregate(row[1]))
        assign_lid(style, "lidTop", aggregate(row[2]))
        assign_lid(style, "lidBot", aggregate(row[3]))
        style["eyeSplit"] = scalar(row[4])
        assign_eye(style, aggregate(row[5]), right=True)
        style["lidSplit"] = scalar(row[6])
        assign_lid(style, "lidTop", aggregate(row[7]), right=True)
        assign_lid(style, "lidBot", aggregate(row[8]), right=True)
        style["pPulse"] = scalar(row[9])
        style["pPulseAmp"] = scalar(row[10])
        style["pPulseMode"] = scalar(row[11])
        style["pPulsePeriod"] = scalar(row[12])
        style["sleepZ"] = scalar(row[13])
        styles[str(mood)] = style

    for row in table_rows(source, "kMoodPupilMotions"):
        if len(row) != 17:
            raise ValueError(f"Unexpected kMoodPupilMotions row length: {len(row)}")
        (mood, enabled, x1, y1, x2, y2, travel_ms, hold_a, hold_b,
         r_split, rx1, ry1, rx2, ry2, r_travel, r_hold_a, r_hold_b) = [
            scalar(value) for value in row
        ]
        if mood == 255 or not enabled:
            continue
        styles.setdefault(str(mood), {}).update({
            "pMove": 1,
            "pPathAx": x1,
            "pPathAy": y1,
            "pPathBx": x2,
            "pPathBy": y2,
            "pTravel": travel_ms,
            "pHoldA": hold_a,
            "pHoldB": hold_b,
            "pPathSplit": r_split,
            "pPathRx1": rx1,
            "pPathRy1": ry1,
            "pPathRx2": rx2,
            "pPathRy2": ry2,
            "pPathRTravel": r_travel,
            "pPathRHoldA": r_hold_a,
            "pPathRHoldB": r_hold_b,
        })

    for row in table_rows(source, "kMoodStates"):
        if len(row) != 15:
            raise ValueError(f"Unexpected kMoodStates row length: {len(row)}")
        mood = scalar(row[0])
        flags = scalar(row[1])
        values = [scalar(value) for value in row[2:]]
        (blink_i, blink_v, idle_i, idle_v, h_amp, v_amp, pulse_amp,
         pulse_mode, pulse_period, sleep_z, cyclops_scale, cyclops_off_x,
         cyclops_off_y) = values
        style = styles.setdefault(str(mood), {})
        style.update({
            "blink": bool(flags & (1 << 0)),
            "idle": bool(flags & (1 << 1)),
            "curious": bool(flags & (1 << 2)),
            "cyclops": bool(flags & (1 << 3)),
            "sweat": bool(flags & (1 << 4)),
            "tear": bool(flags & (1 << 5)),
            "hflicker": bool(flags & (1 << 6)),
            "vflicker": bool(flags & (1 << 7)),
            "pulse": bool(flags & (1 << 8)),
            "lovingDeco": bool(flags & (1 << 9)),
            "blinkI": blink_i,
            "blinkV": blink_v,
            "idleI": idle_i,
            "idleV": idle_v,
            "hAmp": h_amp,
            "vAmp": v_amp,
            "pulseAmp": pulse_amp,
            "pulseMode": pulse_mode,
            "pulsePeriod": pulse_period,
            "sleepZ": sleep_z,
            "cyclopsScale": cyclops_scale,
            "cyclopsOffX": cyclops_off_x,
            "cyclopsOffY": cyclops_off_y,
        })

    for row in table_rows(source, "kMoodOffsets"):
        if len(row) != 5:
            raise ValueError(f"Unexpected kMoodOffsets row length: {len(row)}")
        mood, *offsets = [scalar(value) for value in row]
        styles.setdefault(str(mood), {}).update(
            dict(zip(["offX", "offY", "offXR", "offYR"], offsets))
        )

    for row in table_rows(source, "kMoodEyeBases"):
        if len(row) != 3:
            raise ValueError(f"Unexpected kMoodEyeBases row length: {len(row)}")
        mood, left, right = [scalar(value) for value in row]
        styles.setdefault(str(mood), {}).update(
            {"eyeBase": left, "eyeBaseR": right}
        )

    mouth_keys = [
        "mShape", "mW", "mH", "mX", "mY", "mRad", "mPulse", "mPulseAmp",
        "mPulseMode", "mPulsePeriod", "mHole", "mHoleW", "mHoleH",
        "mHoleX", "mHoleY", "mHoleRad",
    ]
    for row in table_rows(source, "kMoodMouths"):
        if len(row) != 17:
            raise ValueError(f"Unexpected kMoodMouths row length: {len(row)}")
        mood = scalar(row[0])
        values = [scalar(value) for value in row[1:]]
        styles.setdefault(str(mood), {}).update(dict(zip(mouth_keys, values)))

    if set(styles) != {str(mood) for mood in range(22)}:
        raise ValueError(f"Expected 22 project moods, found {sorted(styles)}")

    payload = {"version": 1, "styles": styles}
    OUTPUT.write_text(
        "window.BLOGGER_EMOTIONS = "
        + json.dumps(payload, ensure_ascii=False, indent=2)
        + ";\n",
        encoding="utf-8",
    )
    print(f"Synced {len(styles)} blogger emotions from {SOURCE} to {OUTPUT}")


if __name__ == "__main__":
    main()
