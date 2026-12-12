// realistic_soil 1.0.0 ("Realistic Excavator Physics - Soil & Load") - part of Realistic Excavator Physics & Soil for
// Dirt Town (by ignac, MIT licence). Called soil_by_machine up to 0.10 (see docs/TEST_LOG.md).
// Code mod for the Dirt Town Mod Loader 2.4+. Game builds: 0.2.0 5c25db8fe242 (everything), and the dirt part also on
// 0.1.0 9b728dc85f75 and 0.2.0 6567e33bb70c.
//
// 1. Dirt by machine. The game has one set of soil numbers for every machine. Dirt hard enough to feel right under an
//    excavator's bucket is too hard for a dozer blade. This mod keeps the physics pack's dirt for every machine and, only
//    while you drive an excavator (a machine whose name contains one of the "excavator names"), switches four numbers of
//    the dirt to the excavator values: cohesion, cut, shear_friction, tensile (a separate set with the planing bucket).
//    It finds the game's parsed dirt record in memory by its known numbers (a background scan that reads through
//    ReadProcessMemory, so memory the game frees meanwhile can't crash it) and writes those four floats, nothing else.
// 2. Load tilt by machine (5c25db8fe242 only). The grains' [load] over_tilt_deg is how far a container must tip before
//    its load lets go; the game has one value for every container. While an excavator's bucket is opening to dump
//    (moved toward open in the last few seconds and near fully open) it is set low (20) so the last soil slides out;
//    the rest of the time it is the game's 45, so a dumper standing a few degrees off level keeps its load asleep.
//    The value lives in the site object at site+0x166dc (parser game+0x615A10, called from game+0xEF9114 with the site
//    in r14; read every step), right after [couple] weight (site+0x166d8, 1.0). It is written only when that neighbour
//    reads 1.0 and the tilt is a sane angle; otherwise the tilt part switches itself off and logs why.
// The mod checks the game build at start and switches itself off on any build it doesn't know.
#include <stdint.h>
#include <stddef.h>
typedef int BOOL; typedef unsigned long DWORD; typedef void* HANDLE; typedef void* HINSTANCE; typedef void* LPVOID;
typedef unsigned short wchar_t16;
#include "modloader_core.h"
#define WINAPI __stdcall
__declspec(dllimport) HANDLE WINAPI GetModuleHandleW(const wchar_t16*);
__declspec(dllimport) DWORD WINAPI GetModuleFileNameW(HANDLE, wchar_t16*, DWORD);
__declspec(dllimport) void* WINAPI GetProcAddress(HANDLE, const char*);
typedef struct { void* BaseAddress; void* AllocationBase; DWORD AllocationProtect; unsigned short PartitionId; unsigned short pad;
                 size_t RegionSize; DWORD State, Protect, Type, pad2; } MBI;
__declspec(dllimport) size_t WINAPI VirtualQuery(const void*, MBI*, size_t);
__declspec(dllimport) HANDLE WINAPI CreateThread(void*, size_t, DWORD (WINAPI*)(void*), void*, DWORD, DWORD*);
__declspec(dllimport) BOOL WINAPI CloseHandle(HANDLE);
__declspec(dllimport) unsigned long long WINAPI GetTickCount64(void);
__declspec(dllimport) HANDLE WINAPI GetCurrentProcess(void);
__declspec(dllimport) BOOL WINAPI ReadProcessMemory(HANDLE, const void*, void*, size_t, size_t*);
void* memset(void* d, int c, size_t n) { unsigned char* p = d; while (n--) *p++ = (unsigned char)c; return d; }
void* memcpy(void* d, const void* s, size_t n) { unsigned char* p = d; const unsigned char* q = s; while (n--) *p++ = *q++; return d; }
int _fltused = 0;

static const MLApi* ml;
static const char* MOD = "realistic_soil";
static uintptr_t g_base;
// dirt record layout (parsed material table, this build): offsets of the floats
#define M_REPOSE 0xA8
#define M_COHESION 0xB0
#define M_BULK 0xC0
#define M_BEARING 0xC8
#define M_BEARING_GAIN 0xD8
#define M_CUT 0xDC
#define M_SHEAR 0x104
#define M_TENSILE 0x118

typedef struct { float cohesion, cut, shear, tensile; } Soil;
static Soil g_base_soil = {2.4f, 100000.f, 1.6f, 100000.f};   // B23: the pack's dirt (everything but excavators)
static Soil g_exc_soil  = {2.9f, 400000.f, 1.8f, 100000.f};   // B20: the excavator feel
static Soil g_plan_soil = {2.9f, 320000.f, 1.8f, 100000.f};   // excavator with the planing bucket: B28, cut lower
#define MAXREC 16
static volatile int g_nrec; static uintptr_t g_rec[MAXREC];
static volatile int g_scanning; static int g_mode = -1; static int g_off;
static unsigned long long g_next_check, g_next_tool; static int g_planing;

static int starts(const char* s, const char* p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static int contains(const char* s, const char* p) { for (; *s; s++) if (starts(s, p)) return 1; return 0; }
static float atof_(const char* s) {
    float v = 0, f = 1; int neg = 0; while (*s == ' ') s++;
    if (*s == '-') { neg = 1; s++; }
    while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
    if (*s == '.' || *s == ',') { s++; while (*s >= '0' && *s <= '9') { f /= 10; v += (*s++ - '0') * f; } }
    return neg ? -v : v;
}
static int near_(float a, float b) { float d = a - b; if (d < 0) d = -d; float m = b < 0 ? -b : b; return d <= m * 1e-4f + 1e-6f; }


static int readable(uintptr_t p, size_t n) {
    MBI m; if (p < 0x10000 || (p & 7)) return 0;
    if (VirtualQuery((void*)p, &m, sizeof m) != sizeof m || m.State != 0x1000) return 0;
    if (!(m.Protect & 0x66)) return 0;                     // R, RW, RX, RWX
    return p + n <= (uintptr_t)m.BaseAddress + m.RegionSize;
}
static uintptr_t g_img_lo, g_img_hi;
// a game machine object: vtable in the exe, name {char* +0x08, len +0x10} printable
static int machine_name(uintptr_t o, char* out, int n) {
    if (!readable(o, 0x20)) return 0;
    uintptr_t vt = *(uintptr_t*)o; if (vt < g_img_lo || vt >= g_img_hi) return 0;
    uintptr_t np = *(uintptr_t*)(o + 8); size_t len = *(size_t*)(o + 0x10);
    if (len == 0 || len >= (size_t)n || !readable(np, len)) return 0;
    for (size_t i = 0; i < len; i++) { char c = ((char*)np)[i]; if (c < 32 || c > 126) return 0; out[i] = c; }
    out[len] = 0; return (int)len;
}
static char g_tool[64];
// look through the excavator object for pointers to other machines (its bucket / attachment) and report one whose
// name says "planing"
static int has_planing(uintptr_t ex) {
    int found = 0; char nm[64]; g_tool[0] = 0;
    if (!readable(ex, 0x4000)) return 0;
    for (int i = 0; i < 0x4000 / 8; i++) {
        uintptr_t p = ((uintptr_t*)ex)[i];
        if (p == ex || p < 0x10000 || (p & 7)) continue;
        if (machine_name(p, nm, sizeof nm) > 0 && (contains(nm, "bucket") || contains(nm, "planing") || contains(nm, "attach"))) {
            if (!g_tool[0] || contains(nm, "planing")) { for (int k = 0; k < 63 && nm[k]; k++) { g_tool[k] = nm[k]; g_tool[k + 1] = 0; } }
            if (contains(nm, "planing")) found = 1;
        }
    }
    return found;
}


// "excavator names" setting: a comma list; a machine counts as an excavator when its name contains any of them
static char g_names[256] = "excavator, realistic";
static int name_listed(const char* nm) {
    const char* p = g_names;
    while (*p) {
        while (*p == ' ' || *p == ',') p++;
        char w[64]; int k = 0;
        while (*p && *p != ',' && k < 63) w[k++] = *p++;
        while (k && w[k - 1] == ' ') k--;
        w[k] = 0;
        if (k && contains(nm, w)) return 1;
    }
    return 0;
}

// safe copy: memory the game frees while we look returns 0 here instead of crashing the game (0.6)
static int copy_mem(uintptr_t src, void* dst, size_t n) {
    size_t got = 0;
    return ReadProcessMemory(GetCurrentProcess(), (const void*)src, dst, n, &got) && got == n;
}
static int is_dirt_at(uintptr_t r) {            // reads a copy of the record, never the live memory directly
    float f[0x120 / 4];
    if (!copy_mem(r, f, sizeof f)) return 0;
    return near_(f[M_BEARING / 4], 410000.f) && near_(f[M_BEARING_GAIN / 4], 200000.f) && near_(f[M_BULK / 4], 1600.f)
        && near_(f[M_REPOSE / 4], 38.f);
}
#define CHUNK 65536
static uint32_t g_buf[(CHUNK + 0x200) / 4];
static DWORD WINAPI Scan(void* arg) {
    int n = 0; uintptr_t found[MAXREC];
    const uint32_t key = 0x48C83200u;   // 410000.0f, dirt bearing
    unsigned char* a = (unsigned char*)0x10000; MBI m;
    unsigned long long t0 = GetTickCount64(), bytes = 0;
    while ((uintptr_t)a < 0x7FFFFFFF0000ull && VirtualQuery(a, &m, sizeof m) == sizeof m) {
        unsigned char* next = (unsigned char*)m.BaseAddress + m.RegionSize;
        if (m.State == 0x1000 && m.Type == 0x20000 && (m.Protect == 0x04) && m.RegionSize < (1ull << 31)) {
            uintptr_t base = (uintptr_t)m.BaseAddress, end = (uintptr_t)next; bytes += m.RegionSize;
            for (uintptr_t c = base; c < end; c += CHUNK) {
                size_t len = end - c; if (len > CHUNK) len = CHUNK;
                if (!copy_mem(c, g_buf, len)) continue;          // freed or changed under us: skip this piece
                size_t cnt = len / 4;
                for (size_t i = 0; i < cnt; i++) {
                    if (g_buf[i] != key) continue;
                    uintptr_t at = c + i * 4; if (at < base + M_BEARING) continue;
                    uintptr_t r = at - M_BEARING;
                    if (r + M_TENSILE + 4 > end) continue;
                    if (is_dirt_at(r) && n < MAXREC) found[n++] = r;
                }
            }
        }
        if (next <= a) break; a = next;
    }
    for (int i = 0; i < n; i++) g_rec[i] = found[i];
    g_nrec = n;
    ml->Log(MOD, "scan: %d dirt record(s) in %.0f MB, %llu ms", n, (double)bytes / 1048576.0, GetTickCount64() - t0);
    for (int i = 0; i < n; i++) { float f[0x120 / 4]; if (!copy_mem(found[i], f, sizeof f)) continue;
        ml->Log(MOD, "  %p: repose %.1f cohesion %.2f bearing %.0f cut %.0f shear %.2f tensile %.0f", (void*)found[i],
            (double)f[M_REPOSE / 4], (double)f[M_COHESION / 4], (double)f[M_BEARING / 4], (double)f[M_CUT / 4], (double)f[M_SHEAR / 4], (double)f[M_TENSILE / 4]); }
    g_scanning = 0; g_mode = -1;
    return 0;
}

static void Apply(const Soil* s) {
    for (int i = 0; i < g_nrec; i++) {
        float* f = (float*)g_rec[i];
        f[M_COHESION / 4] = s->cohesion; f[M_CUT / 4] = s->cut; f[M_SHEAR / 4] = s->shear; f[M_TENSILE / 4] = s->tensile;
    }
}


// 0.8: the grains' [load] over_tilt_deg by machine (game 5c25db8fe242 only). The game keeps it in the site object at
// site+0x166dc (parser game+0x615A10, called from game+0xEF9114 with r14 = site; read every step at game+0x113B805 etc.),
// right after [couple] weight at site+0x166d8. The excavator wants 0 (its load lets go as soon as the bucket tips: clean
// dumps); every other container wants the game's 45, or a dumper standing a few degrees off level never holds its load
// and the soil in it never sleeps. Written only when [couple] weight reads 1.0 and the tilt is a sane angle.
#define SITE_COUPLE_WEIGHT 0x166d8
#define SITE_OVER_TILT     0x166dc
static int g_tilt_on; static float g_exc_tilt = 20.f, g_other_tilt = 45.f, g_dump_zone = 25.f;
static uintptr_t g_tc; static int g_tc_exc; static int g_tilt_last = -1;
// 0.9: the excavator gets the low tilt only while its bucket is opening to dump (within g_dump_zone degrees of fully
// open), so a dumper standing next to it keeps its load asleep the rest of the time.
// Game's excavator class (5c25: vtable slot 3 = game+0x273050): bucket angle machine+0x1270 (rad), open limit
// spec(machine+0x1040)+0x8A0 (deg), as arm_cushion read them. Game's-format excavators (machine+0x1048 -> item, joint
// entries 0xC0 at item+0x38): the joint named "bucket" (not rocker/link), limits entry+0x50 (rad), angle = per-joint state
// machine+0x1070 + i*0x30 + 0x10 (rad), as any_excavator reads them.
static int g_dumping; static float g_prev_ang = 1e9f; static unsigned long long g_last_open; static float g_hold_s = 3.f;
// 0.10: "dumping" also needs the bucket to have moved toward open in the last g_hold_s seconds, so a machine parked with
// its bucket open does not drop the tilt when you get in.
static int bucket_open_deg(uintptr_t m, float* ang, float* open) {
    if (!readable(m, 0x1078)) return 0;
    uintptr_t vt = *(uintptr_t*)m;
    if (vt >= g_img_lo && vt < g_img_hi && readable(vt, 32) && ((uintptr_t*)vt)[3] == g_base + 0x273050) {
        if (!readable(m + 0x1270, 8)) return 0;
        uintptr_t sp = *(uintptr_t*)(m + 0x1040);
        if (!readable(sp + 0x8A0, 8)) return 0;
        *ang = *(float*)(m + 0x1270) * 57.29578f; *open = *(float*)(sp + 0x8A0);
        return *ang == *ang && *open > -180.f && *open < 180.f;
    }
    uintptr_t item = *(uintptr_t*)(m + 0x1048);
    if (!readable(item + 0x38, 16)) return 0;
    uintptr_t v0 = *(uintptr_t*)(item + 0x38), v1 = *(uintptr_t*)(item + 0x40);
    if (v1 <= v0 || (v1 - v0) % 0xC0 || (v1 - v0) / 0xC0 > 64 || !readable(v0, v1 - v0)) return 0;
    int n = (int)((v1 - v0) / 0xC0);
    uintptr_t st = *(uintptr_t*)(m + 0x1070);
    if (!readable(st, (size_t)n * 0x30)) return 0;
    for (int i = 0; i < n; i++) {
        uintptr_t e = v0 + (uintptr_t)i * 0xC0, p = *(uintptr_t*)e; size_t len = *(size_t*)(e + 8); char jn[48];
        if (len == 0 || len >= sizeof jn || !readable(p & ~(uintptr_t)7, len + 8)) continue;
        for (size_t k = 0; k < len; k++) { char c = ((char*)p)[k]; jn[k] = c >= 'A' && c <= 'Z' ? c + 32 : c; } jn[len] = 0;
        if (!contains(jn, "bucket") || contains(jn, "rocker") || contains(jn, "link")) continue;
        *ang = *(float*)(st + (uintptr_t)i * 0x30 + 0x10) * 57.29578f; *open = *(float*)(e + 0x50) * 57.29578f;
        return *ang == *ang && *open > -180.f && *open < 180.f;
    }
    return 0;
}
static void TiltTick(uintptr_t site) {
    if (!g_tilt_on || !site) return;
    uintptr_t c = ml->Controlled(site);
    if (c != g_tc) {
        g_tc = c; g_tc_exc = 0; g_dumping = 0; g_prev_ang = 1e9f; g_last_open = 0;
        if (c) { char nm[64]; nm[0] = 0; if (ml->MachineName(c, nm, sizeof nm) > 0) g_tc_exc = name_listed(nm); }
    }
    if (!readable(site + SITE_COUPLE_WEIGHT, 8)) return;
    float* w = (float*)(site + SITE_COUPLE_WEIGHT);
    if (!near_(w[0], 1.0f) || !(w[1] >= 0.f && w[1] <= 90.f)) {
        ml->Log(MOD, "load tilt: unexpected values at the site (%g, %g): the tilt switch is off", (double)w[0], (double)w[1]);
        g_tilt_on = 0; return;
    }
    if (g_tc_exc) {
        float a, o;
        if (bucket_open_deg(c, &a, &o)) {
            unsigned long long now = GetTickCount64();
            if (g_prev_ang < 1e8f && a < g_prev_ang - 0.05f) g_last_open = now;     // moving toward open
            g_prev_ang = a;
            int recent = g_last_open && now - g_last_open < (unsigned long long)(g_hold_s * 1000.f);
            if (!g_dumping && a < o + g_dump_zone && recent) g_dumping = 1;
            else if (g_dumping && (a > o + g_dump_zone + 5.f || !recent)) g_dumping = 0;
        } else g_dumping = 0;                     // bucket not found: containers keep the game's tilt
    } else g_dumping = 0;
    float want = g_dumping ? g_exc_tilt : g_other_tilt;
    if (w[1] != want) w[1] = want;
    if (g_dumping != g_tilt_last) {
        g_tilt_last = g_dumping;
        ml->Log(MOD, "load tilt %.0f deg (%s)", (double)want, g_dumping ? "excavator bucket opening to dump" : "every container holds its load");
    }
}

static void OnTick(uintptr_t site) {
    if (!g_off) TiltTick(site);
    if (g_off || g_scanning) return;
    unsigned long long now = GetTickCount64();
    if (now >= g_next_check) {                   // records still the dirt? (a new site or reload frees them)
        g_next_check = now + 2000;
        int ok = g_nrec > 0;
        for (int i = 0; i < g_nrec && ok; i++) { MBI m; if (VirtualQuery((void*)g_rec[i], &m, sizeof m) != sizeof m || m.State != 0x1000 || m.Protect != 0x04 || !is_dirt_at(g_rec[i])) ok = 0; }
        if (!ok) { g_nrec = 0; g_scanning = 1; HANDLE t = CreateThread(0, 0, Scan, 0, 0, 0); if (t) CloseHandle(t); else g_scanning = 0; return; }
    }
    if (!g_nrec) return;
    uintptr_t c = ml->Controlled(site);
    int mode = 0;
    if (c) {                                     // the game's excavator ("excavator", "excavator_2") or a Realistic copy of a mod's
        char nm[64]; nm[0] = 0;
        if (ml->MachineName(c, nm, sizeof nm) > 0)
            mode = name_listed(nm);
        if (mode && now >= g_next_tool) { g_next_tool = now + 500; g_planing = has_planing(c); }
        if (mode && g_planing) mode = 2;
        if (mode != g_mode) ml->Log(MOD, "driving \"%s\" (tool \"%s\")", nm, g_tool);
    }
    if (mode != g_mode) {
        const Soil* so = mode == 2 ? &g_plan_soil : mode == 1 ? &g_exc_soil : &g_base_soil;
        Apply(so); g_mode = mode;
        ml->Log(MOD, "%s: dirt cohesion %.2f cut %.0f shear %.2f tensile %.0f", mode == 2 ? "excavator with planing bucket" : mode ? "excavator" : "other machine / on foot",
            (double)so->cohesion, (double)so->cut, (double)so->shear, (double)so->tensile);
    }
}

static int streq(const char* a, const char* b) { if (!a || !b) return 0; while (*a && *a == *b) { a++; b++; } return *a == *b; }
static const MLApi* Bind(void) {
    wchar_t16 p[300]; DWORD n = GetModuleFileNameW(0, p, 260);
    if (!n || n >= 260) return 0;
    while (n && p[n - 1] != '\\' && p[n - 1] != '/') n--;
    const char* tail = "version.dll"; for (int i = 0; tail[i]; i++) p[n++] = tail[i]; p[n] = 0;
    HANDLE h = GetModuleHandleW(p); if (!h) return 0;
    MLGetApiFn get = (MLGetApiFn)GetProcAddress(h, "ModLoaderApi"); if (!get) return 0;
    const MLApi* a = get(ML_API_VERSION); return a ? a : get(1);
}
static void setting(const char* name, float* dst) { char b[32]; if (ml->Setting(MOD, name, b, sizeof b) > 0 && b[0]) { float v = atof_(b); if (v > 0) *dst = v; } }

BOOL WINAPI DllMain(HINSTANCE inst, DWORD why, LPVOID r) {
    if (why != 1) return 1;
    ml = Bind(); if (!ml) return 1;
    if (ml->version < 3 || !(streq(ml->game_id, "6567e33bb70c") || streq(ml->game_id, "9b728dc85f75") || streq(ml->game_id, "5c25db8fe242"))) { ml->Log(MOD, "made for games 9b728dc85f75, 5c25db8fe242 and 6567e33bb70c only: off"); return 1; }
    g_base = (uintptr_t)ml->game;
    { unsigned char* b = (unsigned char*)g_base; uint32_t pe = *(uint32_t*)(b + 0x3c); g_img_lo = g_base; g_img_hi = g_base + *(uint32_t*)(b + pe + 24 + 56); }
    setting("excavator cohesion", &g_exc_soil.cohesion); setting("excavator cut", &g_exc_soil.cut);
    setting("excavator shear friction", &g_exc_soil.shear); setting("excavator tensile", &g_exc_soil.tensile);
    setting("planing cohesion", &g_plan_soil.cohesion); setting("planing cut", &g_plan_soil.cut);
    setting("planing shear friction", &g_plan_soil.shear); setting("planing tensile", &g_plan_soil.tensile);
    setting("other cohesion", &g_base_soil.cohesion); setting("other cut", &g_base_soil.cut);
    setting("other shear friction", &g_base_soil.shear); setting("other tensile", &g_base_soil.tensile);
    { char b[256]; if (ml->Setting(MOD, "excavator names", b, sizeof b) > 0 && b[0]) { int i = 0; for (; b[i] && i < 255; i++) g_names[i] = b[i]; g_names[i] = 0; } }
    ml->Log(MOD, "machines that get the excavator dirt: names containing \"%s\"", g_names);
    g_tilt_on = streq(ml->game_id, "5c25db8fe242");
    { char b[16]; if (ml->Setting(MOD, "excavator load tilt", b, sizeof b) > 0 && b[0]) { float v = atof_(b); if (v >= 0 && v <= 90) g_exc_tilt = v; }
      if (ml->Setting(MOD, "other load tilt", b, sizeof b) > 0 && b[0]) { float v = atof_(b); if (v >= 0 && v <= 90) g_other_tilt = v; }
      if (ml->Setting(MOD, "dump zone degrees", b, sizeof b) > 0 && b[0]) { float v = atof_(b); if (v >= 0 && v <= 180) g_dump_zone = v; }
      if (ml->Setting(MOD, "dump hold seconds", b, sizeof b) > 0 && b[0]) { float v = atof_(b); if (v >= 0.2f && v <= 30) g_hold_s = v; } }
    if (g_tilt_on) ml->Log(MOD, "load tilt: %.0f deg while an excavator bucket is within %.0f deg of fully open, else %.0f deg", (double)g_exc_tilt, (double)g_dump_zone, (double)g_other_tilt);
    ml->Subscribe(MOD, ML_TICK, (void*)&OnTick);
    ml->Log(MOD, "ready: excavator dirt %.2f/%.0f/%.2f/%.0f, everything else %.2f/%.0f/%.2f/%.0f (cohesion/cut/shear/tensile)",
        (double)g_exc_soil.cohesion, (double)g_exc_soil.cut, (double)g_exc_soil.shear, (double)g_exc_soil.tensile,
        (double)g_base_soil.cohesion, (double)g_base_soil.cut, (double)g_base_soil.shear, (double)g_base_soil.tensile);
    return 1;
}
