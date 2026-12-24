#!/usr/bin/env node
import http from 'node:http';
import path from 'node:path';
import readline from 'node:readline';

const DEFAULT_PORT = 17799;
const DEFAULT_HOST = '127.0.0.1';

const TOOLS = [
  {
    name: 'game_state',
    description: 'Read live engine telemetry, mode, mood, player, camera, dialogue, and NPC roster.',
    inputSchema: { type: 'object', properties: {}, additionalProperties: false },
  },
  {
    name: 'game_mood',
    description: 'Switch lighting mood or screen mode.',
    inputSchema: {
      type: 'object',
      properties: {
        mood: { type: 'string', enum: ['day', 'golden', 'dusk', 'menu', 'play'] },
      },
      required: ['mood'],
      additionalProperties: false,
    },
  },
  {
    name: 'game_teleport',
    description: 'Move the player to world coordinates (meters, optional yaw in radians).',
    inputSchema: {
      type: 'object',
      properties: {
        x: { type: 'number' },
        y: { type: 'number' },
        z: { type: 'number' },
        yaw: { type: 'number' },
      },
      required: ['x', 'y', 'z'],
      additionalProperties: false,
    },
  },
  {
    name: 'game_camera',
    description: 'Override the inspect camera with eye, aim, and optional fov, or clear override.',
    inputSchema: {
      type: 'object',
      properties: {
        eye: { type: 'array', items: { type: 'number' }, minItems: 3, maxItems: 3 },
        aim: { type: 'array', items: { type: 'number' }, minItems: 3, maxItems: 3 },
        fov: { type: 'number' },
        clear: { type: 'boolean' },
      },
      additionalProperties: false,
    },
  },
  {
    name: 'game_input',
    description: 'Inject temporary gameplay input axes and button pulses.',
    inputSchema: {
      type: 'object',
      properties: {
        forward: { type: 'number' },
        right: { type: 'number' },
        run: { type: 'boolean' },
        interact: { type: 'boolean' },
        yaw_delta: { type: 'number' },
        duration: { type: 'number' },
      },
      additionalProperties: false,
    },
  },
  {
    name: 'game_reload',
    description: 'Hot-reload all HLSL shaders on the running engine.',
    inputSchema: { type: 'object', properties: {}, additionalProperties: false },
  },
  {
    name: 'game_rt',
    description: 'Enable, disable, or toggle GPU BVH ray tracing.',
    inputSchema: {
      type: 'object',
      properties: {
        enabled: { type: 'boolean' },
        toggle: { type: 'boolean' },
      },
      additionalProperties: false,
    },
  },
  {
    name: 'game_pose',
    description: 'Inspect or hold a character animation clip and frame, or clear pose lock.',
    inputSchema: {
      type: 'object',
      properties: {
        char: { type: 'string' },
        char_idx: { type: 'number' },
        clip: { type: 'string', enum: ['idle', 'walk', 'run', 'wave', 'talk'] },
        anim_idx: { type: 'number' },
        time: { type: 'number' },
        yaw: { type: 'number' },
        clear: { type: 'boolean' },
      },
      additionalProperties: false,
    },
  },
  {
    name: 'game_shot',
    description: 'Capture the live D3D12 backbuffer to a PNG file.',
    inputSchema: {
      type: 'object',
      properties: {
        path: { type: 'string' },
      },
      required: ['path'],
      additionalProperties: false,
    },
  },
];

function parseGlobalArgs(argv) {
  let port = Number(process.env.ZERO_ANIME_MCP_PORT || DEFAULT_PORT);
  let mcp = false;
  const rest = [];
  for (let i = 0; i < argv.length; i += 1) {
    const a = argv[i];
    if (a === '--mcp') {
      mcp = true;
    } else if (a === '--port' && i + 1 < argv.length) {
      port = Number(argv[++i]);
    } else if (a.startsWith('--port=')) {
      port = Number(a.slice(7));
    } else {
      rest.push(a);
    }
  }
  if (!Number.isInteger(port) || port < 1 || port > 65535) {
    throw new Error(`Invalid port: ${port}`);
  }
  return { host: DEFAULT_HOST, port, mcp, rest };
}

function requestJson(host, port, method, route, body) {
  return new Promise((resolve, reject) => {
    const payload = body === undefined ? null : Buffer.from(JSON.stringify(body), 'utf8');
    const req = http.request(
      {
        host,
        port,
        method,
        path: route,
        timeout: 15000,
        headers: payload
          ? { 'Content-Type': 'application/json', 'Content-Length': payload.length }
          : undefined,
      },
      (res) => {
        const chunks = [];
        res.on('data', (chunk) => chunks.push(chunk));
        res.on('end', () => {
          const text = Buffer.concat(chunks).toString('utf8');
          let json = null;
          try {
            json = text ? JSON.parse(text) : {};
          } catch {
            reject(new Error(`HTTP ${res.statusCode} non-JSON response: ${text.slice(0, 200)}`));
            return;
          }
          if ((res.statusCode || 0) >= 400) {
            reject(new Error(`HTTP ${res.statusCode}: ${JSON.stringify(json)}`));
            return;
          }
          resolve(json);
        });
      },
    );
    req.on('timeout', () => req.destroy(new Error(`Request timed out: ${method} ${route}`)));
    req.on('error', reject);
    if (payload) req.write(payload);
    req.end();
  });
}

async function callTool(host, port, name, args = {}) {
  switch (name) {
    case 'game_state':
      return requestJson(host, port, 'GET', '/state');
    case 'game_mood':
      return requestJson(host, port, 'POST', '/mood', { mood: String(args.mood || '') });
    case 'game_teleport': {
      const payload = { x: Number(args.x), y: Number(args.y), z: Number(args.z) };
      if (args.yaw !== undefined) payload.yaw = Number(args.yaw);
      return requestJson(host, port, 'POST', '/teleport', payload);
    }
    case 'game_camera': {
      if (args.clear) return requestJson(host, port, 'POST', '/camera', { clear: true });
      const payload = {};
      if (Array.isArray(args.eye)) payload.eye = args.eye.map(Number);
      if (Array.isArray(args.aim)) payload.aim = args.aim.map(Number);
      if (args.fov !== undefined) payload.fov = Number(args.fov);
      return requestJson(host, port, 'POST', '/camera', payload);
    }
    case 'game_input': {
      const payload = {};
      if (args.forward !== undefined) payload.forward = Number(args.forward);
      if (args.right !== undefined) payload.right = Number(args.right);
      if (args.run !== undefined) payload.run = Boolean(args.run);
      if (args.interact !== undefined) payload.interact = Boolean(args.interact);
      if (args.yaw_delta !== undefined) payload.yaw_delta = Number(args.yaw_delta);
      if (args.duration !== undefined) payload.duration = Number(args.duration);
      return requestJson(host, port, 'POST', '/input', payload);
    }
    case 'game_reload':
      return requestJson(host, port, 'POST', '/reload', {});
    case 'game_rt': {
      const payload = {};
      if (args.enabled !== undefined) payload.enabled = Boolean(args.enabled);
      if (args.toggle !== undefined) payload.toggle = Boolean(args.toggle);
      return requestJson(host, port, 'POST', '/rt', payload);
    }
    case 'game_pose': {
      const payload = {};
      if (args.clear) payload.clear = true;
      if (args.char !== undefined) payload.char = String(args.char);
      if (args.char_idx !== undefined) payload.char_idx = Number(args.char_idx);
      if (args.clip !== undefined) payload.clip = String(args.clip);
      if (args.anim_idx !== undefined) payload.anim_idx = Number(args.anim_idx);
      if (args.time !== undefined) payload.time = Number(args.time);
      if (args.yaw !== undefined) payload.yaw = Number(args.yaw);
      return requestJson(host, port, 'POST', '/pose', payload);
    }
    case 'game_shot':
      return requestJson(host, port, 'POST', '/shot', { path: path.resolve(String(args.path || '')) });
    default:
      throw new Error(`Unknown tool: ${name}`);
  }
}

function sendRpc(msg) {
  process.stdout.write(`${JSON.stringify(msg)}\n`);
}

function runMcp(host, port) {
  const rl = readline.createInterface({ input: process.stdin, crlfDelay: Infinity });
  rl.on('line', async (line) => {
    const trimmed = line.trim();
    if (!trimmed) return;
    let msg;
    try {
      msg = JSON.parse(trimmed);
    } catch {
      sendRpc({ jsonrpc: '2.0', id: null, error: { code: -32700, message: 'Parse error' } });
      return;
    }
    if (!msg || msg.jsonrpc !== '2.0' || typeof msg.method !== 'string') {
      sendRpc({ jsonrpc: '2.0', id: msg?.id ?? null, error: { code: -32600, message: 'Invalid request' } });
      return;
    }
    if (msg.id === undefined) return;
    try {
      if (msg.method === 'initialize') {
        sendRpc({
          jsonrpc: '2.0',
          id: msg.id,
          result: {
            protocolVersion: msg.params?.protocolVersion || '2024-11-05',
            capabilities: { tools: {} },
            serverInfo: { name: 'zero-anime-mcp', version: '1.0.0' },
          },
        });
      } else if (msg.method === 'ping') {
        sendRpc({ jsonrpc: '2.0', id: msg.id, result: {} });
      } else if (msg.method === 'tools/list') {
        sendRpc({ jsonrpc: '2.0', id: msg.id, result: { tools: TOOLS } });
      } else if (msg.method === 'tools/call') {
        const { name, arguments: args } = msg.params || {};
        try {
          const data = await callTool(host, port, name, args || {});
          sendRpc({
            jsonrpc: '2.0',
            id: msg.id,
            result: {
              content: [{ type: 'text', text: JSON.stringify(data) }],
              structuredContent: data,
            },
          });
        } catch (err) {
          sendRpc({
            jsonrpc: '2.0',
            id: msg.id,
            result: {
              isError: true,
              content: [{ type: 'text', text: String(err?.message || err) }],
            },
          });
        }
      } else {
        sendRpc({
          jsonrpc: '2.0',
          id: msg.id,
          error: { code: -32601, message: `Method not found: ${msg.method}` },
        });
      }
    } catch (err) {
      sendRpc({
        jsonrpc: '2.0',
        id: msg.id,
        error: { code: -32603, message: String(err?.message || err) },
      });
    }
  });
}

function parseInputFlags(args) {
  if (args.length === 1 && args[0].startsWith('{')) return JSON.parse(args[0]);
  const out = {};
  for (let i = 0; i < args.length; i += 1) {
    const a = args[i];
    if (a === '--forward') out.forward = Number(args[++i]);
    else if (a === '--right') out.right = Number(args[++i]);
    else if (a === '--run') out.run = true;
    else if (a === '--interact') out.interact = true;
    else if (a === '--yaw-delta') out.yaw_delta = Number(args[++i]);
    else if (a === '--duration') out.duration = Number(args[++i]);
    else if (a.includes('=')) {
      const [k, v] = a.split('=');
      if (k === 'run' || k === 'interact') out[k] = v === 'true' || v === '1';
      else out[k] = Number(v);
    } else {
      throw new Error(`Unknown input arg: ${a}`);
    }
  }
  return out;
}

function usage() {
  return [
    'Usage:',
    '  node tools/zero_anime_mcp.mjs [--port 17799] --mcp',
    '  node tools/zero_anime_mcp.mjs [--port 17799] state',
    '  node tools/zero_anime_mcp.mjs [--port 17799] mood <day|golden|dusk|menu|play>',
    '  node tools/zero_anime_mcp.mjs [--port 17799] teleport <x> <y> <z> [yaw]',
    '  node tools/zero_anime_mcp.mjs [--port 17799] camera <ex> <ey> <ez> <ax> <ay> <az> [fov]',
    '  node tools/zero_anime_mcp.mjs [--port 17799] camera clear',
    '  node tools/zero_anime_mcp.mjs [--port 17799] input [--forward n] [--right n] [--run] [--interact] [--yaw-delta n] [--duration s]',
    '  node tools/zero_anime_mcp.mjs [--port 17799] reload',
    '  node tools/zero_anime_mcp.mjs [--port 17799] rt <on|off|toggle>',
    '  node tools/zero_anime_mcp.mjs [--port 17799] pose <name|idx> <idle|walk|run|wave|talk|anim_idx> [time] [yaw]',
    '  node tools/zero_anime_mcp.mjs [--port 17799] pose clear [name|idx]',
    '  node tools/zero_anime_mcp.mjs [--port 17799] shot <path.png>',
  ].join('\n');
}

async function runCli(host, port, rest) {
  const [cmd, ...args] = rest;
  if (!cmd || cmd === '-h' || cmd === '--help') {
    process.stdout.write(`${usage()}\n`);
    return;
  }
  let data;
  switch (cmd) {
    case 'state':
      data = await callTool(host, port, 'game_state');
      break;
    case 'mood':
      if (!args[0]) throw new Error('mood requires day|golden|dusk|menu|play');
      data = await callTool(host, port, 'game_mood', { mood: args[0] });
      break;
    case 'teleport':
      if (args.length < 3) throw new Error('teleport requires <x> <y> <z> [yaw]');
      data = await callTool(host, port, 'game_teleport', {
        x: Number(args[0]),
        y: Number(args[1]),
        z: Number(args[2]),
        yaw: args[3] !== undefined ? Number(args[3]) : undefined,
      });
      break;
    case 'camera':
      if (args[0] === 'clear') {
        data = await callTool(host, port, 'game_camera', { clear: true });
      } else if (args.length >= 6) {
        data = await callTool(host, port, 'game_camera', {
          eye: [Number(args[0]), Number(args[1]), Number(args[2])],
          aim: [Number(args[3]), Number(args[4]), Number(args[5])],
          fov: args[6] !== undefined ? Number(args[6]) : undefined,
        });
      } else {
        throw new Error('camera requires clear or <ex> <ey> <ez> <ax> <ay> <az> [fov]');
      }
      break;
    case 'input':
      data = await callTool(host, port, 'game_input', parseInputFlags(args));
      break;
    case 'reload':
      data = await callTool(host, port, 'game_reload');
      break;
    case 'rt':
      if (!args[0]) throw new Error('rt requires on|off|toggle');
      if (args[0] === 'on' || args[0] === 'true' || args[0] === '1') {
        data = await callTool(host, port, 'game_rt', { enabled: true });
      } else if (args[0] === 'off' || args[0] === 'false' || args[0] === '0') {
        data = await callTool(host, port, 'game_rt', { enabled: false });
      } else if (args[0] === 'toggle') {
        data = await callTool(host, port, 'game_rt', { toggle: true });
      } else {
        throw new Error('rt requires on|off|toggle');
      }
      break;
    case 'pose':
      if (args[0] === 'clear') {
        const p = { clear: true };
        if (args[1] !== undefined) {
          const n = Number(args[1]);
          if (Number.isInteger(n) && String(n) === args[1]) p.char_idx = n;
          else p.char = args[1];
        }
        data = await callTool(host, port, 'game_pose', p);
      } else if (args.length >= 2) {
        const p = {};
        const ci = Number(args[0]);
        if (Number.isInteger(ci) && String(ci) === args[0]) p.char_idx = ci;
        else p.char = args[0];
        const ai = Number(args[1]);
        if (Number.isInteger(ai) && String(ai) === args[1]) p.anim_idx = ai;
        else p.clip = args[1];
        if (args[2] !== undefined) p.time = Number(args[2]);
        if (args[3] !== undefined) p.yaw = Number(args[3]);
        data = await callTool(host, port, 'game_pose', p);
      } else {
        throw new Error('pose requires clear [char] or <name|idx> <clip|anim_idx> [time] [yaw]');
      }
      break;
    case 'shot':
      if (!args[0]) throw new Error('shot requires <path.png>');
      data = await callTool(host, port, 'game_shot', { path: args[0] });
      break;
    default:
      throw new Error(`Unknown command: ${cmd}\n${usage()}`);
  }
  process.stdout.write(`${JSON.stringify(data, null, 2)}\n`);
}

try {
  const opts = parseGlobalArgs(process.argv.slice(2));
  if (opts.mcp) {
    runMcp(opts.host, opts.port);
  } else {
    await runCli(opts.host, opts.port, opts.rest);
  }
} catch (err) {
  process.stderr.write(`${String(err?.message || err)}\n`);
  process.exit(1);
}
