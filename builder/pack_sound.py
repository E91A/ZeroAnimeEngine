"""Pack Shiomi's Sound originals into the two 48 kHz runtime banks.

Run from the root with numpy, scipy and ffmpeg. Originals stay in the ignored
build/sound/source/<take>/ directories. Only WAV files are used here.
"""
from pathlib import Path
import json
import struct
import subprocess
import wave
import numpy as np
from scipy.signal import find_peaks
import za_export as za

SOURCE = Path("build/sound/source")
TARGET = Path("assets/audio")
SCENE = Path("assets/scenes/asterfall.zascene")
SR = 48000
SCORE = ("bridge", "market", "quay", "sunset", "night", "home", "shop", "palace")
BEDS = ("street", "crowd", "water", "crickets", "rail", "hearth", "teacups", "hall", "room", "motor")
EVENTS = ("cursor", "confirm", "back", "mood", "talk", "photo", "lift", "shopbell",
          "open", "close", "jump", "land")
ENTRY = struct.Struct("<32s4I")


def cast():
    def unpack(fmt):
        return struct.unpack(fmt, f.read(struct.calcsize(fmt)))

    with SCENE.open("rb") as f:
        h = unpack(za._FMT_SCENE_HDR)
        if h[:2] != (za.ZA_MAGIC_SCENE, za.ZA_ASSET_VERSION):
            raise ValueError("Invalid scene")
        f.seek(struct.calcsize(za._FMT_REF)*sum(h[2:6])+struct.calcsize(za._FMT_INST)*h[6], 1)
        for i in range(h[7]):
            ch = unpack(za._FMT_CHAR)
            if ch[11] & za.ZA_CHAR_NPC:
                yield i, ch[0].split(b"\0")[0].decode(), ch[13].split(b"\0")[0].decode()


def source(key):
    wav, = (SOURCE/key).glob("*.wav")
    with wave.open(str(wav), "rb") as f:
        if f.getframerate() != SR or f.getsampwidth() != 2 or f.getnchannels() != 2:
            raise ValueError(f"{key} must be 48 kHz stereo PCM16")
        return np.frombuffer(f.readframes(f.getnframes()), "<i2").reshape(-1, 2).astype("f")/32768


def envelope(x, size=240):
    return np.sqrt(np.mean(x[:len(x)//size*size].reshape(-1, size)**2, axis=1))


def level(x, rms, peak):
    power = envelope(x.reshape(-1))
    active = power[power > power.max()*.035]
    if not len(active):
        raise ValueError("Silent clip")
    gain = min(rms/np.sqrt(np.mean(active**2)), peak/np.max(np.abs(x)))
    return np.rint(x*(32767*gain)).astype("<i2")


def loop(x, overlap):
    # Wrap the overlap onto the end so playback crosses an original sample
    # boundary. The last sample blends into the one preceding the new start.
    n = round(overlap*SR)
    weight = np.linspace(0, 1, n, dtype="f")[:, None]
    x[-n:] += (x[:n]-x[-n:])*weight
    return x[n:]


def splice(x, start, end):
    n = 240
    blend = np.linspace(0, 1, n, dtype="f")
    joint = x[start-n:start]*(1-blend)+x[end-n:end]*blend
    return np.concatenate((x[:start-n], joint, x[end:]))


def trim(x, speech=False):
    if speech:
        # Keep breaths but shorten long gaps inside a single subtitle.
        v = envelope(x)
        quiet = v < v.max()*.028
        pauses = np.where(np.diff(np.r_[False, quiet, False]))[0].reshape(-1, 2)
        for start, end in reversed(pauses):
            if end-start > 135 and start and end<len(v):
                x = splice(x, (start+47)*240, (end-47)*240)
    a = envelope(x)
    edges = np.flatnonzero(a > a.max()*(.012 if speech else .019))
    pad = 12 if speech else 2
    x = x[max(0, edges[0]-pad)*240:(edges[-1]+28)*240].copy()
    n = min(len(x)//3, 960)
    x[:96] *= np.linspace(0, 1, 96)
    x[-n:] *= np.linspace(1, 0, n)
    return level(x, .155 if speech else .18, .90)


def stride_peaks(x):
    power = envelope(x)
    peaks, _ = find_peaks(power, height=power.max()*.12, distance=76)
    return sorted(sorted(peaks, key=lambda p: -power[p])[:4])


def split_page(x, center):
    # Prefer the center of the longest quiet interval near the scripted gap.
    a = envelope(x)
    quiet = a < a.max()*.018
    intervals = np.where(np.diff(np.r_[False, quiet, False]))[0].reshape(-1, 2)
    choices = [(end-start-abs((start+end)/2-center*200)*.42, (start+end)*120)
               for start, end in intervals if end-start >= 14 and start > 100 and end < len(a)-100]
    if not choices:
        raise ValueError("Specify a manual page boundary")
    return max(choices)[1]


def ima(x):
    # Microsoft IMA WAV stereo, 1024-byte independently decodable blocks.
    raw = subprocess.check_output(["ffmpeg", "-v", "error", "-f", "s16le", "-ar", str(SR),
                                   "-ac", "2", "-i", "-", "-c:a", "adpcm_ima_wav",
                                   "-block_size", "1024", "-f", "wav", "-"], input=x.tobytes())
    offset = 12
    while raw[offset:offset+4] != b"data":
        size, = struct.unpack_from("<I", raw, offset+4)
        offset += 8+size+(size&1)
    data = raw[offset+8:]
    if len(data) != (len(x)+1016)//1017*1024:
        raise ValueError("Unexpected IMA block layout")
    return data


def write_bank(name, records):
    payload = bytearray()
    entries = []
    for key, x in records:
        if len(key) >= 32 or not len(x):
            raise ValueError(key)
        stereo = x.ndim == 2
        data = ima(x) if stereo else x.tobytes()
        entries.append((key, len(x), len(payload), len(data), 2 if stereo else 1))
        payload.extend(data)
    path = TARGET/(name+".zabank")
    start = 16+len(entries)*ENTRY.size
    with path.with_suffix(".tmp").open("wb") as file:
        file.write(struct.pack("<4s3I", b"ZAS1", SR, len(entries), start+len(payload)))
        for key, frames, offset, size, channels in sorted(entries):
            file.write(ENTRY.pack(key.encode(), frames, start+offset, size, channels))
        file.write(payload)
    path.with_suffix(".tmp").replace(path)
    print(f"{path}: {len(entries)} clips, {path.stat().st_size/1048576:.1f} MiB")


def score_take(key):
    x = source(key)
    # Join the contrasting sections with a short decrescendo. Keep the
    # original tempo, running time and the natural break in the palace cue.
    fade = {"palace": 1.65, "sunset": 1.3, "quay": .42}
    if key in fade:
        n = round(fade[key]*SR)
        x[60*SR-n:60*SR] *= np.linspace(1, 0, n, dtype="f")[:, None]
        x[60*SR:60*SR+4800] *= np.linspace(0, 1, 4800, dtype="f")[:, None]
    return x


def beds():
    for key in SCORE+BEDS:
        x = score_take(key) if key in SCORE else source("garden" if key == "crickets" else key)
        if key == "bridge":
            x = x[:int(SR*78.5)]
        if key == "rail":
            x = x[:int(SR*6.8)]
        if key == "crickets":
            x = x[SR:27*SR]
        if key == "hearth":
            x = np.tanh(x*18)
        if key in SCORE:
            overlap = {"quay": .39, "sunset": .82, "palace": .62, "market": .25}
            yield key, level(loop(x, overlap.get(key, .08)), .145, .86)
        else:
            yield key, level(loop(x, 1.35), .048 if key == "crickets" else .13, .80)


def dialogue_key(index, name, line):
    h = 2166136261
    for byte in (name+"|"+line).encode():
        h = ((h ^ byte)*16777619) & 0xffffffff
    return f"npc{index}_{h:08x}"


def actions(cuts):
    for key in EVENTS:
        x = source(key).mean(axis=1)
        start, end = cuts.get(key, (0, len(x)/SR))
        yield key, trim(x[round(start*SR):round(end*SR)])
    for i in range(6):
        key = "steps"+str(i)
        x = source(key).mean(axis=1)
        marks = cuts.get(key, [p/200 for p in stride_peaks(x)])
        if len(marks) != 4:
            raise ValueError(key)
        for j, t in enumerate(marks):
            yield f"step{i}_{j}", trim(x[max(0, round((t-.108)*SR)):round((t+.31)*SR)])
    for i, name, script in cast():
        key = f"npc{i}"
        info = cuts[key]
        if [name, script] != [info["name"], info["script"]]:
            raise ValueError(f"Stale recording for {name}")
        x = source(info.get("take", key)).mean(axis=1)
        pages = script.split("|")
        if "range" in info:
            lo, hi = info["range"]
            x = x[round(lo*SR):round(hi*SR)]
        if info.get("range", [0])[0] == 0:
            x[:int(.05*SR)] = 0  # Reference-boundary tick before the spoken line.
        if "splice" in info:
            x = splice(x, *(round(t*SR) for t in info["splice"]))
        if len(pages) == 2:
            mark = round(info["cut"]*SR) if "cut" in info else split_page(x, info["gap"])
            segments = (x[:mark], x[mark:])
        else:
            segments = (x,)
        for line, segment in zip(pages, segments, strict=True):
            yield dialogue_key(i, name, line), trim(segment, True)


if __name__ == "__main__":
    TARGET.mkdir(parents=True, exist_ok=True)
    write_bank("shiomi", beds())
    write_bank("events", actions(json.loads(Path("builder/sound_cuts.json").read_text())))
