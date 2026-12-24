"""Record Shiomi with the same dynamic audio as the game. Build with build.cmd tour."""
import argparse
from pathlib import Path
import shutil
import subprocess
import wave

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
RATE = 48000


ROUTES = {
    "visit": ("Bakery", "Dawn Bakery", "Meet Marin at the counter and step back into the market"),
    "loft": ("Home", "Hearth House", "Climb to a sleeping loft and return to the street"),
    "court": ("Palace", "Hall of the Morning Star", "Speak to Regent Lio and walk up the royal dais"),
    "ride": ("Lift", "Meridian Observatory", "Ride the lift and see the city from the upper deck"),
}


def chapter_file(path, title, labels, seconds):
    """Add seek points without splitting or re-encoding a camera take."""
    meta = [";FFMETADATA1", f"title=Shiomi | {title}", "artist=ZeroAnimeEngine"]
    ends = [start for start, _ in labels[1:]] + [round(seconds*1000)]
    for (start, name), end in zip(labels, ends):
        meta.extend(["[CHAPTER]", "TIMEBASE=1/1000", f"START={start}", f"END={end}", f"title={name}"])
    path.write_text("\n".join(meta)+"\n", encoding="utf-8")
    return path.name


def mix_gameplay(movie, video, audio, metadata=None):
    """Mux the live stereo mix after the video pipe closes."""
    source = ["-f","concat"] if Path(video).suffix == ".ffconcat" else []
    tags = ["-i", metadata, "-map_metadata","2","-map_chapters","2"] if metadata else []
    subprocess.run([shutil.which("ffmpeg"), "-y", "-nostdin", "-v", "error", *source,
                    "-i", video, "-i", audio, *tags, "-map", "0:v", "-map", "1:a", "-c:v", "copy",
                    "-c:a", "aac", "-b:a", "192k", "-metadata:s:a:0", "handler_name=Game audio",
                    "-movflags", "+faststart", movie], cwd=movie.parent, check=True)


def record(chapter=None):
    continuous = chapter == "bridge"
    realtime = chapter in ROUTES or continuous
    minimum = 68 if continuous else 16 if realtime else 32
    ffmpeg = shutil.which("ffmpeg")
    app = ROOT / "build/ShiomiTour.exe"
    if not (app.exists() and ffmpeg):
        raise SystemExit("Install FFmpeg and run build.cmd tour first.")
    out = ROOT / "build" / ("doors" if chapter else "city")
    out.mkdir(parents=True, exist_ok=True)
    suffix = ("Bridge" if continuous else ROUTES[chapter][0] if realtime else
              "Interiors" if chapter else "")
    stem = "Shiomi-" + suffix if suffix else "Shiomi"
    mode = ["--" + chapter] if chapter else []
    audio = out / (stem + ".wav")
    # Gameplay sequences use the native-resolution HUD and record every tick.
    movie = out / (stem + ".mp4")
    temp = movie.with_suffix(".partial.mp4")
    args = [ffmpeg, "-y", "-nostdin", "-v", "error", "-f", "rawvideo", "-pix_fmt", "rgba",
            "-video_size", "1920x1080" if realtime else "3840x2160", "-framerate", "60" if realtime else "30", "-i", "pipe:0",
            "-vf", "scale=1920:1080:flags=lanczos:out_color_matrix=bt709,format=yuv420p,"
            "fade=t=in:d=0.4",
            "-c:v", "libx264", "-preset", "fast", "-crf", "16", "-color_primaries", "bt709",
            "-colorspace", "bt709", "-color_trc", "bt709",
            "-movflags", "+faststart", "-metadata", f"title={stem} | ZeroAnimeEngine", str(temp)]
    with subprocess.Popen([app, "--render", *mode], cwd=ROOT, stdout=subprocess.PIPE) as game:
        with game.stdout:
            subprocess.run(args, stdin=game.stdout, check=True)
        if game.wait():
            raise SystemExit("The game stopped during capture.")
    frames = np.fromfile(out / ((chapter or "skyline")+".pcm"), dtype="<i2").reshape(-1,2)
    duration = len(frames)/RATE
    if not minimum <= duration <= minimum+20 or not frames.any():
        raise ValueError(f"{stem} contains invalid game audio")
    frames[:RATE//4] = frames[:RATE//4]*np.linspace(0,1,RATE//4)[:,None]
    frames[-RATE//2:] = frames[-RATE//2:]*np.linspace(1,0,RATE//2)[:,None]
    with wave.open(str(audio),"wb") as target:
        target.setparams((2,2,RATE,0,"NONE","PCM"))
        target.writeframes(frames.tobytes())
    chapters = None
    if continuous:
        chapters = chapter_file(out/"bridge-chapters.txt", "From the bridge to the throne", [
            (0, "Starwater Bridge"), (6600, "Dawn Bakery"), (16500, "Astral Steps"),
            (25500, "Hearth House"), (43000, "Crown Terrace"), (52100, "Hall of the Morning Star"),
        ], duration)
    mix_gameplay(movie, temp, audio, chapters)
    temp.unlink()
    print(f"{movie} ({movie.stat().st_size/2**20:.1f} MiB)")


def gameplay():
    """Join the four uncut recordings without a lossy video re-encode."""
    out = ROOT / "build/doors"
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        raise SystemExit("Install FFmpeg first.")
    clips = ["ffconcat version 1.0"]
    labels = []
    elapsed = 0
    for slug, title, _ in ROUTES.values():
        with wave.open(str(out/f"Shiomi-{slug}.wav"),"rb") as src:
            duration = src.getnframes()/RATE
        clips.extend([f"file 'Shiomi-{slug}.mp4'", f"duration {duration:.6f}"])
        labels.append((round(elapsed*1000), title))
        elapsed += duration
    chapter_file(out/"chapters.txt", "Walk Inside", labels, elapsed)
    (out/"walks.ffconcat").write_text("\n".join(clips)+"\n", encoding="utf-8")
    audio = out / "Shiomi-Gameplay.wav"
    with wave.open(str(audio),"wb") as target:
        target.setparams((2,2,RATE,0,"NONE","PCM"))
        for slug, _, _ in ROUTES.values():
            with wave.open(str(out/f"Shiomi-{slug}.wav"),"rb") as src:
                if not 16*RATE<=src.getnframes()<=36*RATE:
                    raise ValueError(f"{slug} has the wrong duration")
                target.writeframes(src.readframes(src.getnframes()))
    movie = out / "Shiomi-Gameplay.mp4"
    mix_gameplay(movie, "walks.ffconcat", audio, "chapters.txt")
    print(f"{movie} ({movie.stat().st_size/2**20:.1f} MiB)")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--interiors", dest="chapter", action="store_const", const="interiors",
                       help="Record the eight interior shots")
    for option, (_, _, action) in ROUTES.items():
        group.add_argument("--"+option, dest="chapter", action="store_const", const=option, help=action)
    group.add_argument("--bridge", dest="chapter", action="store_const", const="bridge",
                       help="Record a continuous walk across Shiomi")
    group.add_argument("--gameplay", action="store_true", help="Record and join all gameplay chapters")
    args = parser.parse_args()
    if args.gameplay:
        for option in ROUTES:
            record(option)
        gameplay()
    else:
        record(args.chapter)
