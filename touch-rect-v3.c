// touch-rect shim v3 (generic): physical button -> touch at rectangle center
// LD_PRELOAD over ua_host64; intercepts SDL_PollEvent. Proven on Ninja
// Arashi 3 by Gabriel 2026-12-30 ("ficou bom"), now replicated.
//
// Host pointer path (v2 finding): host ignores SDL mouse/finger; the only
// touch path is its own pointer (arrow on spot + L3 click). So we call
// host pointer_warp(0,x,y) + pointer_key(106=L3,down/up). Offsets for
// ua_host64 BuildID 90fb6b549399286a242eb81b2d6bf4b6283a8b64 (md5
// c6e7882f5d3db370154da7c4363c6397, same in every kit checked); prologue
// bytes checked, on mismatch events pass through untouched.
//
// v3 fixes Gabriel's cursor complaint 2026-12-30: cursor stayed on screen,
// Select removed it but then action buttons died (host toggle disables the
// pointer, so pointer_key touch stops) and left stick was the mouse, so
// character only moved on d-pad. Fix: Select is swallowed here and only
// shows/hides the arrow (warp offscreen / back to center); pointer stays
// enabled internally so quadrado buttons ALWAYS work. UA_POINTER_MOVE must
// be rstick (right stick = arrow in menus); left stick is turned into
// synthetic d-pad events here so it moves the character like the d-pad.
// After a mapped button is released the arrow warps offscreen again
// (unless Select turned menu-cursor mode on); Start release leaves menu
// mode. Select+Start exit is gptokeyb2 reading evdev, unaffected.
//
// Config via env (in port.env):
//   TOUCH_RECT_MAP="start:160,360;x:438,413;a:549,398;y:483,328;b:570,298;r1:570,298"
//   TOUCH_RECT_LSTICK=dpad   (default; "none" disables stick->dpad)
#define _GNU_SOURCE
#include <SDL2/SDL.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int (*poll_fn)(SDL_Event *);
typedef void (*warp_fn)(int normalized, double x, double y);
typedef int (*key_fn)(int android_code, int down);
static poll_fn real_poll = NULL;
static warp_fn host_warp = NULL;
static key_fn host_key = NULL;
static int host_checked = 0;
static int held = 0;
static int cursor_show = 1;  // menu mode at boot; Start release -> play mode

#define OFF_POINTER_KEY  0x3c200
#define OFF_POINTER_WARP 0x3cbb0
#define PROLOGUE_KEY     0xa9ba7bfdu
#define PROLOGUE_WARP    0xa9bb7bfdu
#define ANDROID_THUMBL   106

struct map { int btn; int x; int y; char name[24]; };
static struct map maps[32];
static int nmaps = -1;
static int lstick_dpad = 1;

static int btn_from_name(const char *s, size_t n) {
    struct { const char *n; int b; } t[] = {
        {"a", SDL_CONTROLLER_BUTTON_A}, {"b", SDL_CONTROLLER_BUTTON_B},
        {"x", SDL_CONTROLLER_BUTTON_X}, {"y", SDL_CONTROLLER_BUTTON_Y},
        {"l1", SDL_CONTROLLER_BUTTON_LEFTSHOULDER},
        {"r1", SDL_CONTROLLER_BUTTON_RIGHTSHOULDER},
        {"l2", SDL_CONTROLLER_BUTTON_LEFTSHOULDER},   // note: triggers are axes; l2/r2 here alias shoulders if a kit maps them so
        {"r2", SDL_CONTROLLER_BUTTON_RIGHTSHOULDER},
        {"start", SDL_CONTROLLER_BUTTON_START},
        {"back", SDL_CONTROLLER_BUTTON_BACK},
        {"l3", SDL_CONTROLLER_BUTTON_LEFTSTICK},
        {"r3", SDL_CONTROLLER_BUTTON_RIGHTSTICK},
        {"up", SDL_CONTROLLER_BUTTON_DPAD_UP},
        {"down", SDL_CONTROLLER_BUTTON_DPAD_DOWN},
        {"left", SDL_CONTROLLER_BUTTON_DPAD_LEFT},
        {"right", SDL_CONTROLLER_BUTTON_DPAD_RIGHT},
    };
    for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++)
        if (strlen(t[i].n) == n && strncmp(s, t[i].n, n) == 0) return t[i].b;
    return -1;
}

static void parse_map(void) {
    if (nmaps >= 0) return;
    nmaps = 0;
    const char *ls = getenv("TOUCH_RECT_LSTICK");
    if (ls && strcmp(ls, "none") == 0) lstick_dpad = 0;
    const char *e = getenv("TOUCH_RECT_MAP");
    if (!e) { fprintf(stderr, "[touch-rect] v3 no TOUCH_RECT_MAP, cursor/lstick only\n"); return; }
    char buf[1024];
    snprintf(buf, sizeof buf, "%s", e);
    for (char *tok = strtok(buf, ";"); tok && nmaps < 32; tok = strtok(NULL, ";")) {
        char *colon = strchr(tok, ':');
        if (!colon) continue;
        int btn = btn_from_name(tok, colon - tok);
        int x, y;
        if (btn < 0 || sscanf(colon + 1, "%d,%d", &x, &y) != 2) continue;
        maps[nmaps].btn = btn; maps[nmaps].x = x; maps[nmaps].y = y;
        snprintf(maps[nmaps].name, sizeof maps[nmaps].name, "%.*s", (int)(colon - tok), tok);
        nmaps++;
    }
    fprintf(stderr, "[touch-rect] v3 map %d quadrados lstick_dpad=%d\n", nmaps, lstick_dpad);
}

static int resolve_host(void) {
    if (host_checked) return host_warp && host_key;
    host_checked = 1;
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return 0;
    char line[512];
    uintptr_t base = 0;
    while (fgets(line, sizeof line, f)) {
        if (!strstr(line, "ua_host64")) continue;
        unsigned long start, off;
        if (sscanf(line, "%lx-%*lx %*4s %lx", &start, &off) == 2 && off == 0) { base = start; break; }
    }
    fclose(f);
    if (!base) { fprintf(stderr, "[touch-rect] host base not found, passing through\n"); return 0; }
    uint32_t pk = *(uint32_t *)(base + OFF_POINTER_KEY);
    uint32_t pw = *(uint32_t *)(base + OFF_POINTER_WARP);
    if (pk != PROLOGUE_KEY || pw != PROLOGUE_WARP) {
        fprintf(stderr, "[touch-rect] host build mismatch pk=%08x pw=%08x, passing through\n", pk, pw);
        return 0;
    }
    host_key = (key_fn)(base + OFF_POINTER_KEY);
    host_warp = (warp_fn)(base + OFF_POINTER_WARP);
    fprintf(stderr, "[touch-rect] v3 host pointer_warp+pointer_key resolved\n");
    return 1;
}

// synthetic d-pad queue (left stick -> character)
static SDL_Event queue[16];
static int qhead = 0, qtail = 0;
static void push_btn(int btn, int down) {
    int next = (qtail + 1) % 16;
    if (next == qhead) return;
    memset(&queue[qtail], 0, sizeof(SDL_Event));
    queue[qtail].type = down ? SDL_CONTROLLERBUTTONDOWN : SDL_CONTROLLERBUTTONUP;
    queue[qtail].cbutton.button = btn;
    queue[qtail].cbutton.state = down ? SDL_PRESSED : SDL_RELEASED;
    qtail = next;
}
static int axis_state[2] = {0, 0};  // -1,0,1 per axis X,Y
static void stick_axis(int axis, int value) {
    int s = value > 16000 ? 1 : value < -16000 ? -1 : (value < 8000 && value > -8000) ? 0 : axis_state[axis];
    if (s == axis_state[axis]) return;
    int neg = axis == 0 ? SDL_CONTROLLER_BUTTON_DPAD_LEFT : SDL_CONTROLLER_BUTTON_DPAD_UP;
    int pos = axis == 0 ? SDL_CONTROLLER_BUTTON_DPAD_RIGHT : SDL_CONTROLLER_BUTTON_DPAD_DOWN;
    if (axis_state[axis] == -1) push_btn(neg, 0);
    if (axis_state[axis] == 1) push_btn(pos, 0);
    if (s == -1) push_btn(neg, 1);
    if (s == 1) push_btn(pos, 1);
    axis_state[axis] = s;
    fprintf(stderr, "[touch-rect] lstick axis%d -> dpad state %d\n", axis, s);
}

static void dummy(SDL_Event *ev, int x, int y) {
    memset(ev, 0, sizeof *ev);
    ev->type = SDL_MOUSEMOTION;
    ev->motion.x = x; ev->motion.y = y;
}

int SDL_PollEvent(SDL_Event *ev) {
    if (!real_poll) real_poll = (poll_fn)dlsym(RTLD_NEXT, "SDL_PollEvent");
    parse_map();
    if (qhead != qtail) { *ev = queue[qhead]; qhead = (qhead + 1) % 16; return 1; }
    int r = real_poll(ev);
    if (!r) return r;

    if (lstick_dpad && ev->type == SDL_CONTROLLERAXISMOTION &&
        (ev->caxis.axis == SDL_CONTROLLER_AXIS_LEFTX || ev->caxis.axis == SDL_CONTROLLER_AXIS_LEFTY)) {
        stick_axis(ev->caxis.axis == SDL_CONTROLLER_AXIS_LEFTX ? 0 : 1, ev->caxis.value);
        // pass axis through too (virtual pad); queued dpad comes next polls
        return r;
    }

    if (ev->type == SDL_CONTROLLERBUTTONDOWN || ev->type == SDL_CONTROLLERBUTTONUP) {
        int down = ev->type == SDL_CONTROLLERBUTTONDOWN;
        // Select: show/hide arrow ONLY; pointer stays enabled, buttons keep working
        if (ev->cbutton.button == SDL_CONTROLLER_BUTTON_BACK) {
            if (down && resolve_host()) {
                cursor_show = !cursor_show;
                if (cursor_show) host_warp(0, 320, 240); else host_warp(0, -200, -200);
                fprintf(stderr, "[touch-rect] select -> cursor %s (toque continua ligado)\n",
                        cursor_show ? "mostra" : "esconde");
            }
            dummy(ev, -200, -200);
            return 1;
        }
        for (int i = 0; i < nmaps; i++) {
            if (ev->cbutton.button != maps[i].btn) continue;
            if (!resolve_host()) return r;
            host_warp(0, maps[i].x, maps[i].y);
            int ret = -1;
            if (down) { if (held == 0) ret = host_key(ANDROID_THUMBL, 1); held++; }
            else {
                if (held > 0) held--;
                if (held == 0) {
                    ret = host_key(ANDROID_THUMBL, 0);
                    if (maps[i].btn == SDL_CONTROLLER_BUTTON_START) cursor_show = 0;
                    if (!cursor_show) host_warp(0, -200, -200);  // arrow offscreen in play
                }
            }
            fprintf(stderr, "[touch-rect] %s %s -> %d,%d warp+l3 ret=%d held=%d cursor_show=%d\n",
                    maps[i].name, down ? "down" : "up", maps[i].x, maps[i].y, ret, held, cursor_show);
            dummy(ev, maps[i].x, maps[i].y);
            return 1;
        }
    }
    return r;
}
