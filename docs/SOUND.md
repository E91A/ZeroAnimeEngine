# Shiomi sound guide

The Windows game includes the full mix. Open [Play Shiomi.cmd](../Play%20Shiomi.cmd) and choose **Explore Shiomi**. For a quick listen, start at Dawn Bakery, walk to Marin and press **E**. Walk back outside to hear the door close and the street return.

```powershell
& '.\Play Shiomi.cmd' --arrival bakery
& '.\Play Shiomi.cmd' --arrival quay --mood dusk
& '.\Play Shiomi.cmd' --arrival palace --music 60 --voices 100 --effects 80 --ambience 75
```

All four volume settings accept 0 through 100 and default to 100. Use `--no-sound` to skip audio setup entirely. Headless rendering and timed GPU benchmarks also skip the output device.

## What changes during play

- **Conversations** cover all 64 speaking characters in Shiomi. Each of the 86 English subtitle pages has a recording. Press **E**, **Enter** or **Space** to advance, or **Esc** to leave. Music and ambient sounds drop under speech and return after it ends. The mouth follows the recording's loudness.
- **Movement** triggers a footfall at each completed stride. Four variants per surface cover stone, wood, tile, marble, the West Meadow area and the metal lift cabin. Walking residents and the passing express move in stereo relative to the camera. Jumping, landing, moving doors, shop bells, the camera shutter and menu actions have their own cues.
- **Streets and rooms** change with the listener. Water gets louder near the canal, the crowd gathers around the market and quay, and crickets emerge at dusk. Open doors admit the street. Cafés, homes, reading rooms, public halls and moving lifts blend different sounds. Upper floors use the destination label. Halls have stronger reflections than small rooms.

## Music

Sound generated the instrumental score, English performances, ambience and effects. The in-game cues use trimmed, overlapping loops. The separate album keeps the full 10 minutes and 12 seconds, with playback levels matched and short fades at track boundaries.

| Album start | Track | Where to listen |
| --- | --- | --- |
| 0:00 | Starwater Bridge | Canal crossing and daytime walks |
| 1:20 | The Morning Stalls | Aster Market |
| 2:32 | Apple Butter | Bakery, cafés and stores |
| 3:36 | Room Above the Roofs | Homes and quiet rooms |
| 4:44 | The First Airship | Palace, observatory and large halls |
| 6:08 | A Long Way Home | Sunset outdoors |
| 7:28 | Meridian Express | Glass Quay by day, clubs and studios |
| 8:48 | Last Light on the Canal | Dusk outdoors |

## Development

The [mixer](../src/za_audio_wasapi.c) sends 48 kHz stereo samples to the Windows waveOut device. The device thread owns the playing voices. The game publishes continuous controls, a dialogue request and a bounded queue of single events. Inactive themes retain their position. Entering a room never reloads a file.

The [bank reader](../src/za_soundbank.c) maps two files under `assets/audio`. The music and ambience bank uses independently decodable 1,024-byte stereo IMA blocks. Each stream has a 1,017-frame decode buffer. The event bank stores mono PCM16 for instant access. The file sizes describe storage, not a fixed RAM allocation. A missing or malformed bank disables audio and logs the error.

The shipped banks are sufficient to build and play. To repack edited recordings, keep one 48 kHz stereo PCM16 WAV in each local `build/sound/source/<take>` directory and run `python -B builder/pack_sound.py` with NumPy, SciPy and FFmpeg. The [packer](../builder/pack_sound.py) and [edit list](../builder/sound_cuts.json) define the take names, timing and dialogue. Original WAVs and private Sound continuation files stay outside the repository and game export. Edited text or a new actor slot requires a matching recording. Until then, the player sees subtitles without a mismatched voice.

### Checks and capture

```powershell
.\build.cmd test
.\build\ZeroAnimeTests.exe --scene assets/scenes/asterfall.zascene --rt-backend compute
.\build\ZeroAnimeTests.exe --scene assets/scenes/asterfall.zascene --rt-backend dxr
.\build.cmd tour
.\build\ShiomiTour.exe --audio --visit
python -B tools/asterfall_tour.py --visit
```

The audio-only route writes `build/Shiomi-bakery.pcm` as stereo signed 16-bit little-endian at 48 kHz. The video command records `build/doors/Shiomi-Bakery.mp4` and its WAV. Captures wait for each line to finish, while the timed benchmark keeps its original input schedule. Other capture options include `--bridge`, `--loft`, `--court`, `--ride` and `--interiors`.

The earlier launcher names, scene filename and scene flag remain compatible with existing scripts.
