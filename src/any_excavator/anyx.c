// any_excavator 0.8 (experimental) - part of Realistic Excavator Physics & Soil for Dirt Town (by ignac, MIT licence).
// Code mod for the Dirt Town Mod Loader 2.4+, game build 0.2.0 5c25db8fe242 only (switches itself off on others).
//
// Brings the physics pack to excavators from other mods in the game's own mod format (the MODS button / AppData mods):
// 1. Realistic copies (gen_win.h, gen_core.h): at game start, every excavator mod in %APPDATA%\Dirt Town\<id>\mods gets
//    a copy next to it, "<name> (Realistic)", with the pack's ratios written into its files (arm weights, balance, ram
//    forces, swing, engine, the bucket profile fix). The original is never changed.
// 2. Hydraulics while you drive one: a shared pump (combined moves slow down) and pressure rise (rams take 0.3 s to
//    reach speed), on each ram's speed (joint entry +0x60), which the game reads every step. F7 switches it on/off.
// 3. Swing force x0.39 on the original mods' swing rams (relief, entry +0x64, read every step); the copies have it in
//    their files already.
// Format-2 layout used (5c25): machine+0x1048 -> item; item+0x38/+0x40 = vector of 0xC0-byte joint entries (name
// std::string {ptr +0, len +8}, +0x20 slider byte, +0x60 ram speed rad/s, +0x64 relief); machine+0x1070 -> per-joint
// state, 0x30 each, +0x10 driven position (rad). Measured on 2026-12-11 with a test switch on the CAT 335F: ram speed and
// relief act at once while driving; the item's engine power (+0xEC) does not.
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
void* memset(void* d, int c, size_t n) { unsigned char* p = d; while (n--) *p++ = (unsigned char)c; return d; }
void* memcpy(void* d, const void* s, size_t n) { unsigned char* p = d; const unsigned char* q = s; while (n--) *p++ = *q++; return d; }
int _fltused = 0;

static const MLApi* ml;
static const char* MOD = "any_excavator";
static uintptr_t g_base;

#define GAME_ID     "5c25db8fe242"
#define SLOT3_RVA   0x273050        // excavator class: vtable slot 3

static char g_skip[256] = "";   // names (contains-match, comma separated) to leave alone
static int g_gen_on = 1;
static int g_off;

static int readable(uintptr_t p, size_t n) {
    MBI m; if (p < 0x10000 || (p & 3)) return 0;
    if (VirtualQuery((void*)p, &m, sizeof m) != sizeof m || m.State != 0x1000) return 0;
    if (!(m.Protect & 0x44)) return 0;                     // must be writable (RW / RWX)
    return p + n <= (uintptr_t)m.BaseAddress + m.RegionSize;
}
static int finite_in(float v, float lo, float hi) { return v == v && v >= lo && v <= hi; }

static uintptr_t g_last_mach;

static int is_excavator(uintptr_t m) {
    if (!readable(m, 0x1048)) return 0;
    uintptr_t vt = *(uintptr_t*)m;
    MBI q; if (vt < 0x10000 || VirtualQuery((void*)vt, &q, sizeof q) != sizeof q || q.State != 0x1000) return 0;
    return ((uintptr_t*)vt)[3] == g_base + SLOT3_RVA;
}
static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int contains(const char* s, const char* w, int wn) {
    if (!s) return 0;
    for (; *s; s++) { int i = 0; while (i < wn && s[i] && lower(s[i]) == lower(w[i])) i++; if (i == wn) return 1; }
    return 0;
}
static int skipped(const char* nm) {
    const char* p = g_skip;
    while (*p) {
        while (*p == ' ' || *p == ',') p++;
        const char* a = p; while (*p && *p != ',') p++;
        const char* e = p; while (e > a && e[-1] == ' ') e--;
        if (e > a && contains(nm, a, (int)(e - a))) return 1;
    }
    return 0;
}


#include "gen_win.h"

// ---- excavators in the game's own mod format (format 2: AppData mods, like the Long Reach or a Doosan).
// machine+0x1048 -> item (shared by every machine of that item); item+0x38/+0x40 = vector of 0xC0-byte joint entries:
// name std::string +0, +0x20 slider byte, ram speed +0x60 (rad/s), relief +0x64 (the ram's force / torque limit: the
// joint step game+0x1AB360 puts +-relief into the joint motor every step), ram name +0x68.
// The pack's ratios go on relief: stick x0.5 (stick_force), bucket x0.3 (bucket_force), swing x0.388 (slew_torque).
// The boom keeps its force, like in the pack. Speeds are not changed.
#define F2_ITEM 0x1048
static int str_at(uintptr_t sp, char* out, int n) {           // as arm_cushion 0.5 (checked on the Long Reach)
    if (!readable(sp, 16)) return 0;
    uintptr_t p = *(uintptr_t*)sp; size_t len = *(size_t*)(sp + 8);
    if (len == 0 || len >= (size_t)n || !readable(p & ~(uintptr_t)3, len + 4)) return 0;
    for (size_t i = 0; i < len; i++) { char c = ((char*)p)[i]; if (c < 32 || c > 126) return 0; out[i] = c; }
    out[len] = 0; return 1;
}
static float g_f2_ratio[4] = {1.0f, 1.0f, 1.0f, 0.387745f};    // boom, stick, bucket, swing (0.3: settings; 0.2 used 0.5 / 0.3 and the Doosan could not dig)
static const char* F2N[4] = {"boom", "stick", "bucket", "swing"};
#define MAXI 32
static uintptr_t g_item[MAXI]; static uint32_t g_item_sum[MAXI]; static int g_ni;
static uint32_t relief_sum(uintptr_t v0, int n) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) { uint32_t x = *(uint32_t*)(v0 + (uintptr_t)i * 0xC0 + 0x64); h = (h ^ x) * 16777619u; }
    return h;
}
// ---- 0.6 hydraulics for game's-format excavators (measured with 0.5's test switch on the CAT 335F, 2026-12-11):
// the game reads each ram's speed (joint entry +0x60) and force limit (+0x64) every step; the item's engine power
// (+0xEC) does nothing while it runs. So the pack's pump is rebuilt here on the ram speeds, for the machine you drive:
// - one pump: what each ram asks (its driven joint speed / the speed we let it have) adds up; past "pump share" full
//   rams' worth of oil every ram slows by the same share (boom + stick + swing at once slow down, like the pack's
//   half pump_power on the game's excavator)
// - pressure rise: a ram that starts gets its speed over "pressure rise s" (the pack's rise_s 0.3)
// Steps: 120 per second (the driven positions move 2x the 60-step guess at full lever: 52 vs rate_deg 26 etc.).
// F7: hydraulics on / off (the mod's own speeds), to compare.
#define HZ 120.f
static float g_share = 1.4f, g_rise = 0.3f;
static int g_hyd_on = 1;
static uintptr_t g_t_item, g_t_mach; static int g_t_n, g_t_cnt;
static int g_t_j[24], g_t_k[24]; static float g_t_sp[24], g_t_set[24], g_t_prev[24], g_t_rise[24], g_t_ask[24];
static unsigned g_t_tick; static float g_t_peak_tot;
static void t_restore(void) {
    if (g_t_item && readable(g_t_item + 0x38, 16)) {
        uintptr_t v0 = *(uintptr_t*)(g_t_item + 0x38);
        for (int k = 0; k < g_t_cnt; k++) { float* sp = (float*)(v0 + (uintptr_t)g_t_j[k] * 0xC0 + 0x60); if (*sp == g_t_set[k]) *sp = g_t_sp[k]; g_t_set[k] = g_t_sp[k]; }
    }
}
static void t_take(uintptr_t m, uintptr_t item, uintptr_t v0, int n, const int* kind) {
    if (g_t_item && g_t_item != item) t_restore();
    g_t_item = item; g_t_mach = m; g_t_n = n; g_t_cnt = 0;
    for (int i = 0; i < n && g_t_cnt < 24; i++) if (kind[i] >= 0) {
        float sp = *(float*)(v0 + (uintptr_t)i * 0xC0 + 0x60);
        if (!finite_in(sp, 0.001f, 50.f)) continue;
        g_t_j[g_t_cnt] = i; g_t_k[g_t_cnt] = kind[i]; g_t_sp[g_t_cnt] = sp; g_t_set[g_t_cnt] = sp;
        g_t_prev[g_t_cnt] = 1e9f; g_t_rise[g_t_cnt] = 1.f; g_t_ask[g_t_cnt] = 0; g_t_cnt++;
    }
    ml->Log(MOD, "hydraulics on \"%s\": %d rams, pump share %.2f full rams, pressure rise %.2f s (F7 on/off)", "machine", g_t_cnt, (double)g_share, (double)g_rise);
}
static void t_tick(uintptr_t m) {
    if (!g_t_item || m != g_t_mach) return;
    if (ml->KeyPressed(MOD, "hydraulics key")) {
        g_hyd_on = !g_hyd_on; if (!g_hyd_on) t_restore();
        ml->Toast(g_hyd_on ? "Excavator hydraulics (F7): ON - shared pump, pressure rise" : "Excavator hydraulics (F7): OFF - the mod's own");
        ml->Log(MOD, "hydraulics %s", g_hyd_on ? "on" : "off");
    }
    if (!readable(m + 0x1070, 8) || !readable(g_t_item + 0x38, 16)) return;
    uintptr_t st = *(uintptr_t*)(m + 0x1070), v0 = *(uintptr_t*)(g_t_item + 0x38);
    if (!readable(st, (size_t)g_t_n * 0x30) || !readable(v0, (size_t)g_t_n * 0xC0)) return;
    // what each ram asks: how far its driven position moved this step / how far it could at the speed it had
    float total = 0, swing_ask = 0;
    for (int k = 0; k < g_t_cnt; k++) {
        float a = *(float*)(st + (uintptr_t)g_t_j[k] * 0x30 + 0x10);
        float* sp = (float*)(v0 + (uintptr_t)g_t_j[k] * 0xC0 + 0x60);
        if (*sp != g_t_set[k]) { g_t_sp[k] = *sp; g_t_set[k] = *sp; }       // someone else changed it: new original
        float ask = 0;
        if (a == a && g_t_prev[k] < 1e8f && g_t_set[k] > 1e-5f) { float d = a - g_t_prev[k]; if (d < 0) d = -d; ask = d * HZ / g_t_set[k]; if (ask > 1.f) ask = 1.f; }
        g_t_prev[k] = a;
        g_t_ask[k] = ask;
        if (g_t_k[k] == 3) { if (ask > swing_ask) swing_ask = ask; } else total += ask;   // the slew joints: one swing motor
    }
    total += swing_ask;
    if (total > g_t_peak_tot) g_t_peak_tot = total;
    if (!g_hyd_on) return;
    float share = total > g_share ? g_share / total : 1.f;
    for (int k = 0; k < g_t_cnt; k++) {
        // pressure rise: a ram standing still starts again from 30 % of its speed and gets the rest over g_rise seconds
        if (g_t_ask[k] < 0.02f) g_t_rise[k] = 0.3f;
        else { g_t_rise[k] += (1.f - g_t_rise[k]) * (1.f / HZ) / (g_rise > 0.01f ? g_rise : 0.01f); if (g_t_rise[k] > 1.f) g_t_rise[k] = 1.f; }
        float w = g_t_sp[k] * share * g_t_rise[k];
        if (w < g_t_sp[k] * 0.05f) w = g_t_sp[k] * 0.05f;
        *(float*)(v0 + (uintptr_t)g_t_j[k] * 0xC0 + 0x60) = w; g_t_set[k] = w;
    }
    if (++g_t_tick % 240 == 0 && g_t_peak_tot > 0.05f) {
        ml->Log(MOD, "last 2 s: most oil asked %.2f full rams (pump gives %.2f): rams ran at %.0f %% at worst", (double)g_t_peak_tot, (double)g_share,
            (double)(g_t_peak_tot > g_share ? g_share / g_t_peak_tot * 100.f : 100.f));
        g_t_peak_tot = 0;
    }
}
static void f2_check(uintptr_t m, const char* nm) {
    if (!readable(m + F2_ITEM, 8)) return;
    uintptr_t item = *(uintptr_t*)(m + F2_ITEM);
    if (!readable(item + 0x38, 16)) return;
    uintptr_t v0 = *(uintptr_t*)(item + 0x38), v1 = *(uintptr_t*)(item + 0x40);
    if (v1 <= v0 || (v1 - v0) % 0xC0 || (v1 - v0) / 0xC0 > 64 || !readable(v0, v1 - v0)) return;
    int n = (int)((v1 - v0) / 0xC0);
    int done = 0;
    for (int i = 0; i < g_ni; i++) if (g_item[i] == item) {
        if (g_item_sum[i] == relief_sum(v0, n)) { done = 1; break; }   // forces done, and not replaced since
        g_item[i] = g_item[--g_ni]; g_item_sum[i] = g_item_sum[g_ni]; break;
    }
    int kind[64], have[4] = {0, 0, 0, 0};
    for (int i = 0; i < n; i++) {
        uintptr_t e = v0 + (uintptr_t)i * 0xC0; char jn[48];
        if (!str_at(e, jn, sizeof jn)) return;                 // not a format-2 machine
        kind[i] = -1;
        if (*(uint8_t*)(e + 0x20)) continue;                   // sliders: left alone
        if (contains(jn, "boom", 4)) kind[i] = 0;
        else if (contains(jn, "stick", 5) || contains(jn, "dipper", 6) || (contains(jn, "arm", 3) && !contains(jn, "swarm", 5))) kind[i] = 1;
        else if (contains(jn, "bucket", 6)) kind[i] = 2;
        else if (contains(jn, "slew", 4) || contains(jn, "swing", 5)) kind[i] = 3;
        if (kind[i] >= 0) have[kind[i]] = 1;
    }
    if (!have[0] || !have[1] || !have[2]) return;              // not an excavator arm
    if (done) { if (!skipped(nm)) { if (item == g_t_item) g_t_mach = m; else t_take(m, item, v0, n, kind); } return; }
    if (contains(nm, "realistic", 9)) { ml->Log(MOD, "\"%s\": a realistic copy (the pack's values are in its files): shared pump only", nm); t_take(m, item, v0, n, kind); goto remember; }
    if (skipped(nm)) { ml->Log(MOD, "\"%s\" (game's mod format): in \"leave alone\", left as it is", nm); goto remember; }
    for (int i = 0; i < n; i++) if (kind[i] >= 0) {
        float rl = *(float*)(v0 + (uintptr_t)i * 0xC0 + 0x64);
        if (!finite_in(rl, 1.f, 1e9f)) { ml->Log(MOD, "\"%s\": joint %d relief %g does not look right: left alone", nm, i, (double)rl); goto remember; }
    }
    for (int i = 0; i < n; i++) if (kind[i] >= 0 && g_f2_ratio[kind[i]] != 1.0f) {
        uintptr_t e = v0 + (uintptr_t)i * 0xC0; char jn[48]; str_at(e, jn, sizeof jn);
        float* rp = (float*)(e + 0x64); float o = *rp; *rp = o * g_f2_ratio[kind[i]];
        ml->Log(MOD, "\"%s\" (game's mod format): %s joint \"%s\" relief %.0f -> %.0f", nm, F2N[kind[i]], jn, (double)o, (double)*rp);
    }
    t_take(m, item, v0, n, kind);
remember:
    if (g_ni < MAXI) { g_item[g_ni] = item; g_item_sum[g_ni] = relief_sum(v0, n); g_ni++; }
}

static void OnTick(uintptr_t site) {
    if (g_off) return;
    uintptr_t m = ml->Controlled(site);
    if (m && m == g_t_mach) t_tick(m);
    else if (g_t_item) { static uintptr_t restored_for; if (restored_for != g_t_mach) { t_restore(); restored_for = g_t_mach; } }
    if (!m || m == g_last_mach) return;                   // only when you get into a machine
    g_last_mach = m;
    char nm[64]; nm[0] = 0; ml->MachineName(m, nm, sizeof nm);
    if (is_excavator(m)) return;                          // the game's own excavator: the physics pack does it
    f2_check(m, nm);
}

static void set_f(const char* key, float* dst, float lo, float hi) {
    char b[32]; if (ml->Setting(MOD, key, b, sizeof b) <= 0 || !b[0]) return;
    float v = 0, fr = 1; const char* p = b; while (*p == ' ') p++;
    while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
    if (*p == '.' || *p == ',') { p++; while (*p >= '0' && *p <= '9') { fr /= 10; v += (*p++ - '0') * fr; } }
    if (v >= lo && v <= hi) *dst = v;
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

BOOL WINAPI DllMain(HINSTANCE inst, DWORD why, LPVOID r) {
    if (why != 1) return 1;
    ml = Bind(); if (!ml) return 1;
    if (ml->version < 3) return 1;
    if (!streq(ml->game_id, GAME_ID)) { ml->Log(MOD, "made for game %s only, this is %s: off", GAME_ID, ml->game_id ? ml->game_id : "?"); return 1; }
    g_base = (uintptr_t)ml->game;
    ml->Setting(MOD, "leave alone", g_skip, sizeof g_skip);
    { const char* k[4] = {"boom force", "stick force", "bucket force", "swing force"};
      for (int i = 0; i < 4; i++) set_f(k[i], &g_f2_ratio[i], 0.05f, 3.f); }
    set_f("pump share", &g_share, 0.5f, 5.f);
    set_f("pressure rise s", &g_rise, 0.f, 2.f);
    { char b[16]; if (ml->Setting(MOD, "realistic copies", b, sizeof b) > 0 && (b[0] == 'f' || b[0] == 'F' || b[0] == '0')) g_gen_on = 0; }
    if (g_gen_on) {
        static const GenRatios R = {2400.0 / 1330, 1300.0 / 885, 1.22 / 1.5066, 0.5, 0.3, 145000.0 / 373957.5, 0.5, 1.5, 1};
        gen_all(&R);
    } else ml->Log(MOD, "realistic copies: off (setting)");
    ml->Subscribe(MOD, ML_TICK, (void*)&OnTick);
    ml->Log(MOD, "ready on %s: game's-format excavators: boom x%.2f stick x%.2f bucket x%.2f swing x%.2f, pump share %.2f, pressure rise %.2f s%s%s", GAME_ID,
        (double)g_f2_ratio[0], (double)g_f2_ratio[1], (double)g_f2_ratio[2], (double)g_f2_ratio[3], (double)g_share, (double)g_rise, g_skip[0] ? "; leave alone: " : "", g_skip);
    return 1;
}
