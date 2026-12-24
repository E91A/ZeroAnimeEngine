# Inside Asterfall

[Play Interiors](../Play%20Interiors.cmd) · [Building directory](Building-directory.csv) · [Continuous walk](#from-bridge-to-throne) · [Editing and recording](#editing-and-recording)

![In-engine views of shops, homes and royal interiors](media/interiors.png)

## First visit

Open **Play Interiors.cmd** from the project or the extracted Windows package. Type **001**, press **Enter**, then walk forward. The doors at Dawn Bakery slide apart. Walk up to the pastry counter and press **E** to talk to Marin. Turn around and step back out into Aster Market.

The game loads Asterfall once at startup. Entering a building keeps your position, camera, time of day and surroundings in the same scene. Street doors open automatically and there are no loading screens between floors. The street sounds fade behind you. Listen for the bell at the bakery and the change from wooden footsteps in the houses to the longer echo in the royal halls.

| Address | Destination | What to try |
| --- | --- | --- |
| 001 | Dawn Bakery | Walk past the display and look into the oven. |
| 006 | The Lark Inn | Follow the staircase to the guest suite. |
| 008 | Hearth House | Climb beside the fireplace and look down from the sleeping loft. |
| 019 | Hearth House | Leave the bakery and climb Astral Steps. This larger home faces the clock gate. |
| 020 | Painter's House | Find the easel and the artist's work table. |
| 035 | Hall of the Morning Star | Follow the carpet under the chandeliers, meet Regent Lio and climb the dais. |
| 039, 040, 044 | Royal Library, Sun Chapel, Royal Banquet Hall | Find the armillary motifs, stained glass and dinner settings on Crown Terrace. |
| 049 | Nova Records | Find the mixing desk in an upstairs studio. |
| 070 | Meridian Station | Explore the departure hall, vending machines, ticket desks and passenger lounges. |
| 077 | Meridian Observatory | Take the lift to the glass deck and look out across both banks. |
| 223 | Skyline Apartment | Cycle through twelve stops, including the arcade and conservatory. |

![Asterfall building map and address selector](media/directory.png)

### Controls

- **M** at the title selects a starting door. While walking, **M** opens the same map to pin a destination. Select the same address to clear it. The game tracks visits during the session.
- Select a roof or list row, or enter a number from **001** to **519**. Backspace corrects a digit. Use the left and right arrows to switch districts. Up, down or the mouse wheel selects the next building. Hold Shift to step by ten. Confirm with **Enter**.
- Move with **WASD**, **ZQSD** or the arrow keys. Hold **Shift** to run. **Space** jumps. Drag the mouse to look around. Scroll to zoom, press **C** to recenter or **V** for first person. First person is useful for stairs, counters and narrow aisles.
- Walk through an entrance or up a staircase normally. In a lift cabin use **R** or **F** to select a stop and **E** to ride. The preset destination is the highest floor from the street and street level from upstairs. Look around during the ride. Walk out once the doors open.
- **E** talks to a nearby attendant and advances dialogue. **1**, **2** and **3** change between day, golden hour and dusk. **F2** opens Photo Mode. Use the left and right arrows for 89 scenic views and **Enter** to save a PNG. **F3** displays performance counters.

The [CSV](Building-directory.csv) lists every address with district, host, entrance position and facing, floor names and launch option. Examples from the repository root in PowerShell follow.

```powershell
& '.\Play Interiors.cmd'
& '.\Play Asterfall.cmd' --arrival 035
& '.\Play Asterfall.cmd' --arrival bakery --mood golden
& '.\Play Asterfall.cmd' --arrival apartment --rt-backend compute
& '.\Play Asterfall.cmd' --view lookout
```

## From bridge to throne

The 68-second continuous walk starts on Starwater Bridge. Follow the market road and turn left into **001**. Leave the bakery, climb the main ramp and turn left at the top. Enter **019** across from the west guard post. Climb the stairs to the loft and walk back down. Leave by the front door and head right to the gate. Pass the fountain on its left, enter **035** and follow the carpet to the regent.

The player covers about 192 metres without a cut, teleport or change of scene. The simulation runs at 60 Hz. The four shorter chapters show the address selector, counter conversation, a smaller house, the palace and an observatory lift ride.

## What you can explore

The 519 numbered buildings have 2,709 accessible levels across nine districts. The directory uses one row per building. Multiple houses, stores and floors can share a plan. The city uses 53 ground layouts and 17 upper layouts, plus a shared lift cabin. Many smaller props, such as the pastries, string instruments, stacks of books, lamps, place settings and plants, have modeled depth. Textiles, signs, paintings, window designs and book bindings use painted surfaces.

| Buildings | Access | Details |
| ---: | --- | --- |
| 294 | Stairs | Six house layouts for a hearth, herbalist, weaver, painter, scholar and musician. Each has a sleeping loft. |
| 2 | Stairs | The Lark Inns have guest suites above their common rooms. |
| 187 | Lift | 160 residential and office towers, 26 commercial buildings and the observatory. A total of 2,081 stops, including the street levels. |
| 36 | Street | 14 market shops, 17 royal buildings and posts, four kiosks and Meridian Station. The royal dais has its own stairs. |

Every building has an entrance. The high roofs, ornamental spires and painted upper windows on some street-level venues are architectural details. There is no separate room behind each one. You can talk to the regent, vendors and other staff. Merchandise and furnishings are scenery. The railway and airships follow their existing routes.

## Full-size views

To visit a camera, put its name after `--view` with spaces replaced by underscores. For example, use `--view royal_library`.

- **Market and homes** · bakery · flowershop · alchemy · guest · house · bedroom · studio
- **Royal district** · palace · royal library · chapel · banquet
- **Quay and towers** · records · recording · concourse · arcade room · skylounge · observatory · lookout

## Building the interiors

Run these commands from the repository root. The city generator uses the included character rigs and animations.

Use Python, NumPy and Pillow to generate Asterfall. The geometry checker also uses SciPy. The tested versions were Python 3.13, NumPy 2.4.4, Pillow 12.1.1 and SciPy 1.17.1. The native build uses MSVC and the Windows SDK with DXC. Adjust `VCVARS` in `build.cmd` if your Visual Studio installation path differs.

```powershell
& '.\Rebuild Asterfall.cmd'
.\build.cmd
python -B tools/check_buildings.py --step .08 --catalog build/doors/Building-directory.csv
.\build.cmd test
.\build\ZeroAnimeTests.exe --scene assets/scenes/asterfall.zascene --rt-backend dxr
.\build\ZeroAnimeTests.exe --scene assets/scenes/asterfall.zascene --rt-backend compute
python -B builder/package_asterfall.py --verify
```

- [Room assembly](../builder/asterfall_rooms.py) places each doorway, fits the shell, adds collision volumes and registers floor heights, views and approaches. [The catalog](../builder/asterfall_catalog.py) reads the deployed scene and regenerates the directory.
- [Interior construction](../builder/asterfall_furnish.py) and [shared furniture](../builder/asterfall_props.py) support the [shops](../builder/asterfall_shops.py), [homes](../builder/asterfall_homes.py), [royal buildings](../builder/asterfall_halls.py), [modern venues](../builder/asterfall_modern.py), [commercial floors](../builder/asterfall_above.py) and [tower floors](../builder/asterfall_heights.py). [Decoration](../builder/asterfall_decor.py) and [floor lighting](../builder/asterfall_room_light.py) generate the artwork, projected light and contact shadows.
- [Staff](../builder/asterfall_staff.py) and [wardrobe](../builder/asterfall_uniforms.py) assign names, dialogue, palettes and optional skinned costume pieces. The original game retains its own rigs.
- The [scene code](../src/za_scene.c) indexes colliders and selects visible floors. The [game](../src/za_game.c) handles stairs, lifts, camera movement and conversations. The [directory](../src/za_directory.c) handles starting positions, navigation and visited addresses. The [format notes](FORMATS.md#building-data) describe the binary records.
- To add a building, use the same local door frame for the wall opening, leaf travel, ground, props and room transform. Keep the entrance, stair landings and cabin clear. Rebuild and run both the geometry checks and native tests after moving any wall, sign, tree or counter.

## Verification

The [geometry checker](../tools/check_buildings.py) flood-filled the street network from Starwater Bridge on an 8 cm grid with a 31 cm player radius. It found a continuous route to every entrance and staff member. It checked the stair and lift landings and tested exterior triangles against the occupied interior volumes.

The native tests drove the gameplay controls separately. They selected all 519 addresses on the map at 720p and 1080p and verified numeric entry and walk-in starts. Each door was crossed in both directions and tested with a jump. The tests climbed and descended 297 staircases, rode the 187 lifts and walked on and off at 2,081 stops. The tests also checked the camera during each lift ride, including the help screen, Photo Mode and a detached camera at a landing. Every host was approached and spoken to. Both renderers passed the scenery checks.

A second movement test (`build/doors/check_cadence.py`) repeated the door, stair and lift checks at 20, 30, 60, 144 and 240 updates per second and with uneven frame intervals. All six simulations passed.

See [frame pacing and startup](FRAME_PACING.md) for visible VSync and uncapped measurements, GPU memory, launch times and image checks. The [original interiors comparison](INTERIOR_PERFORMANCE.md) covers the earlier city release.

## Editing and recording

Run [Export Asterfall.cmd](../Export%20Asterfall.cmd) and open the generated Blender project or GLB in `build/city`. In Blender, open **Interiors**, then the district. Search the Outliner for an address such as **035** or **049**. Each lift stop has a numbered object. Duplicates share mesh data, so make a mesh single-user before changing just one address. The game regenerates its assets from the Python sources. Save manual edits under a different filename before running the exporter.

The exchange models include the buildings, room furnishings, doors in their rest position, cameras and moving transit. Runtime interactions, characters, collision and real-time shading stay in the Windows build. The Blender project includes a packed sky and lights. The export check reopens the saved project to validate the geometry, addresses, stops, cameras, packed images and train movement.

```powershell
& '.\Export Asterfall.cmd'
.\build.cmd tour
python -B tools/asterfall_tour.py --bridge
python -B tools/asterfall_tour.py --interiors
python -B tools/asterfall_tour.py --gameplay
```

The eight-shot film downsamples 4K engine frames to 1080p at 30 fps. The four gameplay chapters run at a fixed 60 Hz with the game HUD. Each is a continuous take using scripted controls, with a cut between destinations. The gameplay recordings default to **Game audio**. In a player with audio track selection choose **Original score** to hear the music. The eight-shot film uses the score. Recording requires FFmpeg with libx264.
