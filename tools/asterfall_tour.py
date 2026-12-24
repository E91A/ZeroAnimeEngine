"""Record the Asterfall tour from the engine with its original instrumental score.

Build the capture executable with build.cmd tour first. No decoded frame
sequence is written to disk. Gameplay clips also include the native game mix.
"""
import argparse
from pathlib import Path
import shutil
import subprocess
import wave

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
RATE = 48000


def score(path, chapter=None):
    """Two bars per cut, 120 BPM. Harp, celesta, and a bowed accompaniment."""
    # Bass, upper voicing, melody (eighth-note onset and pitch).
    bars = [
        (38, (57, 61, 64, 66), ((1, 78), (4, 76), (6, 73))),
        (37, (57, 59, 64, 69), ((0, 76), (5, 73), (7, 71))),
        (35, (54, 57, 62, 66), ((0, 74), (3, 73), (5, 71))),
        (31, (55, 59, 62, 69), ((0, 69), (4, 66), (6, 69))),
        (40, (55, 59, 62, 66), ((0, 71), (3, 74), (4, 76), (7, 78))),
        (33, (55, 57, 61, 64), ((0, 76), (4, 73), (6, 69))),
        (30, (54, 57, 62, 64), ((0, 78), (3, 81), (6, 85))),
        (31, (55, 59, 62, 66), ((0, 83), (5, 78), (7, 76))),
        (35, (54, 57, 62, 66), ((0, 78), (6, 74))),
        (33, (57, 59, 61, 64), ((0, 76), (3, 73), (6, 71))),
        (40, (55, 59, 62, 66), ((0, 71), (5, 78), (7, 79))),
        (35, (54, 57, 61, 62), ((0, 78), (4, 73), (6, 74))),
        (31, (55, 59, 62, 66), ((0, 71), (4, 78), (6, 81))),
        (33, (57, 59, 64, 67), ((0, 83), (3, 81), (6, 76))),
        (38, (54, 57, 61, 64), ((0, 78), (3, 76), (4, 73), (6, 69))),
        (26, (57, 62, 64, 66), ((0, 74), (1, 81))),
    ]
    # Each gameplay walk gets its own arrangement of the city theme.
    key = 0
    if chapter == "visit":
        bars = bars[:4] + bars[-4:]
    elif chapter == "loft":
        bars, key = bars[8:], -5
    elif chapter == "court":
        bars, key = bars[4:8]+bars[-4:], 3
    elif chapter == "ride":
        bars, key = bars[2:6]+bars[10:12]+bars[-2:], 5
    elif chapter == "bridge":
        # The house loft has a softer restatement before the royal theme.
        bars = (bars[:8] + bars[8:14] + bars[:2] +
                [(bass-5, tuple(n-5 for n in chord), tuple((t,n-5) for t,n in melody))
                 for bass, chord, melody in bars[6:12]] + bars[2:6] + bars[8:])
    mix = np.zeros((2*len(bars)*RATE, 2), np.float32)

    def play(start, pitch, volume, pan, voice):
        pos = round(start * RATE)
        clip = mix[pos:pos + 4*RATE]
        t = np.arange(len(clip)) / RATE
        phase = t * (2*np.pi*440 * 2**((pitch+key-69)/12))
        if voice == "bow":
            env = np.minimum(t/.43, 1) * np.exp(-2.51*np.maximum(t-1.72, 0))
            phi = phase + .096*np.sin(t*32.1)
            y = .52*np.sin(phi*.998) + .4*np.sin(phi*1.003)
            y += .18*np.sin(phi*2.002) + .061*np.sin(phi*3)
        else:
            bell = voice == "bell"
            env = (1 - np.exp(-t*181)) * np.exp(-t * (1.42 if bell else 2.8))
            y = np.sin(phase) + .28*np.sin(phase*2.002)*np.exp(-t*2.1)
            y += .16*np.sin(phase*(3.974 if bell else 3.005))*np.exp(-t*5.7)
            if bell:
                y = .79*y + .21*np.sin(phase*1.002)
        wet = y * env * volume
        clip[:, 0] += wet*np.sqrt(.5-.5*pan)
        clip[:, 1] += wet*np.sqrt(.5+.5*pan)

    for i, (bass, chord, melody) in enumerate(bars):
        start = i * 2
        play(start, bass, .221, 0, "bow")
        play(start, bass+12, .156, -.18, "harp")
        for j, p in enumerate(chord):
            play(start+j*.013, p-12, .071, (.28, -.39, -.22, .45)[j], "bow")
        arp = (0, 1, 2, 1, 3, 1, 2, 1) if i%2 == 0 else (0, 2, 3, 1, 2, 0, 1, 2)
        for k, idx in enumerate(arp[:4] if i == len(bars)-1 else arp):
            play(start+k*.25+.014*(k%2), chord[idx], .107*(1-.116*(k%4)), -.46+idx*.22, "harp")
        for beat, note in melody:
            play(start+beat*.25, note, .135, .12, "harp" if chapter=="loft" else "bell")
            if chapter == "court" and beat == 0:
                play(start, note-12, .076, .38, "bow")
    for ms, level in ((45, .123), (108, .117), (272, .148), (388, .105), (741, .084)):
        n = ms * RATE // 1000
        mix[n:] += level * mix[:-n, ::-1]
    mix[:RATE//2] *= np.linspace(0, 1, RATE//2)[:, None]
    mix[-2*RATE:] *= np.linspace(1, 0, 2*RATE)[:, None] ** 1.3
    mix *= .82 / np.abs(mix).max()
    with wave.open(str(path), "wb") as stream:
        stream.setparams((2, 2, RATE, 0, "NONE", "PCM"))
        stream.writeframes((32767*mix).astype("<i2").tobytes())


ROUTES = {
    "visit": ("Bakery", "Dawn Bakery", "Meet Marin at the counter and step back into the market"),
    "loft": ("Home", "Hearth House", "Climb to a sleeping loft and return to the street"),
    "court": ("Palace", "Hall of the Morning Star", "Speak to Regent Lio and walk up the royal dais"),
    "ride": ("Lift", "Meridian Observatory", "Ride the lift and see the city from the upper deck"),
}


def chapter_file(path, title, labels, seconds):
    """Add seek points without splitting or re-encoding a camera take."""
    meta = [";FFMETADATA1", f"title=Asterfall | {title}", "artist=ZeroAnimeEngine"]
    ends = [start for start, _ in labels[1:]] + [seconds*1000]
    for (start, name), end in zip(labels, ends):
        meta.extend(["[CHAPTER]", "TIMEBASE=1/1000", f"START={start}", f"END={end}", f"title={name}"])
    path.write_text("\n".join(meta)+"\n", encoding="utf-8")
    return path.name


def mix_gameplay(movie, video, chapters, score_path, metadata=None):
    """Use the game mixer as the default track and keep the music selectable."""
    effects = movie.with_suffix(".effects.wav")
    with wave.open(str(effects), "wb") as target:
        target.setparams((2,2,RATE,0,"NONE","PCM"))
        for chapter in chapters:
            samples = np.fromfile(movie.parent/(chapter+".pcm"), dtype="<i2")
            if len(samples) != (68 if chapter == "bridge" else 16)*RATE*2 or not samples.any():
                raise ValueError(f"{chapter} contains invalid game audio")
            frames = samples.reshape(-1,2).astype(np.float32)
            frames[:RATE//4] *= np.linspace(0,1,RATE//4)[:,None]
            frames[-RATE//2:] *= np.linspace(1,0,RATE//2)[:,None]
            target.writeframes(frames.astype("<i2").tobytes())
    temp = movie.with_suffix(".mux.mp4")
    source = ["-f","concat"] if Path(video).suffix == ".ffconcat" else []
    tags = ["-i", metadata, "-map_metadata","3","-map_chapters","3"] if metadata else []
    subprocess.run([shutil.which("ffmpeg"), "-y", "-nostdin", "-v", "error", *source,
                    "-i", video, "-i", effects, "-i", score_path, *tags,
                    "-map", "0:v", "-map", "1:a", "-map", "2:a", "-c:v", "copy",
                    "-c:a", "aac", "-b:a", "192k", "-disposition:a:0", "default",
                    "-disposition:a:1", "0", "-metadata:s:a:0", "handler_name=Game audio",
                    "-metadata:s:a:1", "handler_name=Original score",
                    "-movflags", "+faststart", temp], cwd=movie.parent, check=True)
    temp.replace(movie)


def record(chapter=None):
    continuous = chapter == "bridge"
    realtime = chapter in ROUTES or continuous
    duration = 68 if continuous else 16 if realtime else 32
    ffmpeg = shutil.which("ffmpeg")
    app = ROOT / "build/AsterfallTour.exe"
    if not (app.exists() and ffmpeg):
        raise SystemExit("Install FFmpeg and run build.cmd tour first.")
    out = ROOT / "build" / ("doors" if chapter else "city")
    out.mkdir(parents=True, exist_ok=True)
    suffix = ("Bridge" if continuous else ROUTES[chapter][0] if realtime else
              "Interiors" if chapter else "")
    stem = "Asterfall-" + suffix if suffix else "Asterfall"
    mode = ["--" + chapter] if chapter else []
    audio = out / (stem + ".wav" if mode else "score.wav")
    score(audio, chapter)
    # Gameplay sequences use the native-resolution HUD and record every tick.
    movie = out / (stem + ".mp4")
    temp = movie.with_suffix(".partial.mp4")
    args = [ffmpeg, "-y", "-nostdin", "-v", "error", "-f", "rawvideo", "-pix_fmt", "rgba",
            "-video_size", "1920x1080" if realtime else "3840x2160", "-framerate", "60" if realtime else "30", "-i", "pipe:0", "-i", str(audio),
            "-vf", "scale=1920:1080:flags=lanczos:out_color_matrix=bt709,format=yuv420p,"
            f"fade=t=in:d=0.4,fade=t=out:st={duration-.7:.1f}:d=0.7",
            "-c:v", "libx264", "-preset", "fast", "-crf", "16", "-color_primaries", "bt709",
            "-colorspace", "bt709", "-color_trc", "bt709", "-c:a", "aac", "-b:a", "192k",
            "-movflags", "+faststart", "-metadata", f"title={stem} | ZeroAnimeEngine", str(temp)]
    with subprocess.Popen([app, "--render", *mode], cwd=ROOT, stdout=subprocess.PIPE) as game:
        with game.stdout:
            subprocess.run(args, stdin=game.stdout, check=True)
        if game.wait():
            raise SystemExit("The game stopped during capture.")
    if realtime:
        chapters = None
        if continuous:
            chapters = chapter_file(out/"bridge-chapters.txt", "From the bridge to the throne", [
                (0, "Starwater Bridge"), (6600, "Dawn Bakery"), (16500, "Astral Steps"),
                (25500, "Hearth House"), (43000, "Crown Terrace"), (52100, "Hall of the Morning Star"),
            ], duration)
        mix_gameplay(movie, temp, (chapter,), audio, chapters)
        temp.unlink()
    else:
        temp.replace(movie)
    print(f"{movie} ({movie.stat().st_size/2**20:.1f} MiB)")


def gameplay():
    """Join the four uncut recordings without a lossy video re-encode."""
    out = ROOT / "build/doors"
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        raise SystemExit("Install FFmpeg first.")
    clips = ["ffconcat version 1.0"]
    labels = []
    for i, (slug, title, _) in enumerate(ROUTES.values()):
        clips.extend([f"file 'Asterfall-{slug}.mp4'", "duration 16.000"])
        labels.append((16000*i, title))
    chapter_file(out/"chapters.txt", "Walk Inside", labels, 16*len(ROUTES))
    (out/"walks.ffconcat").write_text("\n".join(clips)+"\n", encoding="utf-8")
    audio = out / "Asterfall-Gameplay.wav"
    with wave.open(str(audio),"wb") as target:
        target.setparams((2,2,RATE,0,"NONE","PCM"))
        for slug, _, _ in ROUTES.values():
            with wave.open(str(out/f"Asterfall-{slug}.wav"),"rb") as src:
                if src.getnframes()!=16*RATE:
                    raise ValueError(f"{slug} has the wrong duration")
                target.writeframes(src.readframes(16*RATE))
    movie = out / "Asterfall-Gameplay.mp4"
    mix_gameplay(movie, "walks.ffconcat", ROUTES, audio, "chapters.txt")
    print(f"{movie} ({movie.stat().st_size/2**20:.1f} MiB)")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--interiors", dest="chapter", action="store_const", const="interiors",
                       help="Record the eight interior shots")
    for option, (_, _, action) in ROUTES.items():
        group.add_argument("--"+option, dest="chapter", action="store_const", const=option, help=action)
    group.add_argument("--bridge", dest="chapter", action="store_const", const="bridge",
                       help="Record a single 68-second walk across Asterfall")
    group.add_argument("--gameplay", action="store_true", help="Record and join all gameplay chapters")
    args = parser.parse_args()
    if args.gameplay:
        for option in ROUTES:
            record(option)
        gameplay()
    else:
        record(args.chapter)
