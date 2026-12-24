# ZeroAnimeEngine Live Playtest & MCP Bridge

The playtest bridge is strictly opt-in and binds a non-blocking TCP socket to `127.0.0.1` only when `--mcp-port <port>` is supplied. Normal launches open zero sockets.

## Launching with Bridge

```bat
ZeroAnimeEngine.exe --mcp-port 17799
ZeroAnimeEngine.exe --headless --width 1280 --height 720 --mcp-port 17799
```

## HTTP Endpoints (`http://127.0.0.1:<port>`)

| Method | Path | Body | Response |
| --- | --- | --- | --- |
| `GET` | `/state` | - | `{ok, fps, frame_ms, draw_calls, tris, arena_kb, working_set_kb, rt_enabled, rt_active, rt_backend, bvh_nodes, bvh_tris, mood, mode, player, camera, dialogue, npcs}` |
| `POST` | `/mood` | `{"mood":"day"\|"golden"\|"dusk"\|"menu"\|"play"}` | `{ok, mood, mode}` |
| `POST` | `/teleport` | `{"x":0,"y":0,"z":0,"yaw":0}` | `{ok, pos, yaw}` |
| `POST` | `/camera` | `{"eye":[x,y,z],"aim":[x,y,z],"fov":50}` or `{"clear":true}` | `{ok, override, eye, aim, fov}` |
| `POST` | `/input` | `{"forward":1,"right":0,"run":false,"interact":false,"yaw_delta":0,"duration":0.5}` | `{ok, duration}` |
| `POST` | `/reload` | `{}` | `{ok, reloaded}` |
| `POST` | `/rt` | `{"enabled":true}` or `{"toggle":true}` | `{ok, rt_enabled}` |
| `POST` | `/pose` | `{"char":"Renji","clip":"walk","time":0.4}` or `{"clear":true}` | `{ok, char_idx, name, anim_idx, time, locked}` |
| `POST` | `/shot` | `{"path":"C:/.../shot.png"}` | `{ok, path, width, height, bytes}` |

`arena_kb` measures live allocations in the main arena. `working_set_kb` samples the process working set about once per second. Both use KiB. `rt_enabled` reflects the requested setting. `rt_backend` reports `dxr`, `compute` or `off`. `rt_active` reflects the last rendered frame, so check it after the next frame when toggling RT.

Run `build.cmd shaders` to rebuild the DXR bytecode before requesting a native shader reload. `POST /reload` returns `ok=false` and `reloaded=0` if a shader edit breaks the working set of stages. The renderer keeps the previous shaders and input layouts.

`POST /shot` uses `za_renderer_save_png` to read the current D3D12 backbuffer and encode the mapped RGBA8 rows directly. The renderer allocates a readback buffer only for the capture.

## CLI Usage

```bat
node tools/zero_anime_mcp.mjs state
node tools/zero_anime_mcp.mjs mood golden
node tools/zero_anime_mcp.mjs rt on
node tools/zero_anime_mcp.mjs rt off
node tools/zero_anime_mcp.mjs pose Renji walk 0.35
node tools/zero_anime_mcp.mjs pose clear
node tools/zero_anime_mcp.mjs teleport 2 0 -4 1.57
node tools/zero_anime_mcp.mjs camera 0 2.2 -8 0 1.3 0 42
node tools/zero_anime_mcp.mjs camera clear
node tools/zero_anime_mcp.mjs input --forward 1 --run --duration 0.6
node tools/zero_anime_mcp.mjs reload
node tools/zero_anime_mcp.mjs shot capture.png
```

Pass `--port <port>` (or set `ZERO_ANIME_MCP_PORT`) when using a non-default port.

## MCP Server (JSON-RPC 2.0 over stdio)

```json
{
  "mcpServers": {
    "zero-anime": {
      "command": "node",
      "args": ["C:/path/to/ZeroAnimeEngine/tools/zero_anime_mcp.mjs", "--mcp", "--port", "17799"]
    }
  }
}
```

Tools exposed: `game_state`, `game_mood`, `game_teleport`, `game_camera`, `game_input`, `game_reload`, `game_rt`, `game_pose`, `game_shot`.
