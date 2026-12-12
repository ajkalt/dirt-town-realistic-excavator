// Realistic copies on disk (Windows side). At game start (DllMain, before the game reads its mods folder) every mod in
// %APPDATA%\Dirt Town\<id>\mods\ that is in the game's own format and has an excavator item gets a copy next to it:
// <folder>_realistic, with mod / item ids + "_realistic", names + " (Realistic)", and the physics pack's ratios in its
// excavator item files (gen_core.h). Everything else in the folder is copied as it is. The original is never written.
// A copy is made again only when its source files or the ratios change (stamp file _realistic_source.txt).
#include "gen_core.h"

typedef struct { DWORD lo, hi; } FT;
typedef struct { DWORD attr; FT c, a, w; DWORD szh, szl, r0, r1; wchar_t16 name[260]; wchar_t16 alt[14]; } FINDW;
typedef struct { DWORD attr; FT c, a, w; DWORD szh, szl; } FATTR;
__declspec(dllimport) DWORD WINAPI GetEnvironmentVariableW(const wchar_t16*, wchar_t16*, DWORD);
__declspec(dllimport) HANDLE WINAPI FindFirstFileW(const wchar_t16*, FINDW*);
__declspec(dllimport) BOOL WINAPI FindNextFileW(HANDLE, FINDW*);
__declspec(dllimport) BOOL WINAPI FindClose(HANDLE);
__declspec(dllimport) BOOL WINAPI CreateDirectoryW(const wchar_t16*, void*);
__declspec(dllimport) BOOL WINAPI CopyFileW(const wchar_t16*, const wchar_t16*, BOOL);
__declspec(dllimport) HANDLE WINAPI CreateFileW(const wchar_t16*, DWORD, DWORD, void*, DWORD, DWORD, HANDLE);
__declspec(dllimport) BOOL WINAPI ReadFile(HANDLE, void*, DWORD, DWORD*, void*);
__declspec(dllimport) BOOL WINAPI WriteFile(HANDLE, const void*, DWORD, DWORD*, void*);
__declspec(dllimport) BOOL WINAPI CloseHandle(HANDLE);
__declspec(dllimport) BOOL WINAPI GetFileAttributesExW(const wchar_t16*, int, FATTR*);
__declspec(dllimport) void* WINAPI VirtualAlloc(void*, size_t, DWORD, DWORD);
__declspec(dllimport) BOOL WINAPI VirtualFree(void*, size_t, DWORD);
#define INVALID_H ((HANDLE)(intptr_t)-1)
#define WP 300

static int w_len(const wchar_t16* s) { int n = 0; while (s[n]) n++; return n; }
static void w_cat(wchar_t16* d, const wchar_t16* s) { int n = w_len(d); while (*s && n < WP - 1) d[n++] = *s++; d[n] = 0; }
static void w_cata(wchar_t16* d, const char* s) { int n = w_len(d); while (*s && n < WP - 1) d[n++] = (wchar_t16)(unsigned char)*s++; d[n] = 0; }
static void w_cpy(wchar_t16* d, const wchar_t16* s) { d[0] = 0; w_cat(d, s); }
static int w_ends(const wchar_t16* s, const char* e) { int n = w_len(s), m = 0; while (e[m]) m++; if (n < m) return 0; for (int i = 0; i < m; i++) if (g_lc(s[n - m + i]) != e[i]) return 0; return 1; }
static void w_toa(const wchar_t16* s, char* o, int n) { int i = 0; for (; s[i] && i < n - 1; i++) o[i] = s[i] < 128 ? (char)s[i] : '?'; o[i] = 0; }

static char* read_all(const wchar_t16* p, int* n) {
    HANDLE h = CreateFileW(p, 0x80000000, 1, 0, 3, 0x80, 0); if (h == INVALID_H) return 0;
    FATTR fa; if (!GetFileAttributesExW(p, 0, &fa) || fa.szh || fa.szl > 16u * 1024 * 1024) { CloseHandle(h); return 0; }
    char* b = (char*)VirtualAlloc(0, fa.szl + 1, 0x3000, 4); if (!b) { CloseHandle(h); return 0; }
    DWORD got = 0; BOOL ok = ReadFile(h, b, fa.szl, &got, 0); CloseHandle(h);
    if (!ok || got != fa.szl) { VirtualFree(b, 0, 0x8000); return 0; }
    b[got] = 0; *n = (int)got; return b;
}
static int write_all(const wchar_t16* p, const char* b, int n) {
    HANDLE h = CreateFileW(p, 0x40000000, 0, 0, 2, 0x80, 0); if (h == INVALID_H) return 0;
    DWORD put = 0; BOOL ok = WriteFile(h, b, (DWORD)n, &put, 0); CloseHandle(h);
    return ok && put == (DWORD)n;
}

// the stamp: generator version, ratios, and every source file's size + time
typedef struct { char* p; int n, cap; } SB;
static void sb_a(SB* s, const char* t) { while (*t && s->n < s->cap - 1) s->p[s->n++] = *t++; s->p[s->n] = 0; }
static void sb_u(SB* s, unsigned long long v) { char b[24]; int n = 0; do { b[n++] = (char)('0' + v % 10); v /= 10; } while (v); while (n) { char c[2] = {b[--n], 0}; sb_a(s, c); } }
typedef struct { wchar_t16 pat[WP], a[WP], b[WP]; FINDW f; } Frame;
static Frame* fr_new(void) { return (Frame*)VirtualAlloc(0, sizeof(Frame), 0x3000, 4); }
static void fr_del(Frame* x) { VirtualFree(x, 0, 0x8000); }
static void stamp_dir(SB* s, const wchar_t16* dir, int depth) {
    Frame* F = fr_new(); if (!F) return;
    wchar_t16* pat = F->pat; w_cpy(pat, dir); w_cata(pat, "\\*");
    FINDW* fp = &F->f; HANDLE h = FindFirstFileW(pat, fp); if (h == INVALID_H) { fr_del(F); return; }
    #define f (*fp)
    do {
        if (f.name[0] == '.' && (!f.name[1] || (f.name[1] == '.' && !f.name[2]))) continue;
        char a[200]; w_toa(f.name, a, sizeof a);
        if (f.attr & 0x10) { if (depth < 3) { wchar_t16* sub = F->a; w_cpy(sub, dir); w_cata(sub, "\\"); w_cat(sub, f.name); sb_a(s, a); sb_a(s, "/\n"); stamp_dir(s, sub, depth + 1); } continue; }
        sb_a(s, a); sb_a(s, " "); sb_u(s, ((unsigned long long)f.szh << 32) | f.szl); sb_a(s, " "); sb_u(s, ((unsigned long long)f.w.hi << 32) | f.w.lo); sb_a(s, "\n");
    } while (FindNextFileW(h, fp));
    #undef f
    FindClose(h); fr_del(F);
}

static int g_gen_made, g_gen_kept, g_gen_items;
static const GenRatios* g_genR;
static char g_genlog[700]; static int g_genlog_n;
static void gen_log(void* ctx, const char* what, double a, double b) {
    (void)ctx;
    Out o = {g_genlog + g_genlog_n, 0, (int)sizeof g_genlog - g_genlog_n - 1, 0};
    o_str(&o, what); o_str(&o, " "); g_fmt(&o, a, 4); o_str(&o, "->"); g_fmt(&o, b, 1); o_str(&o, ", ");
    g_genlog_n += o.n; g_genlog[g_genlog_n] = 0;
}

// rewrite the first top-level `key = "..."` (before any [table]) : id -> id + "_realistic", name -> name + " (Realistic)"
// and, in mod.toml, every `id = "..."` line (the mod's and its items')
static void rename_text(const char* in, int n, Out* o, int all_ids) {
    int top = 1, name_done = 0;
    for (int ls = 0; ls < n;) {
        int le = ls; while (le < n && in[le] != '\n') le++;
        const char* l = in + ls; int ln = le - ls; int t = 0; while (t < ln && is_sp(l[t])) t++;
        if (t < ln && l[t] == '[') top = 0;
        int done = 0;
        int is_id = ln - t > 4 && l[t] == 'i' && l[t + 1] == 'd' && (is_sp(l[t + 2]) || l[t + 2] == '=');
        int is_name = ln - t > 6 && l[t] == 'n' && l[t + 1] == 'a' && l[t + 2] == 'm' && l[t + 3] == 'e' && (is_sp(l[t + 4]) || l[t + 4] == '=');
        if ((is_id && (all_ids || top)) || (is_name && top && !name_done)) {
            int q1 = t; while (q1 < ln && l[q1] != '"') q1++;
            int q2 = q1 + 1; while (q2 < ln && l[q2] != '"') q2++;
            if (q1 < ln && q2 < ln) {
                o_put(o, l, q2); o_str(o, is_id ? "_realistic" : " (Realistic)"); o_put(o, l + q2, ln - q2);
                done = 1; if (is_name) name_done = 1;
            }
        }
        if (!done) o_put(o, l, ln);
        if (le < n) o_put(o, "\n", 1);
        ls = le < n ? le + 1 : le;
    }
}

static void copy_dir(const wchar_t16* from, const wchar_t16* to, int depth) {
    CreateDirectoryW(to, 0);
    Frame* F = fr_new(); if (!F) return;
    wchar_t16* pat = F->pat; w_cpy(pat, from); w_cata(pat, "\\*");
    FINDW* fp = &F->f; HANDLE h = FindFirstFileW(pat, fp); if (h == INVALID_H) { fr_del(F); return; }
    #define f (*fp)
    do {
        if (f.name[0] == '.' && (!f.name[1] || (f.name[1] == '.' && !f.name[2]))) continue;
        wchar_t16* a = F->a; wchar_t16* b = F->b; w_cpy(a, from); w_cata(a, "\\"); w_cat(a, f.name); w_cpy(b, to); w_cata(b, "\\"); w_cat(b, f.name);
        if (f.attr & 0x10) { if (depth < 3) copy_dir(a, b, depth + 1); continue; }
        CopyFileW(a, b, 0);
    } while (FindNextFileW(h, fp));
    #undef f
    FindClose(h); fr_del(F);
}

// one mod folder
static wchar_t16 src[WP], dst[WP], p[WP];
static void gen_mod(const wchar_t16* mods, const wchar_t16* folder) {
    w_cpy(src, mods); w_cata(src, "\\"); w_cat(src, folder);
    w_cpy(p, src); w_cata(p, "\\mod.toml");
    int n = 0; char* mt = read_all(p, &n); if (!mt) return;
    char fa[120]; w_toa(folder, fa, sizeof fa);
    if (!g_has(mt, n, "format = 2") && !g_has(mt, n, "format=2")) { VirtualFree(mt, 0, 0x8000); return; }
    // item files
    const char* files[32]; int fl[32], nf = 0;
    for (int i = 0; i < n && nf < 32; i++) {
        if (i && mt[i - 1] != '\n') continue;
        int t = i; while (t < n && is_sp(mt[t])) t++;
        if (n - t < 6 || mt[t] != 'f' || mt[t + 1] != 'i' || mt[t + 2] != 'l' || mt[t + 3] != 'e') continue;
        int q1 = t; while (q1 < n && mt[q1] != '"' && mt[q1] != '\n') q1++;
        if (q1 >= n || mt[q1] != '"') continue;
        int q2 = q1 + 1; while (q2 < n && mt[q2] != '"' && mt[q2] != '\n') q2++;
        if (q2 >= n || mt[q2] != '"' || q2 - q1 - 1 > 100) continue;
        files[nf] = mt + q1 + 1; fl[nf] = q2 - q1 - 1; nf++;
    }
    // any excavator?
    int exc[32], any = 0;
    for (int k = 0; k < nf; k++) {
        w_cpy(p, src); w_cata(p, "\\"); { char fn[110]; for (int i = 0; i < fl[k]; i++) fn[i] = files[k][i]; fn[fl[k]] = 0; w_cata(p, fn); }
        int in_n = 0; char* it = read_all(p, &in_n); exc[k] = 0;
        if (it) { exc[k] = gen_is_excavator(it, in_n); VirtualFree(it, 0, 0x8000); }
        any |= exc[k];
    }
    if (!any) { VirtualFree(mt, 0, 0x8000); return; }
    // stamp
    SB sb; sb.cap = 64 * 1024; sb.n = 0; sb.p = (char*)VirtualAlloc(0, sb.cap, 0x3000, 4); if (!sb.p) { VirtualFree(mt, 0, 0x8000); return; }
    sb.p[0] = 0;
    sb_a(&sb, "Realistic copy made by \"Realistic Excavator Physics - any excavator\" from the folder next to it. Do not edit: it is made again when that mod changes.\ngenerator 1\n");
    { Out o = {sb.p + sb.n, 0, sb.cap - sb.n - 1, 0}; const double* r = &g_genR->boom_mass;
      for (int i = 0; i < 8; i++) { g_fmt(&o, r[i], 5); o_str(&o, " "); } g_fmt(&o, g_genR->profile_fix, 0); o_str(&o, "\n"); sb.n += o.n; sb.p[sb.n] = 0; }
    stamp_dir(&sb, src, 0);
    w_cpy(dst, src); w_cata(dst, "_realistic");
    w_cpy(p, dst); w_cata(p, "\\_realistic_source.txt");
    { int on = 0; char* old = read_all(p, &on);
      int same = old && on == sb.n; for (int i = 0; same && i < on; i++) if (old[i] != sb.p[i]) same = 0;
      if (old) VirtualFree(old, 0, 0x8000);
      if (same) { g_gen_kept++; ml->Log(MOD, "realistic copy of %s: up to date", fa); VirtualFree(sb.p, 0, 0x8000); VirtualFree(mt, 0, 0x8000); return; } }
    // make it
    copy_dir(src, dst, 0);
    int cap = n * 2 + 4096; char* ob = (char*)VirtualAlloc(0, cap, 0x3000, 4);
    if (ob) { Out o = {ob, 0, cap, 0}; rename_text(mt, n, &o, 1); w_cpy(p, dst); w_cata(p, "\\mod.toml"); if (!o.over) write_all(p, ob, o.n); VirtualFree(ob, 0, 0x8000); }
    for (int k = 0; k < nf; k++) {
        char fn[110]; for (int i = 0; i < fl[k]; i++) fn[i] = files[k][i]; fn[fl[k]] = 0;
        w_cpy(p, src); w_cata(p, "\\"); w_cata(p, fn);
        int in_n = 0; char* it = read_all(p, &in_n); if (!it) continue;
        int c2 = in_n * 2 + 8192; char* b1 = (char*)VirtualAlloc(0, c2, 0x3000, 4); char* b2 = (char*)VirtualAlloc(0, c2, 0x3000, 4);
        if (b1 && b2) {
            Out o1 = {b1, 0, c2, 0}; rename_text(it, in_n, &o1, 0);
            const char* body = b1; int bn = o1.n; int ch = 0;
            Out o2 = {b2, 0, c2, 0};
            g_genlog_n = 0; g_genlog[0] = 0;
            if (exc[k] && !o1.over) { ch = gen_translate(b1, o1.n, &o2, g_genR, gen_log, 0); if (ch >= 0) { body = b2; bn = o2.n; } }
            w_cpy(p, dst); w_cata(p, "\\"); w_cata(p, fn);
            if (!o1.over) write_all(p, body, bn);
            if (exc[k]) { g_gen_items++; ml->Log(MOD, "realistic copy of %s / %s: %d changes: %s", fa, fn, ch, g_genlog); }
        }
        if (b1) VirtualFree(b1, 0, 0x8000); if (b2) VirtualFree(b2, 0, 0x8000);
        VirtualFree(it, 0, 0x8000);
    }
    w_cpy(p, dst); w_cata(p, "\\_realistic_source.txt"); write_all(p, sb.p, sb.n);
    g_gen_made++;
    VirtualFree(sb.p, 0, 0x8000); VirtualFree(mt, 0, 0x8000);
}

// %APPDATA%\Dirt Town\*\mods\*
static wchar_t16 base[WP], pat0[WP], mods0[WP], p20[WP], list0[64][100]; static FINDW f0, g0;
static void gen_all(const GenRatios* R) {
    g_genR = R; DWORD n = GetEnvironmentVariableW((const wchar_t16*)L"APPDATA", base, 400);
    if (!n || n >= 400) { ml->Log(MOD, "realistic copies: APPDATA not found"); return; }
    w_cata(base, "\\Dirt Town");
    wchar_t16* pat = pat0; w_cpy(pat, base); w_cata(pat, "\\*");
    #define f f0
    HANDLE h = FindFirstFileW(pat, &f); if (h == INVALID_H) { ml->Log(MOD, "realistic copies: no Dirt Town folder in APPDATA"); return; }
    do {
        if (!(f.attr & 0x10) || f.name[0] == '.') continue;
        wchar_t16* mods = mods0; w_cpy(mods, base); w_cata(mods, "\\"); w_cat(mods, f.name); w_cata(mods, "\\mods");
        wchar_t16* p2 = p20; w_cpy(p2, mods); w_cata(p2, "\\*");
        #define g g0
        #define list list0
        HANDLE h2 = FindFirstFileW(p2, &g); if (h2 == INVALID_H) continue;
        int nl = 0;   // folders first into a list (we add folders while walking)
        do {
            if (!(g.attr & 0x10) || g.name[0] == '.' || w_ends(g.name, "_realistic") || w_len(g.name) > 80) continue;
            if (nl < 64) { w_cpy(list[nl], g.name); nl++; }
        } while (FindNextFileW(h2, &g));
        FindClose(h2);
        for (int i = 0; i < nl; i++) gen_mod(mods, list[i]);
    } while (FindNextFileW(h, &f));
    FindClose(h);
    #undef f
    #undef g
    #undef list
    ml->Log(MOD, "realistic copies: %d made, %d up to date (%d excavator items)", g_gen_made, g_gen_kept, g_gen_items);
}
