#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <windowsx.h>
#include <psapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>

#include "za_platform.h"

struct za_platform {
    HWND hwnd;
    HINSTANCE hinst;
    HANDLE thread, stop;
    SRWLOCK lock;
    CONDITION_VARIABLE changed;
    bool headless;
    bool pause_minimized;
    bool quit;
    bool minimized, sizing;
    bool has_mouse_pos;
    i32 last_mouse_x;
    i32 last_mouse_y;
    za_input pending;
};

static u64 g_qpc_freq = 0;

static void init_qpc(void) {
    if (g_qpc_freq == 0) {
        LARGE_INTEGER li;
        QueryPerformanceFrequency(&li);
        g_qpc_freq = (u64)(li.QuadPart > 0 ? li.QuadPart : 1);
    }
}

static bool map_vk(WPARAM vk, za_key *out) {
    switch (vk) {
    case 'W': *out = ZA_KEY_W; return true;
    case 'A': *out = ZA_KEY_A; return true;
    case 'S': *out = ZA_KEY_S; return true;
    case 'D': *out = ZA_KEY_D; return true;
    case 'Z': *out = ZA_KEY_Z; return true;
    case 'Q': *out = ZA_KEY_Q; return true;
    case VK_UP: *out = ZA_KEY_UP; return true;
    case VK_DOWN: *out = ZA_KEY_DOWN; return true;
    case VK_LEFT: *out = ZA_KEY_LEFT; return true;
    case VK_RIGHT: *out = ZA_KEY_RIGHT; return true;
    case VK_SHIFT: *out = ZA_KEY_SHIFT; return true;
    case VK_SPACE: *out = ZA_KEY_SPACE; return true;
    case 'E': *out = ZA_KEY_E; return true;
    case 'C': *out = ZA_KEY_C; return true;
    case 'V': *out = ZA_KEY_V; return true;
    case 'R': *out = ZA_KEY_R; return true;
    case 'F': *out = ZA_KEY_F; return true;
    case 'M': *out = ZA_KEY_M; return true;
    case VK_TAB: *out = ZA_KEY_TAB; return true;
    case VK_ESCAPE: *out = ZA_KEY_ESC; return true;
    case VK_RETURN: *out = ZA_KEY_ENTER; return true;
    case '1': *out = ZA_KEY_1; return true;
    case '2': *out = ZA_KEY_2; return true;
    case '3': *out = ZA_KEY_3; return true;
    case VK_F1: *out = ZA_KEY_F1; return true;
    case VK_F2: *out = ZA_KEY_F2; return true;
    case VK_F3: *out = ZA_KEY_F3; return true;
    case VK_F4: *out = ZA_KEY_F4; return true;
    case VK_F5: *out = ZA_KEY_F5; return true;
    default: return false;
    }
}

/* Only touch the input snapshot under the lock. Calling a window API such
   as SetCapture here could synchronously send another window message. */
static bool handle_input(za_platform *p, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CLOSE:
    case WM_DESTROY:
        p->quit = true;
        return true;
    case WM_ENTERSIZEMOVE:
        p->sizing = true;
        return true;
    case WM_EXITSIZEMOVE:
        p->sizing = false;
        return true;
    case WM_SIZE: {
        p->minimized = wp == SIZE_MINIMIZED;
        i32 nw = (i32)LOWORD(lp);
        i32 nh = (i32)HIWORD(lp);
        if (nw > 0 && nh > 0 && (nw != p->pending.viewport_w || nh != p->pending.viewport_h)) {
            p->pending.viewport_w = nw;
            p->pending.viewport_h = nh;
            p->pending.window_resized = true;
        }
        return true;
    }
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN: {
        za_key k;
        if (msg == WM_KEYDOWN && !(lp & (1LL << 30)) &&
            p->pending.digit_count < ZA_ARRAY_LEN(p->pending.digits)) {
            char key = 0;
            if (wp >= '0' && wp <= '9') key = (char)wp;
            else if (wp >= VK_NUMPAD0 && wp <= VK_NUMPAD9) key = (char)('0'+wp-VK_NUMPAD0);
            else if (wp == VK_BACK) key = '\b';
            if (key) p->pending.digits[p->pending.digit_count++] = key;
        }
        if (map_vk(wp, &k)) {
            if (!(lp & (1LL << 30))) p->pending.keys_pressed[k] = true;
            p->pending.keys[k] = true;
        }
        if (msg == WM_SYSKEYDOWN && wp == VK_F4) p->quit = true;
        return true;
    }
    case WM_KEYUP:
    case WM_SYSKEYUP: {
        za_key k;
        if (map_vk(wp, &k)) p->pending.keys[k] = false;
        return true;
    }
    case WM_KILLFOCUS:
        p->pending.digit_count = 0;
        memset(p->pending.keys, 0, sizeof(p->pending.keys));
        memset(p->pending.keys_pressed, 0, sizeof(p->pending.keys_pressed));
        p->pending.mouse_left_pressed = p->pending.mouse_right_pressed = false;
        p->pending.mouse_dx = p->pending.mouse_dy = p->pending.wheel_delta = 0;
        p->pending.mouse_left = false;
        p->pending.mouse_right = false;
        p->has_mouse_pos = false;
        return true;
    case WM_MOUSEMOVE: {
        i32 mx = GET_X_LPARAM(lp);
        i32 my = GET_Y_LPARAM(lp);
        if (p->has_mouse_pos) {
            p->pending.mouse_dx += (f32)(mx - p->last_mouse_x);
            p->pending.mouse_dy += (f32)(my - p->last_mouse_y);
        }
        p->last_mouse_x = mx;
        p->last_mouse_y = my;
        p->has_mouse_pos = true;
        p->pending.mouse_x = mx;
        p->pending.mouse_y = my;
        return true;
    }
    case WM_LBUTTONDOWN:
        p->pending.mouse_left = true;
        p->pending.mouse_left_pressed = true;
        return true;
    case WM_LBUTTONUP:
        p->pending.mouse_left = false;
        return true;
    case WM_RBUTTONDOWN:
        p->pending.mouse_right = true;
        p->pending.mouse_right_pressed = true;
        return true;
    case WM_RBUTTONUP:
        p->pending.mouse_right = false;
        return true;
    case WM_MOUSEWHEEL:
        p->pending.wheel_delta += (f32)GET_WHEEL_DELTA_WPARAM(wp) / (f32)WHEEL_DELTA;
        return true;
    default:
        return false;
    }
}

static LRESULT CALLBACK za_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    za_platform *p = (za_platform *)GetWindowLongPtrA(hwnd, GWLP_USERDATA);
    if (msg == WM_NCCREATE) {
        CREATESTRUCTA *cs = (CREATESTRUCTA *)lp;
        SetWindowLongPtrA(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
        return TRUE;
    }
    if (!p) return DefWindowProcA(hwnd, msg, wp, lp);

    AcquireSRWLockExclusive(&p->lock);
    bool handled = handle_input(p, msg, wp, lp);
    bool wake = msg == WM_SIZE || p->quit;
    ReleaseSRWLockExclusive(&p->lock);
    if (wake) WakeAllConditionVariable(&p->changed);
    if (!handled) return DefWindowProcA(hwnd, msg, wp, lp);
    if (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN) SetCapture(hwnd);
    if (msg == WM_LBUTTONUP || msg == WM_RBUTTONUP) ReleaseCapture();
    return 0;
}

static void copy_str(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    size_t n = strlen(src);
    if (n >= cap) n = cap - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

void za_config_default(za_config *cfg) {
    memset(cfg, 0, sizeof(*cfg));
    cfg->width = 1280;
    cfg->height = 720;
    cfg->mcp_port = 0;
    cfg->headless = false;
    cfg->no_sound = false;
    cfg->levels = (za_audio_levels){1,1,1,1};
    cfg->rt_enabled = true;
    copy_str(cfg->scene_path, sizeof(cfg->scene_path), "assets/scenes/nagisa_town.zascene");
    cfg->initial_mood = ZA_MOOD_DAY;
}

void za_config_parse_args(za_config *cfg, int argc, char **argv) {
    for (int i = 1; i < argc; ++i) {
        const char *a = argv[i];
        if (strcmp(a, "--profile-display") == 0) {
            cfg->benchmark = cfg->profile = cfg->profile_swap = cfg->profile_display = true;
            cfg->no_sound = true;
        } else if (strcmp(a, "--benchmark") == 0 || strcmp(a, "--profile") == 0 || strcmp(a, "--profile-swap") == 0) {
            if (strcmp(a, "--benchmark") != 0) cfg->profile = true;
            if (strcmp(a, "--profile-swap") == 0) cfg->profile_swap = true;
            cfg->benchmark = true;
            cfg->headless = true;
            cfg->no_sound = true;
        } else if (!strcmp(a,"--route") || !strcmp(a,"--interior-route") || !strcmp(a,"--visit-route")) {
            cfg->interior_route = !strcmp(a,"--interior-route");
            cfg->visit_route = !strcmp(a,"--visit-route");
            cfg->route = cfg->benchmark = cfg->headless = cfg->no_sound = cfg->start_in_play = true;
        } else if (strcmp(a, "--gpu") == 0 && i + 1 < argc) {
            cfg->system_gpu = strcmp(argv[++i], "system") == 0;
        } else if (strcmp(a, "--no-ray-reuse") == 0) {
            cfg->disable_ray_reuse = true;
        } else if (strcmp(a, "--rt-backend") == 0 && i + 1 < argc) {
            const char *backend = argv[++i];
            cfg->rt_backend = strcmp(backend, "compute") == 0 ? ZA_RT_COMPUTE :
                              strcmp(backend, "dxr") == 0 ? ZA_RT_DXR : ZA_RT_AUTO;
        } else if (strcmp(a, "--rt") == 0 && i + 1 < argc) {
            const char *quality = argv[++i];
            cfg->rt_enabled = strcmp(quality, "off") != 0;
            cfg->rt_balanced = strcmp(quality, "balanced") == 0;
        } else if (strcmp(a, "--headless") == 0) {
            cfg->headless = true;
            cfg->no_sound = true;
        } else if (strcmp(a, "--no-sound") == 0) {
            cfg->no_sound = true;
        } else if (i+1 < argc && (!strcmp(a,"--music") || !strcmp(a,"--ambience") ||
                                  !strcmp(a,"--effects") || !strcmp(a,"--voices"))) {
            char *end;
            const char *number=argv[++i];
            long v=strtol(number,&end,10);
            if (end==number || *end || v<0 || v>100) continue;
            f32 volume=(f32)v*.01f;
            if (!strcmp(a,"--music")) cfg->levels.music=volume;
            if (!strcmp(a,"--ambience")) cfg->levels.ambience=volume;
            if (!strcmp(a,"--effects")) cfg->levels.effects=volume;
            if (!strcmp(a,"--voices")) cfg->levels.speech=volume;
        } else if (strcmp(a, "--directory") == 0) {
            cfg->directory = true;
        } else if (strcmp(a, "--play") == 0) {
            cfg->start_in_play = true;
        } else if (strcmp(a, "--width") == 0 && i + 1 < argc) {
            i32 v = atoi(argv[++i]);
            if (v >= 320 && v <= 7680) cfg->width = v;
        } else if (strcmp(a, "--height") == 0 && i + 1 < argc) {
            i32 v = atoi(argv[++i]);
            if (v >= 240 && v <= 4320) cfg->height = v;
        } else if (strcmp(a, "--mcp-port") == 0 && i + 1 < argc) {
            i32 v = atoi(argv[++i]);
            if (v > 0 && v < 65536) cfg->mcp_port = (u16)v;
        } else if (strcmp(a, "--scene") == 0 && i + 1 < argc) {
            copy_str(cfg->scene_path, sizeof(cfg->scene_path), argv[++i]);
        } else if (strcmp(a, "--arrival") == 0 && i + 1 < argc) {
            copy_str(cfg->arrival, sizeof(cfg->arrival), argv[++i]);
            cfg->start_in_play = true;
        } else if (strcmp(a, "--view") == 0 && i + 1 < argc) {
            copy_str(cfg->view_name, sizeof(cfg->view_name), argv[++i]);
            cfg->start_in_play = true;
        } else if (strcmp(a, "--no-hud") == 0) {
            cfg->no_hud = true;
        } else if (strcmp(a, "--shot") == 0 && i + 1 < argc) {
            copy_str(cfg->shot_path, sizeof(cfg->shot_path), argv[++i]);
        } else if (strcmp(a, "--frames") == 0 && i + 1 < argc) {
            i32 v = atoi(argv[++i]);
            if (v > 0) cfg->max_frames = (u32)v;
        } else if (strcmp(a, "--mood") == 0 && i + 1 < argc) {
            const char *m = argv[++i];
            cfg->mood_explicit = true;
            if (strcmp(m, "golden") == 0) cfg->initial_mood = ZA_MOOD_GOLDEN;
            else if (strcmp(m, "dusk") == 0) cfg->initial_mood = ZA_MOOD_DUSK;
            else cfg->initial_mood = ZA_MOOD_DAY;
        }
    }
    if (cfg->profile_display) cfg->headless = false;
    if (cfg->benchmark && !cfg->max_frames && !cfg->visit_route) cfg->max_frames = 180;
}

static bool open_window(za_platform *p, const za_config *cfg, const char *title) {
    WNDCLASSEXA wc = { 0 };
    wc.cbSize = sizeof(wc);
    wc.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = za_wnd_proc;
    wc.hInstance = p->hinst;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.lpszClassName = "ZeroAnimeEngineWnd";
    RegisterClassExA(&wc);

    DWORD style = cfg->headless || cfg->profile_display ? WS_POPUP : WS_OVERLAPPEDWINDOW;
    RECT rc = { 0, 0, cfg->width, cfg->height };
    AdjustWindowRect(&rc, style, FALSE);

    int wx = cfg->headless ? -32000 : CW_USEDEFAULT;
    int wy = cfg->headless ? -32000 : CW_USEDEFAULT;
    if (cfg->profile_display) {
        wx = ZA_MAX(0, (GetSystemMetrics(SM_CXSCREEN) - cfg->width) / 2);
        wy = ZA_MAX(0, (GetSystemMetrics(SM_CYSCREEN) - cfg->height) / 2);
    }
    p->hwnd = CreateWindowExA(
        cfg->profile_display ? WS_EX_NOACTIVATE : 0,
        wc.lpszClassName,
        title ? title : "ZeroAnimeEngine",
        style,
        wx, wy,
        rc.right - rc.left,
        rc.bottom - rc.top,
        NULL, NULL, p->hinst, p
    );
    if (!p->hwnd) return false;

    if (!cfg->headless) {
        ShowWindow(p->hwnd, cfg->profile_display ? SW_SHOWNOACTIVATE : SW_SHOW);
        UpdateWindow(p->hwnd);
    }

    return true;
}

static void dispatch_messages(za_platform *p) {
    MSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) za_platform_request_quit(p);
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
}

typedef struct za_window_start {
    za_platform *platform;
    const za_config *config;
    const char *title;
    HANDLE ready;
} za_window_start;

/* OS broadcasts and window moves can block in the Win32 message pump.
   Keep the HWND responsive during loading, presentation and GPU waits.
   Closing requests shutdown, but the swap chain must release the HWND
   before its owner destroys it. */
static DWORD WINAPI window_thread(void *context) {
    za_window_start start = *(const za_window_start *)context;
    za_platform *p = start.platform;
    bool ok = open_window(p, start.config, start.title);
    SetEvent(start.ready);
    if (!ok) return 1;
    for (;;) {
        DWORD wait = MsgWaitForMultipleObjectsEx(1, &p->stop, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (wait == WAIT_OBJECT_0) break;
        if (wait != WAIT_OBJECT_0 + 1) {
            za_platform_request_quit(p);
            WaitForSingleObject(p->stop, INFINITE);
            break;
        }
        dispatch_messages(p);
    }
    DestroyWindow(p->hwnd);
    return 0;
}

za_result za_platform_create(za_platform **out, const za_config *cfg, const char *title) {
    if (!out || !cfg) return ZA_ERR_INVALID;
    *out = NULL;
    init_qpc();

    SetProcessDPIAware();

    za_platform *p = (za_platform *)calloc(1, sizeof(*p));
    if (!p) return ZA_ERR_MEMORY;
    p->hinst = GetModuleHandleA(NULL);
    InitializeSRWLock(&p->lock);
    InitializeConditionVariable(&p->changed);
    p->pending.viewport_w = cfg->width;
    p->pending.viewport_h = cfg->height;
    p->headless = cfg->headless;
    p->pause_minimized = !cfg->headless && !cfg->mcp_port && !cfg->max_frames;

    p->stop = CreateEventW(NULL, TRUE, FALSE, NULL);
    za_window_start start = { p, cfg, title, CreateEventW(NULL, FALSE, FALSE, NULL) };
    if (p->stop && start.ready)
        p->thread = CreateThread(NULL, 0, window_thread, &start, 0, NULL);
    if (p->thread) WaitForSingleObject(start.ready, INFINITE);
    else open_window(p, cfg, title);
    if (start.ready) CloseHandle(start.ready);
    if (!p->hwnd) {
        za_platform_destroy(p);
        return ZA_ERR_IO;
    }
    *out = p;
    return ZA_OK;
}

void za_platform_destroy(za_platform *p) {
    if (!p) return;
    if (p->thread) {
        SetEvent(p->stop);
        WaitForSingleObject(p->thread, INFINITE);
        CloseHandle(p->thread);
    } else if (p->hwnd) {
        DestroyWindow(p->hwnd);
    }
    if (p->stop) CloseHandle(p->stop);
    UnregisterClassA("ZeroAnimeEngineWnd", p->hinst);
    free(p);
}

bool za_platform_poll(za_platform *p, za_input *input) {
    if (!p || !input) return false;
    if (!p->thread) {
        /* Resource-constrained fallback runs the pump on its creator. */
        do {
            dispatch_messages(p);
            if (p->quit || !p->pause_minimized || !p->minimized) break;
        } while (WaitMessage());
    }
    AcquireSRWLockExclusive(&p->lock);
    while (p->thread && p->pause_minimized && p->minimized && !p->quit)
        SleepConditionVariableSRW(&p->changed, &p->lock, INFINITE, 0);
    *input = p->pending;
    memset(p->pending.keys_pressed, 0, sizeof(p->pending.keys_pressed));
    p->pending.digit_count = 0;
    p->pending.mouse_dx = p->pending.mouse_dy = p->pending.wheel_delta = 0;
    p->pending.mouse_left_pressed = p->pending.mouse_right_pressed = false;
    /* Resize once after an interactive drag. DXGI stretches the last size. */
    if (p->sizing) input->window_resized = false;
    else p->pending.window_resized = false;
    bool playing = !p->quit;
    ReleaseSRWLockExclusive(&p->lock);
    return playing;
}

void *za_platform_hwnd(const za_platform *plat) { return plat ? plat->hwnd : NULL; }
void za_platform_size(za_platform *plat, i32 *out_w, i32 *out_h) {
    if (plat) AcquireSRWLockShared(&plat->lock);
    if (out_w) *out_w = plat ? plat->pending.viewport_w : 0;
    if (out_h) *out_h = plat ? plat->pending.viewport_h : 0;
    if (plat) ReleaseSRWLockShared(&plat->lock);
}
void za_platform_set_title(za_platform *plat, const char *title) {
    if (plat && plat->hwnd && !plat->headless && title) SetWindowTextA(plat->hwnd, title);
}
bool za_platform_is_headless(const za_platform *plat) { return plat ? plat->headless : false; }
void za_platform_request_quit(za_platform *plat) {
    if (!plat) return;
    AcquireSRWLockExclusive(&plat->lock);
    plat->quit = true;
    ReleaseSRWLockExclusive(&plat->lock);
    WakeAllConditionVariable(&plat->changed);
}

u64 za_time_now(void) {
    init_qpc();
    LARGE_INTEGER li;
    QueryPerformanceCounter(&li);
    return (u64)li.QuadPart;
}

f64 za_time_diff_sec(u64 start, u64 end) {
    init_qpc();
    return end >= start ? (f64)(end - start) / (f64)g_qpc_freq : 0.0;
}

f64 za_time_diff_ms(u64 start, u64 end) {
    return za_time_diff_sec(start, end) * 1000.0;
}

u64 za_process_memory_kb(void) {
    PROCESS_MEMORY_COUNTERS pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        return (u64)(pmc.WorkingSetSize / 1024);
    }
    return 0;
}

const u8 *za_file_map_read(const char *path, size_t *bytes) {
    *bytes = 0;
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER size;
    HANDLE map = NULL;
    if (GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart <= 0x20000000)
        map = CreateFileMappingW(file, NULL, PAGE_READONLY, 0, 0, NULL);
    CloseHandle(file);
    if (!map) return NULL;
    const u8 *base = MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0);
    CloseHandle(map);
    if (base) *bytes = (size_t)size.QuadPart;
    return base;
}

void za_file_unmap(const void *base) {
    if (base) UnmapViewOfFile(base);
}

za_result za_file_read_all(za_arena *arena, const char *path, u8 **out_data, size_t *out_size) {
    if (!arena || !path || !out_data || !out_size) return ZA_ERR_INVALID;
    *out_data = NULL;
    *out_size = 0;

    HANDLE fh = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (fh == INVALID_HANDLE_VALUE) return ZA_ERR_IO;

    LARGE_INTEGER fsz;
    if (!GetFileSizeEx(fh, &fsz) || fsz.QuadPart < 0 || fsz.QuadPart > (LONGLONG)0x20000000) {
        CloseHandle(fh);
        return ZA_ERR_IO;
    }
    size_t size = (size_t)fsz.QuadPart;
    u8 *mem = (u8 *)za_arena_push(arena, size + 1, 16);
    if (!mem) {
        CloseHandle(fh);
        return ZA_ERR_MEMORY;
    }

    size_t read_total = 0;
    while (read_total < size) {
        DWORD chunk = (DWORD)ZA_MIN(size - read_total, (size_t)0x04000000);
        DWORD got = 0;
        if (!ReadFile(fh, mem + read_total, chunk, &got, NULL) || got == 0) {
            CloseHandle(fh);
            return ZA_ERR_IO;
        }
        read_total += got;
    }
    mem[size] = 0;
    CloseHandle(fh);
    *out_data = mem;
    *out_size = size;
    return ZA_OK;
}

za_result za_file_write_all(const char *path, const void *data, size_t size) {
    if (!path || (!data && size > 0)) return ZA_ERR_INVALID;
    HANDLE fh = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (fh == INVALID_HANDLE_VALUE) return ZA_ERR_IO;

    const u8 *p = (const u8 *)data;
    size_t written_total = 0;
    while (written_total < size) {
        DWORD chunk = (DWORD)ZA_MIN(size - written_total, (size_t)0x04000000);
        DWORD put = 0;
        if (!WriteFile(fh, p + written_total, chunk, &put, NULL) || put == 0) {
            CloseHandle(fh);
            return ZA_ERR_IO;
        }
        written_total += put;
    }
    CloseHandle(fh);
    return ZA_OK;
}

u64 za_file_mtime(const char *path) {
    if (!path) return 0;
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &fad)) return 0;
    ULARGE_INTEGER ul;
    ul.LowPart = fad.ftLastWriteTime.dwLowDateTime;
    ul.HighPart = fad.ftLastWriteTime.dwHighDateTime;
    return ul.QuadPart;
}

bool za_file_exists(const char *path) {
    if (!path) return false;
    DWORD attr = GetFileAttributesA(path);
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

bool za_path_resolve_exe_dir(char *out_buf, size_t cap) {
    if (!out_buf || cap == 0) return false;
    DWORD len = GetModuleFileNameA(NULL, out_buf, (DWORD)cap);
    if (len == 0 || len >= cap) return false;
    for (i32 i = (i32)len - 1; i >= 0; --i) {
        if (out_buf[i] == '\\' || out_buf[i] == '/') {
            out_buf[i] = '\0';
            return true;
        }
    }
    out_buf[0] = '.';
    out_buf[1] = '\0';
    return true;
}

bool za_path_set_cwd(const char *dir) {
    return dir && SetCurrentDirectoryA(dir) != 0;
}

void za_log(const char *fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    OutputDebugStringA(buf);
    fputs(buf, stdout);
    fflush(stdout);
}
