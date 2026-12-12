// Realistic copies: text translation of a game's-format (format 2) excavator item file with the physics pack's ratios.
// Pure text in -> text out, no OS calls (tested on Linux against the CAT 335F, Doosan DX225 and Long Reach files).
// Only lines whose key is at the start of a line inside a [[body]] / [[ram]] / [[engine]] table are changed; arrays
// that run over several lines (shape = [ ... ]) are copied as they are except the bucket profile point.
#pragma once

typedef struct {
    double boom_mass, stick_mass, house_com_z;      // 2400/1330, 1300/885, 1.22/1.5066
    double stick_force, bucket_force, swing_force;  // 0.5, 0.3, 145000/373957.5
    double engine_power, load_rpm;                  // 0.5, 1.5
    int profile_fix;                                // [0.48, 1.4017] -> [0.3355, 1.4017] (B39), 1 = on
} GenRatios;

typedef struct { char* p; int n, cap; int over; } Out;
static void o_put(Out* o, const char* s, int n) { for (int i = 0; i < n; i++) { if (o->n < o->cap) o->p[o->n++] = s[i]; else o->over = 1; } }
static void o_str(Out* o, const char* s) { while (*s) o_put(o, s++, 1); }

static int g_lc(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int g_has(const char* s, int n, const char* w) {
    for (int i = 0; i < n; i++) { int k = 0; while (w[k] && i + k < n && g_lc(s[i + k]) == w[k]) k++; if (!w[k]) return 1; }
    return 0;
}
static int is_sp(char c) { return c == ' ' || c == '\t'; }

// number text <-> double
static int g_num(const char* s, int n, int* used, double* v) {
    int i = 0; double x = 0, f = 1; int neg = 0, dig = 0;
    while (i < n && is_sp(s[i])) i++;
    if (i < n && (s[i] == '-' || s[i] == '+')) { neg = s[i] == '-'; i++; }
    while (i < n && s[i] >= '0' && s[i] <= '9') { x = x * 10 + (s[i] - '0'); i++; dig = 1; }
    if (i < n && s[i] == '_') return 0;
    if (i < n && s[i] == '.') { i++; while (i < n && s[i] >= '0' && s[i] <= '9') { f /= 10; x += (s[i] - '0') * f; i++; dig = 1; } }
    if (i < n && (s[i] == 'e' || s[i] == 'E')) return 0;   // not used in these files; leave such lines alone
    if (!dig) return 0;
    *v = neg ? -x : x; *used = i; return 1;
}
static void g_fmt(Out* o, double v, int dec) {
    if (v < 0) { o_put(o, "-", 1); v = -v; }
    double m = 1; for (int i = 0; i < dec; i++) m *= 10;
    unsigned long long t = (unsigned long long)(v * m + 0.5);
    unsigned long long ip = t / (unsigned long long)m, fp = t % (unsigned long long)m;
    char b[32]; int n = 0; do { b[n++] = (char)('0' + ip % 10); ip /= 10; } while (ip);
    while (n) o_put(o, &b[--n], 1);
    if (dec && fp) {
        char d[20]; for (int i = dec - 1; i >= 0; i--) { d[i] = (char)('0' + fp % 10); fp /= 10; }
        int e = dec; while (e > 0 && d[e - 1] == '0') e--;
        o_put(o, ".", 1); o_put(o, d, e);
    }
}

// kinds
enum { K_NONE, K_BOOM, K_STICK, K_BUCKET, K_SWING, K_HOUSE };
static int body_kind(const char* nm, int n) {
    if (g_has(nm, n, "boom")) return K_BOOM;
    if (g_has(nm, n, "stick") || g_has(nm, n, "dipper") || (g_has(nm, n, "arm") && !g_has(nm, n, "swarm"))) return K_STICK;
    if (g_has(nm, n, "bucket") || g_has(nm, n, "coupler")) return K_BUCKET;
    if (g_has(nm, n, "house") || g_has(nm, n, "upper") || g_has(nm, n, "turret")) return K_HOUSE;
    return K_NONE;
}
static int joint_kind(const char* nm, int n) {
    if (g_has(nm, n, "rocker") || g_has(nm, n, "link") || g_has(nm, n, "thumb") || g_has(nm, n, "tilt")) return K_NONE;
    if (g_has(nm, n, "slew") || g_has(nm, n, "swing")) return K_SWING;
    int k = body_kind(nm, n); return k == K_HOUSE ? K_NONE : k;
}

// value of a quoted string key in a block: key = "..."
static int blk_str(const char* b, int n, const char* key, const char** v, int* vn) {
    int kl = 0; while (key[kl]) kl++;
    for (int i = 0; i < n; i++) {
        if (i && b[i - 1] != '\n') continue;
        int j = i; while (j < n && is_sp(b[j])) j++;
        if (j + kl > n) continue;
        int k = 0; while (k < kl && b[j + k] == key[k]) k++;
        if (k < kl) continue;
        j += kl; while (j < n && is_sp(b[j])) j++;
        if (j >= n || b[j] != '=') continue;
        j++; while (j < n && is_sp(b[j])) j++;
        if (j >= n || b[j] != '"') continue;
        int s = ++j; while (j < n && b[j] != '"' && b[j] != '\n') j++;
        *v = b + s; *vn = j - s; return 1;
    }
    return 0;
}

typedef void (*GenLog)(void* ctx, const char* what, double from, double to);

// rewrite one line "key = number" (scale) ; returns 1 if done
static int line_scale(Out* o, const char* l, int n, const char* key, double r, GenLog lg, void* ctx, const char* what) {
    int kl = 0; while (key[kl]) kl++;
    int j = 0; while (j < n && is_sp(l[j])) j++;
    if (j + kl > n) return 0;
    for (int k = 0; k < kl; k++) if (l[j + k] != key[k]) return 0;
    int e = j + kl; while (e < n && is_sp(l[e])) e++;
    if (e >= n || l[e] != '=') return 0;
    e++;
    double v; int used;
    if (!g_num(l + e, n - e, &used, &v)) return 0;
    double w = v * r;
    o_put(o, l, e); o_put(o, " ", 1); g_fmt(o, w, (w > 1000 || w < -1000) ? 1 : 4);
    o_put(o, l + e + used, n - e - used);
    if (lg) lg(ctx, what, v, w);
    return 1;
}
// center_of_mass = [x, y, z] : scale z
static int line_com(Out* o, const char* l, int n, double r, GenLog lg, void* ctx) {
    const char* key = "center_of_mass"; int kl = 14;
    int j = 0; while (j < n && is_sp(l[j])) j++;
    if (j + kl > n) return 0;
    for (int k = 0; k < kl; k++) if (l[j + k] != key[k]) return 0;
    int e = j + kl; while (e < n && is_sp(l[e])) e++;
    if (e >= n || l[e] != '=') return 0;
    while (e < n && l[e] != '[') e++;
    if (e >= n) return 0;
    double c[3]; int p = e + 1, at[3], len[3];
    for (int i = 0; i < 3; i++) {
        int used; while (p < n && (is_sp(l[p]) || l[p] == ',')) p++;
        if (!g_num(l + p, n - p, &used, &c[i])) return 0;
        at[i] = p; len[i] = used; p += used;
    }
    if (c[2] >= 0) return 0;                                 // only a counterweight behind the slew centre is moved
    double w = c[2] * r;
    o_put(o, l, at[2]); g_fmt(o, w, 4); o_put(o, l + at[2] + len[2], n - at[2] - len[2]);
    if (lg) lg(ctx, "house centre of mass z", c[2], w);
    return 1;
}
// governor = { ..., load_rpm = N, ... } on one line
static int line_loadrpm(Out* o, const char* l, int n, double r, GenLog lg, void* ctx) {
    const char* key = "load_rpm"; int kl = 8;
    for (int i = 0; i + kl < n; i++) {
        int k = 0; while (k < kl && l[i + k] == key[k]) k++;
        if (k < kl || (i && (l[i - 1] != ' ' && l[i - 1] != '{' && l[i - 1] != ','))) continue;
        int e = i + kl; while (e < n && is_sp(l[e])) e++;
        if (e >= n || l[e] != '=') continue;
        e++;
        double v; int used; if (!g_num(l + e, n - e, &used, &v)) return 0;
        o_put(o, l, e); o_put(o, " ", 1); g_fmt(o, v * r, 1); o_put(o, l + e + used, n - e - used);
        if (lg) lg(ctx, "engine load_rpm", v, v * r);
        return 1;
    }
    return 0;
}
// bucket profile: the pair [0.48, 1.4017] (the game's bucket, written [b, a] in this format) -> [0.3355, 1.4017]
static int line_profile(Out* o, const char* l, int n, GenLog lg, void* ctx) {
    if (!g_has(l, n, "profile")) return 0;
    for (int i = 0; i < n; i++) {
        if (l[i] != '[') continue;
        double a, b; int u1, u2, p = i + 1;
        if (!g_num(l + p, n - p, &u1, &a)) continue;
        int q = p + u1; while (q < n && is_sp(l[q])) q++;
        if (q >= n || l[q] != ',') continue;
        q++;
        if (!g_num(l + q, n - q, &u2, &b)) continue;
        if (a > 0.477 && a < 0.483 && b > 1.399 && b < 1.404) {
            int s = p; while (is_sp(l[s])) s++;
            o_put(o, l, s); o_str(o, "0.3355"); o_put(o, l + p + u1, n - p - u1);
            if (lg) lg(ctx, "bucket profile point", a, 0.3355);
            return 1;
        }
    }
    return 0;
}

// translate one item file. returns the number of changes, -1 when the output did not fit.
static int gen_translate(const char* in, int n, Out* o, const GenRatios* R, GenLog lg, void* ctx) {
    int changes = 0, i = 0;
    while (i < n) {
        // a block: from a line starting with '[' to the next such line (or the end)
        int s = i, e = i;
        int first = 1;
        while (e < n) {
            int ls = e; int le = e; while (le < n && in[le] != '\n') le++;
            int t = ls; while (t < le && is_sp(in[t])) t++;
            if (!first && t < le && in[t] == '[' && (ls == 0 || 1)) {
                // a header only if the previous line is not inside an open multi-line array: headers have "[[" or "[x"
                // and multi-line arrays' lines start with "{" or "[" followed by a digit/'-'. Check: header = "[[" or "[a-z"
                char c2 = t + 1 < le ? in[t + 1] : 0;
                if (c2 == '[' || (c2 >= 'a' && c2 <= 'z')) break;
            }
            first = 0;
            e = le < n ? le + 1 : le;
        }
        // kind of block
        int ht = s; while (ht < e && is_sp(in[ht])) ht++;
        int is_body = 0, is_ram = 0, is_engine = 0;
        if (e - ht > 8 && in[ht] == '[' && in[ht + 1] == '[') {
            const char* h = in + ht + 2;
            is_body = (h[0] == 'b' && h[1] == 'o' && h[2] == 'd' && h[3] == 'y' && h[4] == ']');
            is_ram = (h[0] == 'r' && h[1] == 'a' && h[2] == 'm' && h[3] == ']');
            is_engine = (h[0] == 'e' && h[1] == 'n' && h[2] == 'g' && h[3] == 'i' && h[4] == 'n' && h[5] == 'e' && h[6] == ']');
        }
        int kind = K_NONE;
        if (is_body) {
            const char* v; int vn;
            int k1 = blk_str(in + s, e - s, "name", &v, &vn) ? body_kind(v, vn) : K_NONE;
            int k2 = blk_str(in + s, e - s, "part", &v, &vn) ? body_kind(v, vn) : K_NONE;
            kind = k1 ? k1 : k2;
        } else if (is_ram) {
            const char* v; int vn;
            kind = blk_str(in + s, e - s, "joint", &v, &vn) ? joint_kind(v, vn) : K_NONE;
            if (!kind && blk_str(in + s, e - s, "name", &v, &vn)) kind = joint_kind(v, vn);
        }
        // lines
        for (int ls = s; ls < e;) {
            int le = ls; while (le < e && in[le] != '\n') le++;
            const char* l = in + ls; int ln = le - ls;
            int done = 0;
            if (is_body && kind == K_BOOM) done = line_scale(o, l, ln, "mass", R->boom_mass, lg, ctx, "boom mass");
            else if (is_body && kind == K_STICK) done = line_scale(o, l, ln, "mass", R->stick_mass, lg, ctx, "stick mass");
            else if (is_body && kind == K_HOUSE) done = line_com(o, l, ln, R->house_com_z, lg, ctx);
            if (!done && is_body && kind == K_BUCKET && R->profile_fix) done = line_profile(o, l, ln, lg, ctx);
            if (is_ram && kind) {
                double r = kind == K_STICK ? R->stick_force : kind == K_BUCKET ? R->bucket_force : kind == K_SWING ? R->swing_force : 1.0;
                const char* w = kind == K_STICK ? "stick ram" : kind == K_BUCKET ? "bucket ram" : kind == K_SWING ? "swing ram" : "boom ram";
                if (r != 1.0) {
                    if (!done) done = line_scale(o, l, ln, "force", r, lg, ctx, w);
                    if (!done) done = line_scale(o, l, ln, "relief", r, lg, ctx, w);
                }
            }
            if (is_engine) {
                if (!done) done = line_scale(o, l, ln, "power", R->engine_power, lg, ctx, "engine power");
                if (!done) done = line_loadrpm(o, l, ln, R->load_rpm, lg, ctx);
            }
            if (done) changes++; else o_put(o, l, ln);
            if (le < e) o_put(o, "\n", 1);
            ls = le < e ? le + 1 : le;
        }
        i = e;
    }
    return o->over ? -1 : changes;
}

// is this item file an excavator? a [[joint]] whose name has boom, one with stick/arm/dipper, one with bucket
static int gen_is_excavator(const char* in, int n) {
    int boom = 0, stick = 0, bucket = 0;
    for (int i = 0; i + 9 < n; i++) {
        if (in[i] != '[' || in[i + 1] != '[' || in[i + 2] != 'j') continue;
        if (!(in[i + 3] == 'o' && in[i + 4] == 'i' && in[i + 5] == 'n' && in[i + 6] == 't' && in[i + 7] == ']')) continue;
        int e = i + 8; while (e + 1 < n && !(in[e] == '\n' && in[e + 1] == '[')) e++;
        const char* v; int vn;
        if (blk_str(in + i, e - i, "name", &v, &vn)) {
            int k = joint_kind(v, vn);
            if (k == K_BOOM) boom = 1; else if (k == K_STICK) stick = 1; else if (k == K_BUCKET) bucket = 1;
        }
    }
    return boom && stick && bucket;
}
