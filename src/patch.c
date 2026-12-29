// MyDoc.dll proxy: loads inside San9WPK.exe, forwards GetMyDocumentPath to MyDoc_orig.dll.
#define COBJMACROS
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <d3dcompiler.h>
#include "fsr/fsr_src.h"
// IID_ID3D11Texture2D (the uuid import library is not available with this MinGW)
static const GUID IID_ID3D11Texture2D_ = {0x6f15aaf2, 0xd208, 0x4e89, {0x9a, 0xb4, 0x48, 0x95, 0x35, 0xd3, 0x4f, 0x9c}};
#include <stdio.h>
#include <stdarg.h>
#include <time.h>
#include <setjmp.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>

static FILE *lg;
static void patch_header(void);
void LOG(const char *f, ...) {
    if (!lg) return;
    fprintf(lg, "%ld ", (long)time(NULL)); va_list a; va_start(a, f); vfprintf(lg, f, a); va_end(a); fputc('\n', lg); fflush(lg);
}

// .text of the exe is DRM-encrypted on disk; once the game window exists it is decrypted in memory.
static void dump_text(void) {
    FILE *o = fopen("san9patch_text.bin", "wb");
    if (!o) return;
    fwrite((void *)0x401000, 1, 0x20d30a, o);  // ponytail: hardcoded v1.2.0.0 .text range
    fclose(o);
    LOG("text dumped");
}

// ---- PAGE_GUARD watcher on the advisor message pages: logs who reads them ----
#define MAXPG 8
static DWORD pg[MAXPG]; static int npg; static int nlog; static DWORD glo, ghi;
static __thread int rearm;
static void arm(void) { for (int i = 0; i < npg; i++) { DWORD o; VirtualProtect((void *)pg[i], 0x1000, PAGE_READWRITE | PAGE_GUARD, &o); } }
static LONG CALLBACK veh(EXCEPTION_POINTERS *e) {
    DWORD c = e->ExceptionRecord->ExceptionCode;
    if (c == 0x80000001) {
        DWORD a = (DWORD)e->ExceptionRecord->ExceptionInformation[1];
        for (int i = 0; i < npg; i++) if (a >= pg[i] && a < pg[i] + 0x1000) {
            static DWORD seen[4096]; static int nseen; DWORD h = e->ContextRecord->Eip; for (int k = 0; k < 40; k++) if (!IsBadReadPtr((DWORD *)e->ContextRecord->Esp + k, 4)) { DWORD v = ((DWORD *)e->ContextRecord->Esp)[k]; if (v >= 0x401000 && v < 0x60e30a) h = h * 31 + v; }
            int dup = 0; for (int k = 0; k < nseen; k++) if (seen[k] == h) dup = 1; if (!dup && nseen < 4096) seen[nseen++] = h;
            if (!dup && (!ghi || (a >= glo && a < ghi)) && nlog++ < 3000) {
                DWORD *sp = (DWORD *)e->ContextRecord->Esp; char b[600]; int n = 0;
                for (int k = 0; k < 160 && n < 500; k++) if (!IsBadReadPtr(sp + k, 4) && sp[k] >= 0x401000 && sp[k] < 0x60e30a) n += sprintf(b + n, " %lx", sp[k]);
                LOG("guard addr=%lx eip=%lx stack:%s", a, e->ContextRecord->Eip, b);
            }
            e->ContextRecord->EFlags |= 0x100; rearm = 1;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
    } else if (c == 0x80000004 && rearm) { rearm = 0; arm(); return EXCEPTION_CONTINUE_EXECUTION; }
    return EXCEPTION_CONTINUE_SEARCH;
}
static BYTE *findpat(const BYTE *pat, int n) {
    MEMORY_BASIC_INFORMATION m; BYTE *a = (BYTE *)0x1000000;
    while (a < (BYTE *)0x7ff00000 && VirtualQuery(a, &m, sizeof m)) {
        BYTE *base = m.BaseAddress; SIZE_T sz = m.RegionSize;
        if (m.State == MEM_COMMIT && !(m.Protect & (PAGE_GUARD | PAGE_NOACCESS)) && m.Protect != 0 && !(pat >= base && pat < base + sz))
            for (BYTE *p = base; (p = memchr(p, pat[0], base + sz - p)) && p + n <= base + sz; p++)
                if (!memcmp(p, pat, n) && !(p >= pat && p < pat + n)) return p;
        a = base + sz;
    }
    return 0;
}
// ---- inline hook on message getter 0x5744d0(id, argc, ...): log (caller, id) pairs ----
static DWORD mseen[2048][2]; static int nm;
void __attribute__((cdecl)) logmsg(DWORD ret, DWORD id, DWORD argc) {
    if (ret >= 0x570000 && ret < 0x580000) return;  // loader loop at startup
    for (int i = 0; i < nm; i++) if (mseen[i][0] == ret && mseen[i][1] == id) return;
    if (nm >= 2048) return;
    mseen[nm][0] = ret; mseen[nm][1] = id; nm++;
    LOG("msg ret=%lx id=%lu(0x%lx) argc=%lu", ret, id & 0x7fffffff, id, argc);
}
extern void detour(void);
static BYTE tramp[16];
__asm__(".globl _detour\n_detour:\n pushal\n movl 32(%esp),%eax\n movl 36(%esp),%ebx\n movl 40(%esp),%ecx\n pushl %ecx\n pushl %ebx\n pushl %eax\n call _logmsg\n addl $12,%esp\n popal\n jmp *_tramp_p\n");
BYTE *tramp_p = tramp;
static void hook_msg(void) {
    BYTE *f = (BYTE *)0x5744d0; static const BYTE exp[] = {0x56,0x8b,0x74,0x24,0x08,0x85,0xf6};
    if (memcmp(f, exp, 7)) { LOG("hook_msg: prologue mismatch"); return; }
    DWORD o; VirtualProtect(tramp, 16, PAGE_EXECUTE_READWRITE, &o);
    memcpy(tramp, exp, 7); tramp[7] = 0xe9; *(DWORD *)(tramp + 8) = 0x5744d7 - (DWORD)(tramp + 12);
    VirtualProtect(f, 8, PAGE_EXECUTE_READWRITE, &o);
    f[0] = 0xe9; *(DWORD *)(f + 1) = (DWORD)detour - (DWORD)(f + 5); f[5] = f[6] = 0x90;
    VirtualProtect(f, 8, o, &o);
    LOG("msg hook installed");
}
// ---- crash guard for probing game functions: access violation -> longjmp back ----
static volatile int probing; static jmp_buf pj;
static void probe_bail(void) { longjmp(pj, 1); }
static LONG CALLBACK probe_veh(EXCEPTION_POINTERS *e) {
    if (probing && e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION) { probing = 0; e->ContextRecord->Eip = (DWORD)probe_bail; return EXCEPTION_CONTINUE_EXECUTION; }
    return EXCEPTION_CONTINUE_SEARCH;
}
// ---- wrapper on recruit advisor 0x49bac0 (thiscall, 1 stack arg = show flag, returns 1 good / 3 bad) ----
static BYTE tramp2[16]; static BYTE *tramp2_p = tramp2;
int __attribute__((cdecl, used)) adv_wrap(DWORD self, DWORD arg) {
    int r; DWORD t = (DWORD)tramp2;
    __asm__ volatile("pushl %3\n call *%2" : "=a"(r) : "c"(self), "r"(t), "r"(arg) : "edx", "memory");
    // ponytail: trampoline pops its own arg (ret 4 semantics preserved by original)
    DWORD tgt = IsBadReadPtr((void *)(self + 0x40), 4) ? 0 : *(DWORD *)(self + 0x40);
    LOG("adv49bac0 this=%lx arg=%lu tgt=%lx ret=%d", self, arg, tgt, r);
    if (nlog++ < 6) { char b[900]; int n = 0; for (int i = 0; i < 0x80 && n < 800; i += 4) n += sprintf(b + n, "%lx ", *(DWORD *)(tgt + i)); LOG("tgt: %s", b); }
    static int probed;
    if (arg && GetFileAttributesA("probe.on") != INVALID_FILE_ATTRIBUTES && !IsBadReadPtr((void *)(self + 0x40), 4)) {   // one-off oracle probe: swap target officer, no message (arg=0)
        probed++; static int res[1700]; memset(res, -1, sizeof res); DWORD save = *(DWORD *)(self + 0x40); int c1 = 0, c3 = 0, cx = 0; char b[3000]; int n = 0;
        for (int i = 0; i < 1700; i++) {
            if (i % 100 == 0) LOG("probe i=%d c1=%d c3=%d cx=%d", i, c1, c3, cx);
            DWORD o = 0x1268f20 + i * 296; if (*(DWORD *)o != 0x616120) continue;
            *(DWORD *)(self + 0x40) = o; volatile int q = -1;
            if (setjmp(pj)) { cx++; continue; }
            probing = 1;
            __asm__ volatile("pushl $0\n call *%2" : "=a"(q) : "c"(self), "r"(t) : "edx", "memory");
            probing = 0; res[i] = q;
            if (q == 1) c1++; else if (q == 3) c3++; else cx++;
            if (i < 60) n += sprintf(b + n, "%d:%d ", i, q);
        }
        *(DWORD *)(self + 0x40) = save;
        LOG("probe good=%d bad=%d other=%d  %s", c1, c3, cx, b);
        char fn[32]; sprintf(fn, "probe_%d.txt", probed); FILE *pf = fopen(fn, "w"); if (pf) { for (int i = 0; i < 1700; i++) fprintf(pf, "%d %d\n", i, res[i]); fclose(pf); }
    }
    return r;
}
__asm__(".globl _adv_detour\n_adv_detour:\n pushl 4(%esp)\n pushl %ecx\n call _adv_wrap\n addl $8,%esp\n ret $4\n");
extern void adv_detour(void);
static void hook_adv(void) {
    BYTE *f = (BYTE *)0x49bac0; static const BYTE exp[] = {0x83,0xec,0x10,0x53,0x55};
    if (memcmp(f, exp, 5)) { LOG("hook_adv: prologue mismatch"); return; }
    DWORD o; VirtualProtect(tramp2, 16, PAGE_EXECUTE_READWRITE, &o);
    memcpy(tramp2, exp, 5); tramp2[5] = 0xe9; *(DWORD *)(tramp2 + 6) = 0x49bac5 - (DWORD)(tramp2 + 10);
    VirtualProtect(f, 5, PAGE_EXECUTE_READWRITE, &o);
    f[0] = 0xe9; *(DWORD *)(f + 1) = (DWORD)adv_detour - (DWORD)(f + 5);
    VirtualProtect(f, 5, o, &o);
    AddVectoredExceptionHandler(1, probe_veh);
    LOG("adv hook installed");
}

// ================= feature: mark advisor-approved officers in the 登庸 pickers =================
#define OFF_BASE 0x1268f20
#define OFF_SIZE 296
#define OFF_N    1700
static unsigned char good[OFF_N];      // 1 = advisor says success for this officer in the open picker
static volatile int marking;           // picker open -> name getter appends a marker
typedef void (__attribute__((thiscall)) *ctor_t)(void *, int, DWORD, DWORD);
typedef int  (__attribute__((thiscall)) *adv_t)(void *, int);
typedef void (__attribute__((thiscall)) *dtor_t)(void *);
static int last_q;
static int verdict(DWORD exec, DWORD tgt) {     // 1 good, 0 bad, -1 error; runs the game's own advisor with show=0
    static __attribute__((aligned(16))) BYTE ctx[0x400];
    int r = -1;
    if (setjmp(pj)) return -1;
    probing = 1;
    ((ctor_t)0x49b540)(ctx, 0, exec, tgt);
    int q = ((adv_t)tramp2_p)(ctx, 0);
    ((dtor_t)0x49b570)(ctx);
    probing = 0;
    r = q == 1 ? 1 : q == 3 ? 0 : -1;
    last_q = q;
    return r;
}
static void fill_good(DWORD dlg, int picking_exec) {
    DWORD exec = *(DWORD *)(dlg + 0x12d4), tgt = *(DWORD *)(dlg + 0x12d8); int n = 0;
    memset(good, 0, sizeof good);
    for (int i = 0; i < OFF_N; i++) {
        DWORD o = OFF_BASE + i * OFF_SIZE; if (*(DWORD *)o != 0x616120) continue;
        int v = picking_exec ? (tgt ? verdict(o, tgt) : 0) : (exec ? verdict(exec, o) : 0);
        if (v == 1) { good[i] = 1; n++; }
    }
    LOG("fill_good dlg=%lx exec=%lx tgt=%lx picking_exec=%d good=%d", dlg, exec, tgt, picking_exec, n);
}
// patched call sites of the picker 0x57da10 inside the 登庸 dialog (esi = dialog at both sites)
typedef int (__attribute__((cdecl)) *pick_t)(DWORD, DWORD, DWORD, DWORD, DWORD, DWORD);
static int epick_multi(DWORD dlg, DWORD out, DWORD cand, DWORD msg, DWORD help);
static int lst_items(DWORD l, DWORD *out, int max);
static int mark_targets(DWORD dlg, int ltype, int kind, DWORD cur, DWORD *c, int nc, DWORD *pre, DWORD *pre2, int *np2);
static void sort_front(DWORD cand, DWORD *pre, int npre);
static void sort_recruit(DWORD cand, DWORD *pre, int npre);
// ---- advisor-approved rows: decided by the object the row stands for (officer / region / facility / force), never by its text: other columns repeat names (都市, 鄰接, 君主 ...) ----
#define HOT_COLOR RGB(0x4d, 0xe3, 0xff)
#define HR_MAX 64
typedef struct { DWORD obj; int l, t, r, b; } Hrect;
static Hrect hot_rows[HR_MAX]; static int hot_rows_n; static volatile int hot_pending = -1;
static DWORD appr[512]; static int appr_n; static DWORD cur_row_item;   // approved item objects (facilities / forces / ...) for pickers whose rows carry no officer name
static int appr_has(DWORD p) { for (int i = 0; i < appr_n; i++) if (appr[i] == p) return 1; return 0; }
static void hot_clear(void) { hot_rows_n = 0; hot_pending = -1; appr_n = 0; cur_row_item = 0; }
static DWORD best_exec(DWORD dlg, DWORD tgt); static int rec_n;
static DWORD rec_tgt;                                         // recruit target chosen in the dialog (for the queued extra executors)
int __attribute__((cdecl, used)) pick_wrap(DWORD dlg, DWORD ret, DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6) {
    int picking_exec = (ret == 0x4f5b53);
    patch_header();
    fill_good(dlg, picking_exec);
    if (picking_exec) return epick_multi(dlg, a1, a2, a3, a4);
    {   // target picker: a target is approved when ANY idle officer of this city would succeed; approved first
        DWORD c[512], pre[512]; int nc = lst_items(a2, c, 512);
        DWORD pre2[512]; int np2;
        int np = mark_targets(dlg, 0x1e, 1, *(DWORD *)(dlg + 0x12d4), c, nc, pre, pre2, &np2);
        sort_recruit(a2, pre, np);
        LOG("target picker cand=%d approved=%d", nc, np);
    }
    marking = 1; hot_clear();
    if (GetFileAttributesA("trace.on") != INVALID_FILE_ATTRIBUTES) {   // debug: who reads officer 242's name while the picker builds rows
        static int vh; if (!vh) { AddVectoredExceptionHandler(1, veh); vh = 1; }
        glo = OFF_BASE + 242 * OFF_SIZE + 0x10; ghi = glo + 0x10; pg[0] = glo & ~0xfff; npg = 1; arm();
    }
    int r = ((pick_t)0x57da10)(a1, a2, a3, a4, a5, a6);
    if (npg) { DWORD o; npg = 0; VirtualProtect((void *)pg[0], 0x1000, PAGE_READWRITE, &o); }
    marking = 0; hot_clear();
    if (r && !picking_exec) {
        rec_tgt = *(DWORD *)a1;                                  // target picker: remember the target
        // hand the job to the approved idle officer with the highest 政治, unless the player already chose executors himself.
        // The dialog handler keeps the old executor at [esp+0x18] for the adviser's comment: 21 dwords above our first argument (8 pushed + return address + 6 args + 6)
        DWORD b = rec_n > 0 ? 0 : best_exec(dlg, rec_tgt), old = *(DWORD *)(dlg + 0x12d4);
        volatile DWORD *saved = (volatile DWORD *)&dlg + 21;
        if (b && b != old && *saved == old) { *(DWORD *)(dlg + 0x12d4) = b; *saved = b; }
        LOG("auto executor old=%lx best=%lx saved=%lx rec_n=%d", old, b, *saved, rec_n);
    }
    return r;
}
// entry: [esp]=ret, [esp+4..]=6 args; pass esi (dialog) and ret
__asm__(".globl _pick_detour\n_pick_detour:\n"
        " pushl 24(%esp)\n pushl 24(%esp)\n pushl 24(%esp)\n pushl 24(%esp)\n pushl 24(%esp)\n pushl 24(%esp)\n"
        " pushl 24(%esp)\n pushl %esi\n call _pick_wrap\n addl $32,%esp\n ret\n");
extern void pick_detour(void);
static void patch_call_to(DWORD site, DWORD expect, void *to) {
    BYTE *p = (BYTE *)site; DWORD o;
    if (p[0] != 0xe8 || site + 5 + *(int *)(p + 1) != expect) { LOG("patch_call %lx: unexpected bytes", site); return; }
    VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &o);
    *(int *)(p + 1) = (DWORD)to - (site + 5);
    VirtualProtect(p, 5, o, &o);
}
#define patch_call(s, to) patch_call_to(s, 0x57da10, to)
typedef void (__attribute__((thiscall)) *csasg_t)(DWORD, const char *);

// ================= feature: 相性 in the 武將情報 header (姓名〈字〉 builder 0x44f1f0, 3 call sites) =================
typedef char *(__attribute__((thiscall)) *style_t)(DWORD);
char *__attribute__((cdecl, used)) style_wrap(DWORD off) {
    char *s = ((style_t)0x44f1f0)(off);
    if (s && off >= OFF_BASE && off < OFF_BASE + OFF_N * OFF_SIZE && (off - OFF_BASE) % OFF_SIZE == 0)
        sprintf(s + strlen(s), "\xa1\x40\xac\xdb\xa9\xca%d", *(int *)(off + 0x6c));   // full-width space + 相性 + value
    return s;
}
__asm__(".globl _style_detour\n_style_detour:\n pushl %ecx\n call _style_wrap\n addl $4,%esp\n ret\n");
extern void style_detour(void);

// ================= feature: multi-officer 探索 / 登庸 =================
// The pickers become the game's own multi-select list (0x57db90, as used by 移動), pre-checked with advisor-approved rows.
// The dialog still issues one command; the rest are queued and handed out by the city-menu loop
// (dispatcher 0x517f30 calls CreateCommand again while [menu+0x3c] > 0).
typedef void (__attribute__((thiscall)) *lst_ctor_t)(void *);
typedef void (__attribute__((thiscall)) *lst_add_t)(void *, DWORD);
typedef void (__attribute__((thiscall)) *lst_build_t)(DWORD, int, int);
typedef int  (__attribute__((cdecl))   *mpick_t)(void *, DWORD, int, DWORD, DWORD, int, int);
typedef void *(__attribute__((cdecl))  *new_t)(DWORD);
#define LST_COUNT(l) (*(int *)((BYTE *)(l) + 0xc))
static int verdict_explore(DWORD exec, DWORD rg);
static int lst_items(DWORD l, DWORD *out, int max) {          // node {next, prev, data}; head at +4
    int n = 0; for (DWORD *nd = *(DWORD **)(l + 4); nd && n < max; nd = (DWORD *)nd[0]) out[n++] = nd[2];
    return n;
}
#define QMAX 512
static DWORD q_exec[QMAX], q_tgt[QMAX]; static int q_n, q_i, q_kind;   // kind 1 recruit, 2 explore
static DWORD sel_exec[QMAX]; static int sel_n;                        // explore: officers checked in the multi picker
static DWORD rec_pair_e[QMAX], rec_pair_t[QMAX];      // recruit: (executor, target) chosen at pick time
static void patch_header(void);
static void sort_front(DWORD cand, DWORD *pre, int npre) {   // advisor-approved rows first: stable-partition the candidate list's data pointers in place
    DWORD *nd[512]; DWORD d[512], p1[512]; int n = 0, k = 0;
    for (DWORD *x = *(DWORD **)(cand + 4); x && n < 512; x = (DWORD *)x[0]) { nd[n] = x; d[n++] = x[2]; }
    for (int i = 0; i < n; i++) for (int j = 0; j < npre; j++) if (d[i] == pre[j]) { p1[k++] = d[i]; break; }
    for (int i = 0; i < n; i++) { int in = 0; for (int j = 0; j < npre; j++) if (d[i] == pre[j]) in = 1; if (!in) p1[k++] = d[i]; }
    for (int i = 0; i < n; i++) nd[i][2] = p1[i];
}
// recruit targets: advisor-approved first; inside each half 在野 (5), 俘虜 (4), then serving officers; equal rows keep the game's order
static int rec_rank(DWORD off) { int t = *(int *)(off + 0x84); return t == 5 ? 0 : t == 4 ? 1 : 2; }
static void sort_recruit(DWORD cand, DWORD *pre, int npre) {
    DWORD *nd[512]; DWORD d[512]; int key[512], n = 0;
    for (DWORD *x = *(DWORD **)(cand + 4); x && n < 512; x = (DWORD *)x[0]) {
        int ok = 0; for (int j = 0; j < npre && !ok; j++) ok = pre[j] == x[2];
        int k = (ok ? 0 : 3) + rec_rank(x[2]), i = n; nd[n] = x;
        for (; i > 0 && key[i - 1] > k; i--) { key[i] = key[i - 1]; d[i] = d[i - 1]; }   // stable insertion
        key[i] = k; d[i] = x[2]; n++;
    }
    for (int i = 0; i < n; i++) nd[i][2] = d[i];
}
#define SORT_RECRUIT(l, p, n, p2, n2) sort_recruit(l, p, n)
static int multi_pick(DWORD cand, DWORD *pre, int npre, int maxsel, DWORD msg, DWORD help, DWORD *sel) {
    patch_header();
    static __attribute__((aligned(16))) BYTE outl[0x40];
    ((lst_ctor_t)0x476190)(outl);
    sort_front(cand, pre, npre);
    marking = 1; hot_clear();
    if (GetFileAttributesA("trace.on") != INVALID_FILE_ATTRIBUTES) {   // debug: who reads officer 242's record
        static int vh; if (!vh) { AddVectoredExceptionHandler(1, veh); vh = 1; }
        glo = OFF_BASE + 242 * OFF_SIZE; ghi = glo + OFF_SIZE; pg[0] = glo & ~0xfff; npg = 1; arm();
    }
    int r = ((mpick_t)0x57db90)(outl, cand, maxsel, msg, help, 1, 0);
    if (npg) { DWORD o; npg = 0; VirtualProtect((void *)pg[0], 0x1000, PAGE_READWRITE, &o); }
    marking = 0; hot_clear();
    int n = r ? lst_items((DWORD)outl, sel, QMAX) : 0;
    ((lst_ctor_t)0x4761b0)(outl);
    return n;
}
// explore: executor picker call at 0x4f4ea4 -> 57da10(&dlg[0xed4], cand, 0x1f65, help, 0, 0)
int __attribute__((cdecl, used)) xpick_wrap(DWORD dlg, DWORD ret, DWORD out, DWORD cand, DWORD msg, DWORD help, DWORD a5, DWORD a6) {
    DWORD c[QMAX], pre[QMAX]; int nc = lst_items(cand, c, QMAX), np = 0;
    DWORD rg = *(DWORD *)(dlg + 0xed8);
    memset(good, 0, sizeof good);
    for (int i = 0; i < nc; i++) if (rg && verdict_explore(c[i], rg) == 1) {
        pre[np++] = c[i];
        if (c[i] >= OFF_BASE && c[i] < OFF_BASE + OFF_N * OFF_SIZE) good[(c[i] - OFF_BASE) / OFF_SIZE] = 1;
    }
    int n = multi_pick(cand, pre, np, nc, msg, help, sel_exec);
    LOG("explore multi-pick region=%lx cand=%d pre=%d picked=%d", rg, nc, np, n);
    if (n <= 0) return 0;
    sel_n = n; *(DWORD *)out = sel_exec[0];
    return 1;
}
// recruit executors: 政治 (current value, +0x60) high to low, stable; multi_pick then moves the approved ones to the front
static void sort_politics(DWORD cand) {
    DWORD *nd[512], d[512]; int n = 0;
    for (DWORD *x = *(DWORD **)(cand + 4); x && n < 512; x = (DWORD *)x[0]) {
        int p = *(int *)(x[2] + 0x60), i = n; nd[n] = x;
        for (; i > 0 && *(int *)(d[i - 1] + 0x60) < p; i--) d[i] = d[i - 1];
        d[i] = x[2]; n++;
    }
    for (int i = 0; i < n; i++) nd[i][2] = d[i];
}
// recruit: executor picker call at 0x4f5b4e -> multi-select; every picked officer recruits the dialog's target
static int epick_multi(DWORD dlg, DWORD out, DWORD cand, DWORD msg, DWORD help) {
    DWORD c[QMAX], pre[QMAX], sel[QMAX]; int nc = lst_items(cand, c, QMAX), np = 0;
    DWORD tg = *(DWORD *)(dlg + 0x12d8);
    for (int i = 0; i < nc; i++) if (tg && verdict(c[i], tg) == 1) pre[np++] = c[i];
    sort_politics(cand);
    int n = multi_pick(cand, pre, np, nc, msg, help, sel);
    LOG("recruit executor multi-pick tgt=%lx cand=%d pre=%d picked=%d", tg, nc, np, n);
    if (n <= 0) return 0;
    rec_n = n; if (tg) rec_tgt = tg;
    for (int k = 0; k < n; k++) rec_pair_e[k] = sel[k];
    *(DWORD *)out = sel[0];
    return 1;
}
__asm__(".globl _xpick_detour\n_xpick_detour:\n"
        " pushl 24(%esp)\n pushl 24(%esp)\n pushl 24(%esp)\n pushl 24(%esp)\n pushl 24(%esp)\n pushl 24(%esp)\n"
        " pushl 24(%esp)\n pushl %esi\n call _xpick_wrap\n addl $32,%esp\n ret\n");
extern void xpick_detour(void);
// city-menu CreateCommand slots: recruit 0x4cef10 (vtable 0x61a030+0x28), explore 0x4ce910 (0x619fd0+0x28)
typedef DWORD (__attribute__((thiscall)) *mk_t)(DWORD);
// Several officers sent at once: only the first one speaks. Each command says exactly one line, through 0x484fa0, from its execute function (vtable +0x2c).
static DWORD quiet_fn;                                        // execute function of the queued command that was just handed out (0 = everybody may speak)
static void quiet_next(void *cmd) { quiet_fn = (*(DWORD **)cmd)[0x2c / 4]; }
int __attribute__((cdecl, used)) say_quiet(DWORD ret) {
    if (!quiet_fn || ret <= quiet_fn || ret >= quiet_fn + 0x140) return 0;
    quiet_fn = 0; return 1;
}
__asm__(".globl _say_detour\n_say_detour:\n pushl (%esp)\n call _say_quiet\n addl $4,%esp\n testl %eax,%eax\n jnz 1f\n movl $0x5f0380,%eax\n call *%eax\n pushl $0x484fa5\n1: ret\n");
extern void say_detour(void);
// Message windows close by themselves after MSG_MS, whatever the message-speed option says (2 s / 4 s / never). They all start a page in 0x41b170 and count down
// [this+0x164] in their WM_TIMER handler 0x41ad40 (message map entry 0x612664). Windows with choices have no such timer, so they keep waiting for the player.
#define MSG_MS 2000
static DWORD msg_obj, msg_t0;
static int msg_left(DWORD now) { return now - msg_t0 >= MSG_MS - 50 ? 50 : 100000; }   // the game subtracts 50 and closes at 0; the real clock decides, not the timer's rate
int __attribute__((thiscall, used)) msg_page(DWORD self) {
    int r = ((int (__attribute__((thiscall)) *)(DWORD))0x41b170)(self);
    msg_obj = self; msg_t0 = timeGetTime(); return r;
}
static int anim_speed(void);
// Lines spoken inside a duel (CIkkiMessageDlg, vtable 0x628000) start at 3000 and lose 50 per WM_TIMER, which ignores the game clock: take the speed off here.
static int duel_left(int left, int speed) { left -= 50 * (speed - 1); return left < 50 ? 50 : left; }
void __attribute__((thiscall, used)) msg_tick(DWORD self, DWORD id) {
    if (*(DWORD *)self == 0x628000 && *(int *)(self + 0x164) > 0) *(int *)(self + 0x164) = duel_left(*(int *)(self + 0x164), anim_speed());
    if (self == msg_obj && *(int *)(self + 0x164) > 0) *(int *)(self + 0x164) = msg_left(timeGetTime());
    ((void (__attribute__((thiscall)) *)(DWORD, DWORD))0x41ad40)(self, id);
}
static void hook_messages(void) {
    BYTE *f = (BYTE *)0x484fa0; DWORD *slot = (DWORD *)0x612664, o;
    if (f[0] != 0xe8 || 0x484fa5 + *(int *)(f + 1) != 0x5f0380 || *slot != 0x41ad40) { LOG("hook_messages: unexpected bytes"); return; }
    VirtualProtect(f, 5, PAGE_EXECUTE_READWRITE, &o); f[0] = 0xe9; *(int *)(f + 1) = (DWORD)say_detour - 0x484fa5; VirtualProtect(f, 5, o, &o);
    patch_call_to(0x40214b, 0x41b170, msg_page); patch_call_to(0x41b3c8 + 2, 0x41b170, msg_page); patch_call_to(0x41b543 + 2, 0x41b170, msg_page);
    VirtualProtect(slot, 4, PAGE_READWRITE, &o); *slot = (DWORD)msg_tick; VirtualProtect(slot, 4, o, &o);
    LOG("message hooks installed");
}
static DWORD next_queued(DWORD self, int kind) {              // build the next queued command without a dialog
    quiet_fn = 0;
    if (q_kind != kind || q_i >= q_n) return 0;
    int i = q_i++;
    void *p = ((new_t)0x5ee280)(kind == 1 ? 0x50 : 0x44);
    if (!p) return 0;
    ((ctor_t)(kind == 1 ? 0x49b540 : 0x49a4a0))(p, self, q_exec[i], q_tgt[i]);
    quiet_next(p);
    LOG("queued cmd %d/%d kind=%d exec=%lx tgt=%lx", i + 1, q_n, kind, q_exec[i], q_tgt[i]);
    return (DWORD)p;
}
static void start_queue(DWORD self, int kind) {
    if (q_n > 0) { *(int *)(self + 0x3c) += q_n; q_kind = kind; q_i = 0; LOG("queue %d extra (kind %d), counter=%d", q_n, kind, *(int *)(self + 0x3c)); }
}
DWORD __attribute__((cdecl, used)) mkrec_wrap(DWORD self, DWORD ret) {
    DWORD c = next_queued(self, 1);
    if (c) return c;
    q_n = q_i = 0; rec_n = 0; rec_tgt = 0;
    c = ((mk_t)0x4cef10)(self);
    if (c && rec_n > 1 && rec_tgt) { for (int k = 1; k < rec_n; k++) { q_exec[q_n] = rec_pair_e[k]; q_tgt[q_n] = rec_tgt; q_n++; } start_queue(self, 1); }
    rec_n = 0;
    return c;
}
DWORD __attribute__((cdecl, used)) mkexp_wrap(DWORD self, DWORD ret) {
    DWORD c = next_queued(self, 2);
    if (c) return c;
    q_n = q_i = 0; sel_n = 0;
    c = ((mk_t)0x4ce910)(self);
    if (c && sel_n > 1) {
        DWORD rg = *(DWORD *)(c + 0x40);
        for (int k = 1; k < sel_n; k++) { q_exec[q_n] = sel_exec[k]; q_tgt[q_n] = rg; q_n++; }
        start_queue(self, 2);
    }
    sel_n = 0;
    return c;
}
__asm__(".globl _mkrec_detour\n_mkrec_detour:\n pushl (%esp)\n pushl %ecx\n call _mkrec_wrap\n addl $8,%esp\n ret\n");
__asm__(".globl _mkexp_detour\n_mkexp_detour:\n pushl (%esp)\n pushl %ecx\n call _mkexp_wrap\n addl $8,%esp\n ret\n");
extern void mkrec_detour(void); extern void mkexp_detour(void);
static void set_vslot(DWORD slot, DWORD expect, void *to) {
    DWORD o; if (*(DWORD *)slot != expect) { LOG("vslot %lx unexpected", slot); return; }
    VirtualProtect((void *)slot, 4, PAGE_READWRITE, &o); *(DWORD *)slot = (DWORD)to; VirtualProtect((void *)slot, 4, o, &o);
}

// ---- debug trace: CString::operator=(const char*) callers while a picker is open (trace2.on) ----
static BYTE tramp4[16]; static int trace2;
void __attribute__((cdecl, used)) cs_log(DWORD ret, DWORD cs, const char *s) {
    if (!trace2 || !marking) return;
    static DWORD seen[512]; static int n; DWORD h = ret * 31 + (s ? (BYTE)s[0] * 7 + strlen(s) : 0);
    for (int i = 0; i < n; i++) if (seen[i] == h) return;
    if (n < 512) seen[n++] = h;
    char hx[64]; int k = 0; for (int i = 0; s && i < 14 && s[i]; i++) k += sprintf(hx + k, "%02x", (BYTE)s[i]);
    LOG("cs= ret=%lx len=%d hex=%s", ret, s ? (int)strlen(s) : -1, hx);
}
__asm__(".globl _cs_detour\n_cs_detour:\n pushal\n pushl 40(%esp)\n pushl %ecx\n pushl 40(%esp)\n call _cs_log\n addl $12,%esp\n popal\n jmp *_tramp4_p\n");
BYTE *tramp4_p = tramp4;
extern void cs_detour(void);
static void hook_cs(void) {
    BYTE *f = (BYTE *)0x5c5fb0; static const BYTE exp[] = {0x53,0x55,0x56,0x8b,0x74,0x24,0x10};
    if (memcmp(f, exp, 7)) { LOG("hook_cs mismatch"); return; }
    DWORD o; VirtualProtect(tramp4, 16, PAGE_EXECUTE_READWRITE, &o);
    memcpy(tramp4, exp, 7); tramp4[7] = 0xe9; *(DWORD *)(tramp4 + 8) = 0x5c5fb7 - (DWORD)(tramp4 + 12);
    VirtualProtect(f, 7, PAGE_EXECUTE_READWRITE, &o);
    f[0] = 0xe9; *(DWORD *)(f + 1) = (DWORD)cs_detour - (DWORD)(f + 5); f[5] = f[6] = 0x90;
    VirtualProtect(f, 7, o, &o);
}

// ================= 個人/各 tab cell text: Officer::GetCellText(CString *out, int col) at 0x454940 (thiscall, ret 8) =================
static void patch_header(void);
static BYTE tramp5[24]; static int cellcol = -1;
static int cellcol_ok(void) { return cellcol >= 0; }   // cellcol: column id that displays 相性 (-1 = off)
typedef int (__attribute__((thiscall)) *cell_t)(DWORD, DWORD, DWORD);
int __attribute__((cdecl, used)) cell_wrap(DWORD off, DWORD out, DWORD col) {
    int r = ((cell_t)tramp5)(off, out, col);
    int valid = off >= OFF_BASE && off < OFF_BASE + OFF_N * OFF_SIZE && (off - OFF_BASE) % OFF_SIZE == 0;
    if (!valid) return r;
    if (trace2 && marking) { static int seen[256]; int h = col * 7 + (*(char **)out ? (BYTE)(*(char **)out)[0] : 0); int k; for (k = 0; k < 256 && seen[k] != h + 1; k++) if (!seen[k]) break; if (k < 256 && seen[k] != h + 1) { seen[k] = h + 1; LOG("cell col=%lu text=%s", col, *(char **)out); } }
    if ((int)col == cellcol) { char b[16]; sprintf(b, "%d", *(int *)(off + 0x6c)); ((csasg_t)0x5c5fb0)(out, b); r = strlen(b); }
    return r;
}
__asm__(".globl _cell_detour\n_cell_detour:\n pushl 8(%esp)\n pushl 8(%esp)\n pushl %ecx\n call _cell_wrap\n addl $12,%esp\n ret $8\n");
extern void cell_detour(void);
static void hook_cell(void) {
    BYTE *f = (BYTE *)0x454940; static const BYTE exp[] = {0x83,0xec,0x0c,0x53,0x55};
    if (memcmp(f, exp, 5)) { LOG("hook_cell mismatch"); return; }
    DWORD o; VirtualProtect(tramp5, 24, PAGE_EXECUTE_READWRITE, &o);
    memcpy(tramp5, exp, 5); tramp5[5] = 0xe9; *(DWORD *)(tramp5 + 6) = 0x454945 - (DWORD)(tramp5 + 10);
    VirtualProtect(f, 5, PAGE_EXECUTE_READWRITE, &o);
    f[0] = 0xe9; *(DWORD *)(f + 1) = (DWORD)cell_detour - (DWORD)(f + 5);
    VirtualProtect(f, 5, o, &o);
    LOG("cell hook installed");
}

// rename the 個人-tab header 擢昇 -> 相性 (same 4 Big5 bytes) inside the decompressed message pool
static int hdr_done;
static void patch_header(void) {
    if (GetFileAttributesA("no_hdr.on") != INVALID_FILE_ATTRIBUTES) return;
    static const BYTE pat[] = "\xa8\xec\xb9\x46\xb9\x77\xa9\x77\x05\x05\x05\xc0\xc2\xaa\x40\x05\x05\x05\xbd\x73\xbf\xe8";   // 到達預定 擢昇 編輯, entries separated by 05 05 05
    static BYTE *at;   // where the header was patched: if it still reads 相性 there is nothing to do (a full memory scan costs ~100 ms per picker)
    if (at && !IsBadReadPtr(at, sizeof pat - 1) && !memcmp(at, pat, 11) && !memcmp(at + 11, "\xac\xdb\xa9\xca", 4) && !memcmp(at + 15, pat + 15, sizeof pat - 16)) return;
    BYTE *p = findpat(pat, sizeof pat - 1);
    if (!p) return;
    at = p;
    DWORD op; VirtualProtect(p + 11, 4, PAGE_READWRITE, &op);
    memcpy(p + 11, "\xac\xdb\xa9\xca", 4);   // 相性
    cellcol = 185; hdr_done = 1;
    LOG("header patched at %p", p);
}

// ================= generic "scheme" commands (executor multi-pick against a fixed target) =================
// kind 3 奪取, 4 燒夷, 5 流言 : dialog target at [dlg+tgtoff]; advisor ctx ctor(ctx,0,exec,tgt) + advisor fn; command ctor(cmd,menu,exec,tgt)
typedef struct { DWORD tgtoff, ctx_ctor, ctx_dtor, adv, cmd_ctor, cmd_size, tgt2off, tgt2addr; } Sch;
typedef void (__attribute__((thiscall)) *ctor4_t)(void *, int, DWORD, DWORD, DWORD);
static DWORD q_tgt2[QMAX];
static const Sch SCH[14] = {
    {0},{0},{0},
    {0x6f8, 0x4938b0, 0x4938e0, 0x498830, 0x4938b0, 0x44},   /* 3 奪取 */
    {0x6f8, 0x49c880, 0x49c8b0, 0x498830, 0x49c880, 0x44, 0},   /* 4 燒夷 */
    {0x130c, 0x499df0, 0x499e20, 0x498830, 0x499df0, 0x48, 0x1310},   /* 5 流言 */
    {0x140c, 0x4997a0, 0x4997d0, 0x498830, 0x4997a0, 0x44, 0},        /* 6 離間 (target officer picked first, executors paired automatically) */
    {4,     0x497470, 0x4974b0, 0x497990, 0x497470, 0x40, 0, 0},      /* 7 勸降: esi=&exec, force=[esi+4] */
    {0x71c, 0x49d640, 0x49d6a0, 0x49e4e0, 0x49d640, 0x40, 0x720, 0},  /* 8 請求: dlg+0x71c target force/facility, +0x720 */
    {0x159c,0x49f210, 0x49f280, 0x49f740, 0x49f210, 0x40, 0x15a0, 1}, /* 9 贈與: dlg+0x159c force, ptr arg = &dlg[0x15a0] (copied) */
    {0x6f8, 0x494d10, 0x494d40, 0x498830, 0x494d10, 0x44, 0, 0},   /* 10 偽報 (target unit [dlg+0x6f8]) */
    {0x6f8, 0x496c80, 0x496cb0, 0x498830, 0x496c80, 0x44, 0, 0},   /* 11 擾亂 */
    {0x6f8, 0x494730, 0x494760, 0x498830, 0x494730, 0x44, 0, 0},   /* 12 激勵 */
    {0x6f8, 0x498c00, 0x498c30, 0x498830, 0x498c00, 0x44, 0, 0},   /* 13 救援 */
};
static DWORD pk_tg, pk_tg2; static BYTE giftbuf[0x40];
static int verdict_sch(int kind, DWORD exec, DWORD tgt, DWORD tgt2) {
    const Sch *s = &SCH[kind]; static __attribute__((aligned(16))) BYTE ctx[0x400];
    if (setjmp(pj)) return -1;
    probing = 1;
    if (s->tgt2off) ((ctor4_t)s->ctx_ctor)(ctx, 0, exec, tgt, tgt2); else ((ctor_t)s->ctx_ctor)(ctx, 0, exec, tgt);
    int q = ((adv_t)s->adv)(ctx, 0);   // ponytail: adv fn address == vtable slot target
    ((dtor_t)s->ctx_dtor)(ctx);
    probing = 0;
    return q == 1 ? 1 : q == 3 ? 0 : -1;
}
// fills good[]/pre[] for the candidate targets c[]: approved if some idle officer (list type ltype at dlg+0x6b4) gets advisor "good"; kind 1 recruit, 6 離間
static int idle_default(DWORD dlg, int ltype, DWORD *ex, int max) {   // the city's idle officers, via the game's own list builder
    ((lst_build_t)0x4748a0)(dlg + 0x6b4, ltype, 0);
    return lst_items(dlg + 0x6b4, ex, max);
}
static int (*idle_provider)(DWORD, int, DWORD *, int) = idle_default;   // replaced by the offline tests
static int mark_targets(DWORD dlg, int ltype, int kind, DWORD cur, DWORD *c, int nc, DWORD *pre, DWORD *pre2, int *np2) {
    DWORD ex[512]; int np = 0; *np2 = 0;
    int ne = idle_provider(dlg, ltype, ex, 512);
    memset(good, 0, sizeof good);
    for (int t = 0; t < nc; t++) for (int e = 0; e < ne; e++) if ((kind == 1 ? verdict(ex[e], c[t]) : verdict_sch(kind, ex[e], c[t], 0)) == 1) {
        pre[np++] = c[t];
        if (c[t] >= OFF_BASE && c[t] < OFF_BASE + OFF_N * OFF_SIZE) good[(c[t] - OFF_BASE) / OFF_SIZE] = 1;
        break;
    }
    if (cur) for (int t = 0; t < np; t++) if ((kind == 1 ? verdict(cur, pre[t]) : verdict_sch(kind, cur, pre[t], 0)) == 1) pre2[(*np2)++] = pre[t];
    return np;
}
static DWORD best_exec(DWORD dlg, DWORD tgt) {   // idle officer the adviser approves for this target, highest 政治 first; 0 = none
    DWORD ex[512], b = 0; int ne = idle_provider(dlg, 0x1e, ex, 512);
    for (int e = 0; e < ne; e++) if ((!b || *(int *)(ex[e] + 0x60) > *(int *)(b + 0x60)) && verdict(ex[e], tgt) == 1) b = ex[e];
    return b;
}
int __attribute__((cdecl, used)) spick_wrap(int kind, DWORD dlg, DWORD ret, DWORD out, DWORD cand, DWORD msg, DWORD help, DWORD a5, DWORD a6) {
    DWORD c[QMAX], pre[QMAX]; int nc = lst_items(cand, c, QMAX), np = 0;
    DWORD tg = *(DWORD *)(dlg + SCH[kind].tgtoff), tg2 = 0;
    if (SCH[kind].tgt2off) { if (SCH[kind].tgt2addr) { memcpy(giftbuf, (void *)(dlg + SCH[kind].tgt2off), sizeof giftbuf); tg2 = (DWORD)giftbuf; } else tg2 = *(DWORD *)(dlg + SCH[kind].tgt2off); }
    pk_tg = tg; pk_tg2 = tg2;
    memset(good, 0, sizeof good);
    for (int i = 0; i < nc; i++) if (tg && (!SCH[kind].tgt2off || tg2) && verdict_sch(kind, c[i], tg, tg2) == 1) {
        pre[np++] = c[i];
        if (c[i] >= OFF_BASE && c[i] < OFF_BASE + OFF_N * OFF_SIZE) good[(c[i] - OFF_BASE) / OFF_SIZE] = 1;
    }
    int n = multi_pick(cand, pre, np, nc, msg, help, sel_exec);
    LOG("scheme %d multi-pick tgt=%lx cand=%d pre=%d picked=%d", kind, tg, nc, np, n);
    if (n <= 0) return 0;
    sel_n = n; *(DWORD *)out = sel_exec[0];
    return 1;
}
#define SPICK_STUB(K) __asm__(".globl _spick" #K "_detour" "\n" "_spick" #K "_detour:" "\n" \
    " pushl 24(%esp)" "\n" " pushl 24(%esp)" "\n" " pushl 24(%esp)" "\n" " pushl 24(%esp)" "\n" " pushl 24(%esp)" "\n" " pushl 24(%esp)" "\n" \
    " pushl 24(%esp)" "\n" " pushl %esi" "\n" " pushl $" #K "\n" " call _spick_wrap" "\n" " addl $36,%esp" "\n" " ret" "\n"); \
    extern void spick##K##_detour(void);
SPICK_STUB(3)
SPICK_STUB(4)
SPICK_STUB(5)
SPICK_STUB(7)
SPICK_STUB(8)
SPICK_STUB(9)

SPICK_STUB(6)
SPICK_STUB(10)
SPICK_STUB(11)
SPICK_STUB(12)
SPICK_STUB(13)
// 離間 target picker (single): executor at [dlg+0x1408]; approved targets first, recoloured
int __attribute__((cdecl, used)) tpick6_wrap(DWORD dlg, DWORD ret, DWORD out, DWORD cand, DWORD msg, DWORD help, DWORD a5, DWORD a6) {
    DWORD c[512], pre[512]; int nc = lst_items(cand, c, 512);
    DWORD pre2[512]; int np2;
    int np = mark_targets(dlg, 0x1d, 6, *(DWORD *)(dlg + 0x1408), c, nc, pre, pre2, &np2);
    patch_header();
    sort_front(cand, pre, np); sort_front(cand, pre2, np2);
    marking = 1; hot_clear();
    int r = ((pick_t)0x57da10)(out, cand, msg, help, a5, a6);
    marking = 0; hot_clear();
    return r;
}
__asm__(".globl _tpick6_detour\n_tpick6_detour:\n"
        " pushl 24(%esp)\n pushl 24(%esp)\n pushl 24(%esp)\n pushl 24(%esp)\n pushl 24(%esp)\n pushl 24(%esp)\n"
        " pushl 24(%esp)\n pushl %esi\n call _tpick6_wrap\n addl $32,%esp\n ret\n");
extern void tpick6_detour(void);
// ---- 交還: ctx ctor 0x495410(ctx,0,exec,force,captive), dtor 0x495470, advisor 0x495c90 (vtable 0x618198 +0x54; +0x2c would EXECUTE the command); dialog: executor +0x12f8, force +0x12fc, captive +0x1300, idle officers +0x1298 ----
static int verdict_ret(DWORD exec, DWORD force, DWORD cap) {
    static __attribute__((aligned(16))) BYTE ctx[0x400];
    if (setjmp(pj)) return -1;
    probing = 1;
    ((ctor4_t)0x495410)(ctx, 0, exec, force, cap);
    int q = ((adv_t)0x495c90)(ctx, 0);
    ((dtor_t)0x495470)(ctx);
    probing = 0;
    return q == 1 ? 1 : q == 3 ? 0 : -1;
}
static DWORD holder_of(DWORD off) {   // the force that holds this captive: owner of the place he is in (+0xf4, vslot 12), as the game's own menu does at 0x4c8262
    DWORD at = *(DWORD *)(off + 0xf4); return at ? ((DWORD (__attribute__((thiscall)) *)(DWORD))(*(DWORD **)at)[12])(at) : 0;
}
int __attribute__((cdecl, used)) retpick_wrap(DWORD dlg, DWORD ret, DWORD out, DWORD cand, DWORD msg, DWORD help, DWORD a5, DWORD a6) {
    int execs = ret == 0x4da980; DWORD c[512], ex[512], pre[512], cap = *(DWORD *)(dlg + 0x1300);   // the captive is chosen first; the force follows from him
    int nc = lst_items(cand, c, 512), ne = 0, np = 0;
    if (!execs) { ((lst_build_t)0x4748a0)(dlg + 0x1298, 0x1e, 0); ne = lst_items(dlg + 0x1298, ex, 512); }
    memset(good, 0, sizeof good);
    if (!execs || cap) for (int i = 0; i < nc; i++) {
        int ok = 0; DWORD force = holder_of(execs ? cap : c[i]); if (!force) continue;
        if (execs) ok = verdict_ret(c[i], force, cap) == 1; else for (int e = 0; e < ne && !ok; e++) ok = verdict_ret(ex[e], force, c[i]) == 1;
        if (!ok) continue;
        pre[np++] = c[i];
        if (c[i] >= OFF_BASE && c[i] < OFF_BASE + OFF_N * OFF_SIZE) good[(c[i] - OFF_BASE) / OFF_SIZE] = 1;
    }
    sort_front(cand, pre, np);
    LOG("captive return %s: cand=%d approved=%d", execs ? "executor" : "captive", nc, np);
    patch_header(); marking = 1; hot_clear();
    int r = ((pick_t)0x57da10)(out, cand, msg, help, a5, a6);
    marking = 0; hot_clear();
    return r;
}
__asm__(".globl _retpick_detour\n_retpick_detour:\n"
        " pushl 24(%esp)\n pushl 24(%esp)\n pushl 24(%esp)\n pushl 24(%esp)\n pushl 24(%esp)\n pushl 24(%esp)\n"
        " pushl 24(%esp)\n pushl %esi\n call _retpick_wrap\n addl $32,%esp\n ret\n");
extern void retpick_detour(void);
// ---- target pickers of the other commands: the facility list (0x506200: 奪取 / 燒夷 / 請求's 2nd target) and the generic list picker (0x57d980: 流言 / 勸降 / 請求 / 贈與) ----
// A candidate target is approved when ANY idle officer of the city would succeed against it (advisor "good"); approved ones are sorted first and their rows recoloured.
// code = kind * 16 + slot (slot 1 = first target [SCH.tgtoff], slot 2 = second target [SCH.tgt2off])
static const struct { int off, ltype; } IDLE_TAB[14] = {{0, 0}, {0, 0}, {0, 0}, {0x6b4, 0x1c}, {0x6b4, 0x1c}, {0x6b8, 0x1d}, {0x6b4, 0x1d}, {0x120c, 0x1e}, {0x6b8, 0x1e}, {0x1558, 0x1e}, {0x6b4, 0x1d}, {0x6b4, 0x1d}, {0x6b4, -1}, {0x6b4, 0x1b}};
static int idle_kind(DWORD dlg, int kind, DWORD *ex, int max) {   // idle officers, built the way the command's own executor handler builds them
    if (idle_provider != idle_default) return idle_provider(dlg, IDLE_TAB[kind].ltype, ex, max);   // offline tests
    if (IDLE_TAB[kind].ltype == -1) ((lst_build_t)0x474840)(dlg + IDLE_TAB[kind].off, 0x4d89e0, 0);   // 激勵 builds its list with a filter callback
    else ((lst_build_t)0x4748a0)(dlg + IDLE_TAB[kind].off, IDLE_TAB[kind].ltype, 0);
    return lst_items(dlg + IDLE_TAB[kind].off, ex, max);
}
static int tgt_pick_prep(int code, DWORD dlg, DWORD cand) {
    int kind = code >> 4, slot = code & 15;
    DWORD c[512], ex[512], pre[512]; int nc = lst_items(cand, c, 512), np = 0;
    DWORD other = 0; int has_other = SCH[kind].tgt2off != 0, known = 1;
    if (has_other) {   // the target that is NOT being picked now must already be known
        if (slot == 1) { if (SCH[kind].tgt2addr) { memcpy(giftbuf, (void *)(dlg + SCH[kind].tgt2off), sizeof giftbuf); other = (DWORD)giftbuf; } else other = *(DWORD *)(dlg + SCH[kind].tgt2off); }
        else other = *(DWORD *)(dlg + SCH[kind].tgtoff);
        known = other != 0;
    }
    appr_n = 0;
    int pairwise = !known && kind == 5 && slot == 1;   // 流言: both targets are forces from the same list, so judge a first force by "is there ANY second force that works"
    if (known || pairwise) {
        int ne = idle_kind(dlg, kind, ex, 512);
        for (int t = 0; t < nc; t++) {
            int ok = 0;
            for (int e = 0; e < ne && !ok; e++) {
                if (pairwise) { for (int u = 0; u < nc && !ok; u++) if (u != t && verdict_sch(kind, ex[e], c[t], c[u]) == 1) ok = 1; }
                else ok = (slot == 2 ? verdict_sch(kind, ex[e], other, c[t]) : verdict_sch(kind, ex[e], c[t], other)) == 1;
            }
            if (ok) { pre[np++] = c[t]; if (appr_n < 512) appr[appr_n++] = c[t]; }
        }
        sort_front(cand, pre, np);
    }
    LOG("target picker kind %d slot %d: cand=%d approved=%d%s", kind, slot, nc, np, known ? "" : (pairwise ? " (any second target)" : " (the other target is not chosen yet: no marks)"));
    return np;
}
int __attribute__((cdecl, used)) fpick_wrap(int code, DWORD dlg, DWORD out, DWORD cand, DWORD msg, DWORD help, DWORD a5, DWORD a6) {
    tgt_pick_prep(code, dlg, cand);
    int r = ((int (__attribute__((cdecl)) *)(DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD))0x506200)(dlg, out, cand, msg, help, a5, a6);
    appr_n = 0; hot_rows_n = 0; hot_pending = -1;
    return r;
}
int __attribute__((cdecl, used)) gpick_wrap(int code, DWORD dlg, DWORD out, DWORD cand, DWORD msg, DWORD help, DWORD a5, DWORD a6) {
    tgt_pick_prep(code, dlg, cand);
    int r = ((pick_t)0x57d980)(out, cand, msg, help, a5, a6);
    appr_n = 0; hot_rows_n = 0; hot_pending = -1;
    return r;
}
int __attribute__((cdecl, used)) upick_wrap(int code, DWORD dlg, DWORD out, DWORD cand, DWORD msg, DWORD help, DWORD a5, DWORD a6) {
    tgt_pick_prep(code, dlg, cand);
    int r = ((int (__attribute__((cdecl)) *)(DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD))0x506230)(dlg, out, cand, msg, help, a5, a6);
    appr_n = 0; hot_rows_n = 0; hot_pending = -1;
    return r;
}
#define UPICK_STUB(N, CODE) __asm__(".globl _upick" #N "_detour" "\n" "_upick" #N "_detour:" "\n" \
    " pushl 28(%esp)" "\n" " pushl 28(%esp)" "\n" " pushl 28(%esp)" "\n" " pushl 28(%esp)" "\n" " pushl 28(%esp)" "\n" " pushl 28(%esp)" "\n" " pushl 28(%esp)" "\n" \
    " pushl $" #CODE "\n" " call _upick_wrap" "\n" " addl $32,%esp" "\n" " ret" "\n"); \
    extern void upick##N##_detour(void);
#define FPICK_STUB(N, CODE) __asm__(".globl _fpick" #N "_detour" "\n" "_fpick" #N "_detour:" "\n" \
    " pushl 28(%esp)" "\n" " pushl 28(%esp)" "\n" " pushl 28(%esp)" "\n" " pushl 28(%esp)" "\n" " pushl 28(%esp)" "\n" " pushl 28(%esp)" "\n" " pushl 28(%esp)" "\n" \
    " pushl $" #CODE "\n" " call _fpick_wrap" "\n" " addl $32,%esp" "\n" " ret" "\n"); \
    extern void fpick##N##_detour(void);
#define GPICK_STUB(N, CODE, REG) __asm__(".globl _gpick" #N "_detour" "\n" "_gpick" #N "_detour:" "\n" \
    " pushl 24(%esp)" "\n" " pushl 24(%esp)" "\n" " pushl 24(%esp)" "\n" " pushl 24(%esp)" "\n" " pushl 24(%esp)" "\n" " pushl 24(%esp)" "\n" \
    " pushl %" #REG "\n" " pushl $" #CODE "\n" " call _gpick_wrap" "\n" " addl $32,%esp" "\n" " ret" "\n"); \
    extern void gpick##N##_detour(void);
UPICK_STUB(10, 161)    /* 偽報 target unit  10*16+1 */
UPICK_STUB(11, 177)    /* 擾亂              11*16+1 */
UPICK_STUB(12, 193)    /* 激勵              12*16+1 */
UPICK_STUB(13, 209)    /* 救援              13*16+1 */
FPICK_STUB(3_1, 49)     /* 奪取 target facility            3*16+1 */
FPICK_STUB(4_1, 65)     /* 燒夷 target facility            4*16+1 */
FPICK_STUB(8_2, 130)    /* 請求 second target (facility)   8*16+2 */
GPICK_STUB(5_1, 81, esi)    /* 流言 first force            5*16+1 */
GPICK_STUB(5_2, 82, ebp)    /* 流言 second force           5*16+2 (dialog object is in ebp here) */
GPICK_STUB(7_1, 113, esi)   /* 勸降 force                  7*16+1 */
GPICK_STUB(8_1, 129, esi)   /* 請求 first target           8*16+1 */
GPICK_STUB(9_1, 145, esi)   /* 贈與 force                  9*16+1 */

DWORD __attribute__((cdecl, used)) mksch_wrap(int kind, DWORD self, DWORD factory) {
    DWORD c = 0; quiet_fn = 0;
    if (q_kind == kind && q_i < q_n) {                        // queued extra command
        int i = q_i++; void *p = ((new_t)0x5ee280)(SCH[kind].cmd_size);
        if (!p) return 0;
        if (SCH[kind].tgt2off) ((ctor4_t)SCH[kind].cmd_ctor)(p, self, q_exec[i], q_tgt[i], q_tgt2[i]); else ((ctor_t)SCH[kind].cmd_ctor)(p, self, q_exec[i], q_tgt[i]);
        quiet_next(p);
        LOG("queued cmd %d/%d kind=%d exec=%lx tgt=%lx", i + 1, q_n, kind, q_exec[i], q_tgt[i]);
        return (DWORD)p;
    }
    q_n = q_i = 0; sel_n = 0;
    c = ((mk_t)factory)(self);
    if (c && sel_n > 1) {
        DWORD tg = *(DWORD *)(c + 0x40), tg2 = SCH[kind].tgt2off ? *(DWORD *)(c + 0x44) : 0;
        // diplomacy: the dialog keeps the chosen executors when the target / amount is changed afterwards, so take the target from the
        // command that was just built (its ctor stores it in these globals), not from what was selected when the executors were picked
        if (kind == 7) tg = *(DWORD *)0x1555624;
        else if (kind == 8) { tg = *(DWORD *)0x155562c; tg2 = *(DWORD *)0x1555630; }
        else if (kind == 9) { tg = *(DWORD *)0x1555644; memcpy(giftbuf, (void *)0x155564c, 16); tg2 = (DWORD)giftbuf; }
        for (int k = 1; k < sel_n; k++) { q_exec[q_n] = sel_exec[k]; q_tgt[q_n] = tg; q_tgt2[q_n] = tg2; q_n++; }
        start_queue(self, kind);
    }
    sel_n = 0;
    return c;
}
#define MKSCH_STUB(K, FACT) __asm__(".globl _mksch" #K "_detour" "\n" "_mksch" #K "_detour:" "\n" \
    " pushl $" #FACT "\n" " pushl %ecx" "\n" " pushl $" #K "\n" " call _mksch_wrap" "\n" " addl $12,%esp" "\n" " ret" "\n"); \
    extern void mksch##K##_detour(void);
MKSCH_STUB(3, 0x4c7340)
MKSCH_STUB(4, 0x4cf520)
MKSCH_STUB(5, 0x4cd3f0)
MKSCH_STUB(6, 0x4cd020)
MKSCH_STUB(10, 0x4c79c0)
MKSCH_STUB(11, 0x4c9f60)
MKSCH_STUB(12, 0x4c7680)
MKSCH_STUB(13, 0x4cb570)
#define MKSCH_STUB2(N, K, FACT) __asm__(".globl _mksch" #N "_detour" "\n" "_mksch" #N "_detour:" "\n" \
    " pushl $" #FACT "\n" " pushl %ecx" "\n" " pushl $" #K "\n" " call _mksch_wrap" "\n" " addl $12,%esp" "\n" " ret" "\n"); \
    extern void mksch##N##_detour(void);
MKSCH_STUB2(7a, 7, 0x4ca2a0)
MKSCH_STUB2(7b, 7, 0x4b3ad0)
MKSCH_STUB2(8a, 8, 0x4cfe50)
MKSCH_STUB2(8b, 8, 0x4c2a80)
MKSCH_STUB2(9a, 9, 0x4d0b20)
MKSCH_STUB2(9b, 9, 0x4c47c0)
extern void rpick_detour(void);
static void hook_recruit_marks(void) {
    patch_call(0x4f5ad0, pick_detour);  // 登庸 target picker -> multi-select
    patch_call(0x4f5b4e, pick_detour);   // 登庸 executor picker (multi-select)
    patch_call(0x4da86e, retpick_detour);  // 交還 captive picker
    patch_call(0x4da97b, retpick_detour);  // 交還 executor picker
    patch_call(0x4f4ea4, xpick_detour);  // 探索 executor picker -> multi-select
    patch_call_to(0x4f4e11, 0x4f4980, rpick_detour);   // explore region picker
    patch_call_to(0x59ded2, 0x44f1f0, style_detour);
    patch_call_to(0x5ac910, 0x44f1f0, style_detour);
    patch_call_to(0x5ac93d, 0x44f1f0, style_detour);
    set_vslot(0x61a058, 0x4cef10, mkrec_detour);
    set_vslot(0x619ff8, 0x4ce910, mkexp_detour);
    if (GetFileAttributesA("trace2.on") != INVALID_FILE_ATTRIBUTES) { trace2 = 1; }
    if (GetFileAttributesA("no_cell.on") == INVALID_FILE_ATTRIBUTES) hook_cell();
    patch_call_to(0x4d751b, 0x57da10, spick3_detour);   // 奪取 executor picker -> multi-select
    set_vslot(0x619a70, 0x4c7340, mksch3_detour);       // 奪取 CreateCommand
    patch_call_to(0x4f6a7b, 0x57da10, spick4_detour);   // 燒夷 executor picker -> multi-select
    set_vslot(0x61a0b8, 0x4cf520, mksch4_detour);       // 燒夷 CreateCommand
    patch_call_to(0x4ea44b, 0x57da10, spick5_detour);   // 流言 executor picker -> multi-select
    set_vslot(0x619f08, 0x4cd3f0, mksch5_detour);       // 流言 CreateCommand
    patch_call_to(0x4e96ad, 0x57da10, tpick6_detour);   // 離間 target picker (single, sorted)
    patch_call_to(0x4d7e7f, 0x506200, fpick3_1_detour);   // 奪取 target facility picker
    patch_call_to(0x4f73cf, 0x506200, fpick4_1_detour);   // 燒夷 target facility picker
    patch_call_to(0x4ea33e, 0x57d980, gpick5_1_detour);   // 流言 first force picker
    patch_call_to(0x4eac7f, 0x57d980, gpick5_2_detour);   // 流言 second force picker
    patch_call_to(0x4e455b, 0x57d980, gpick7_1_detour);   // 勸降 target force picker
    patch_call_to(0x4f95ce, 0x57d980, gpick8_1_detour);   // 請求 first target picker
    patch_call_to(0x4f9094, 0x506200, fpick8_2_detour);   // 請求 second target (facility) picker
    patch_call_to(0x4fb68e, 0x57d980, gpick9_1_detour);   // 贈與 target force picker
    patch_call_to(0x4e972b, 0x57da10, spick6_detour);   // 離間 executor picker -> multi-select
    set_vslot(0x619ed8, 0x4cd020, mksch6_detour);       // 離間 CreateCommand
    patch_call_to(0x4d912b, 0x57da10, spick10_detour);  // 偽報 executor picker -> multi-select
    set_vslot(0x619ad0, 0x4c79c0, mksch10_detour);
    patch_call_to(0x4e36cb, 0x57da10, spick11_detour);  // 擾亂
    set_vslot(0x619cb0, 0x4c9f60, mksch11_detour);
    patch_call_to(0x4d8e2e, 0x57da10, spick12_detour);  // 激勵
    set_vslot(0x619aa0, 0x4c7680, mksch12_detour);
    patch_call_to(0x4e810b, 0x57da10, spick13_detour);  // 救援
    set_vslot(0x619d70, 0x4cb570, mksch13_detour);
    patch_call_to(0x4d9b9c, 0x506230, upick10_detour);  // 偽報 target unit picker
    patch_call_to(0x4e40dc, 0x506230, upick11_detour);  // 擾亂
    patch_call_to(0x4d8d2f, 0x506230, upick12_detour);  // 激勵
    patch_call_to(0x4e8adf, 0x506230, upick13_detour);  // 救援
    patch_call_to(0x4e464b, 0x57da10, spick7_detour);   // 勸降 executor picker
    set_vslot(0x619ce0, 0x4ca2a0, mksch7a_detour); set_vslot(0x61948c, 0x4b3ad0, mksch7b_detour);
    patch_call_to(0x4f856b, 0x57da10, spick8_detour);   // 請求 executor picker
    set_vslot(0x61a118, 0x4cfe50, mksch8a_detour); set_vslot(0x61985c, 0x4c2a80, mksch8b_detour);
    patch_call_to(0x4fb77b, 0x57da10, spick9_detour);   // 贈與 executor picker
    set_vslot(0x61a178, 0x4d0b20, mksch9a_detour); set_vslot(0x6198e8, 0x4c47c0, mksch9b_detour);
    LOG("recruit marks installed");
}

// ================= feature: advisor-approved regions first and recoloured in the 探索 region picker =================
// explore dialog: exec [+0xed4], region [+0xed8]; regions: 137 at 0x12480b8 (stride 444) + 50 cities at 0x125db98 (stride 496), name at +0x20
#define RG_BASE 0x12480b8
#define RG_SIZE 444
#define RG_N    137
#define CT_BASE 0x125db98
#define CT_SIZE 496
#define CT_N    50
static unsigned char rgood[RG_N + CT_N];
static volatile int marking_rg;
static DWORD region_at(int i) { return i < RG_N ? RG_BASE + i * RG_SIZE : CT_BASE + (i - RG_N) * CT_SIZE; }
static int region_idx(DWORD a) {
    if (a >= RG_BASE && a < RG_BASE + RG_N * RG_SIZE && (a - RG_BASE) % RG_SIZE == 0) return (a - RG_BASE) / RG_SIZE;
    if (a >= CT_BASE && a < CT_BASE + CT_N * CT_SIZE && (a - CT_BASE) % CT_SIZE == 0) return RG_N + (a - CT_BASE) / CT_SIZE;
    return -1;
}
static int row_hot(DWORD item) {   // is the object behind a list row approved in the picker that is open now?
    if (!item) return 0;
    if (appr_n && appr_has(item)) return 1;
    if (marking && item >= OFF_BASE && item < OFF_BASE + OFF_N * OFF_SIZE && (item - OFF_BASE) % OFF_SIZE == 0) return good[(item - OFF_BASE) / OFF_SIZE];
    int i = marking_rg ? region_idx(item) : -1;
    return i >= 0 && rgood[i];
}
static int verdict_explore(DWORD exec, DWORD rg) {   // 1 good, 0 not, -1 error; game's explore advisor 0x49b160 with show=0
    static __attribute__((aligned(16))) BYTE ctx[0x400];
    if (setjmp(pj)) return -1;
    probing = 1;
    ((ctor_t)0x49a4a0)(ctx, 0, exec, rg);
    int q = ((adv_t)0x49b160)(ctx, 0);
    ((dtor_t)0x49a4d0)(ctx);
    probing = 0;
    return q == 1 ? 1 : q == 3 ? 0 : -1;
}
typedef int (__attribute__((thiscall)) *rpick_t)(DWORD, DWORD, DWORD);
int __attribute__((cdecl, used)) rpick_wrap(DWORD dlg, DWORD a1, DWORD a2) {
    DWORD ex[512]; int n = 0;
    int ne = idle_provider(dlg, 0x1e, ex, 512);                  // idle officers of this city: a region is approved if ANY of them would succeed
    memset(rgood, 0, sizeof rgood);
    for (int i = 0; i < RG_N + CT_N; i++) for (int e = 0; e < ne; e++) if (verdict_explore(ex[e], region_at(i)) == 1) { rgood[i] = 1; n++; break; }
    LOG("rpick dlg=%lx idle=%d good=%d", dlg, ne, n);
    { char s[1500]; int k = 0; for (int i = 0; i < RG_N + CT_N && k < 1400; i++) if (rgood[i]) k += sprintf(s + k, "%s ", (char *)(region_at(i) + 0x20)); LOG("rgood: %s", s); }
    {   // approved regions first, the rest in the game's order
        DWORD c[512], pre[512]; int nc = lst_items(a2, c, 512), np = 0;
        for (int i = 0; i < nc; i++) { int k = region_idx(c[i]); if (k >= 0 && rgood[k]) pre[np++] = c[i]; }
        sort_front(a2, pre, np);
        LOG("region list: %d rows, %d approved", nc, np);
    }
    marking_rg = 1; hot_clear();
    int r = ((rpick_t)0x4f4980)(dlg, a1, a2);
    marking_rg = 0; hot_clear();
    return r;
}
__asm__(".globl _rpick_detour\n_rpick_detour:\n pushl 8(%esp)\n pushl 8(%esp)\n pushl %ecx\n call _rpick_wrap\n addl $12,%esp\n ret $8\n");
extern void rpick_detour(void);

static void watch_advisor(void) {
    static const BYTE e[] = {0xa6,0xb9,0xc1,0x7c,0xb1,0x4e,0xa6,0xb3,0xb1,0xd9,0xc0,0xf2}; // 此舉將有斬獲
    BYTE *p = findpat(e, sizeof e);
    LOG("advisor msg at %p", p);
    if (!p) return;
    DWORD base = ((DWORD)p & ~0xfff) - 0x1000;   // ponytail: assumes cluster spans ~3 pages around the explore msg
    for (int i = 0; i < 4; i++) pg[npg++] = base + i * 0x1000;
    AddVectoredExceptionHandler(1, veh);
    arm();
    LOG("guard armed %lx..%lx", pg[0], pg[npg-1] + 0xfff);
}

// ================= debug: timing-call tracer (IAT hooks; only when tt.on exists) =================
#define TT_N 6
static const DWORD tt_iat[TT_N] = {0x60f4d0, 0x60f114, 0x60f118, 0x60f144, 0x60f23c, 0x60f484};
static const char *tt_name[TT_N] = {"timeGetTime", "Sleep", "SleepEx", "GetTickCount", "QPC", "PeekMessage"};
static DWORD tt_orig[TT_N];
static struct { DWORD api, caller, n, arg; } tt_tab[512]; static int tt_nt; static CRITICAL_SECTION tt_cs; static int tt_cs_ok;
static void tt_hit(int api, DWORD caller, DWORD arg) {
    if (!tt_cs_ok) return;
    EnterCriticalSection(&tt_cs);
    int i; for (i = 0; i < tt_nt; i++) if (tt_tab[i].api == (DWORD)api && tt_tab[i].caller == caller) break;
    if (i == tt_nt && tt_nt < 512) { tt_tab[tt_nt].api = api; tt_tab[tt_nt].caller = caller; tt_tab[tt_nt].n = 0; tt_nt++; }
    if (i < 512) { tt_tab[i].n++; tt_tab[i].arg = arg; }
    LeaveCriticalSection(&tt_cs);
}
static DWORD WINAPI tt_timeGetTime(void) { tt_hit(0, (DWORD)__builtin_return_address(0), 0); return ((DWORD (WINAPI *)(void))tt_orig[0])(); }
static void WINAPI tt_Sleep(DWORD ms) { tt_hit(1, (DWORD)__builtin_return_address(0), ms); ((void (WINAPI *)(DWORD))tt_orig[1])(ms); }
static DWORD WINAPI tt_SleepEx(DWORD ms, BOOL a) { tt_hit(2, (DWORD)__builtin_return_address(0), ms); return ((DWORD (WINAPI *)(DWORD, BOOL))tt_orig[2])(ms, a); }
static DWORD WINAPI tt_GetTickCount(void) { tt_hit(3, (DWORD)__builtin_return_address(0), 0); return ((DWORD (WINAPI *)(void))tt_orig[3])(); }
static BOOL WINAPI tt_QPC(LARGE_INTEGER *q) { tt_hit(4, (DWORD)__builtin_return_address(0), 0); return ((BOOL (WINAPI *)(LARGE_INTEGER *))tt_orig[4])(q); }
static BOOL WINAPI tt_Peek(LPMSG m, HWND h, UINT a, UINT b, UINT c) { tt_hit(5, (DWORD)__builtin_return_address(0), 0); return ((BOOL (WINAPI *)(LPMSG, HWND, UINT, UINT, UINT))tt_orig[5])(m, h, a, b, c); }
static DWORD WINAPI tt_dump(LPVOID p) {
    static DWORD last[512];
    for (;;) {
        Sleep(3000);
        EnterCriticalSection(&tt_cs);
        char b[2000]; int n = 0;
        for (int i = 0; i < tt_nt && n < 1800; i++) if (tt_tab[i].n != last[i]) { n += sprintf(b + n, " %s@%lx:+%lu(a=%lu)", tt_name[tt_tab[i].api], tt_tab[i].caller, tt_tab[i].n - last[i], tt_tab[i].arg); last[i] = tt_tab[i].n; }
        LeaveCriticalSection(&tt_cs);
        if (n) LOG("tt%s", b);
    }
    return 0;
}
static void hook_tt(void) {
    if (GetFileAttributesA("tt.on") == INVALID_FILE_ATTRIBUTES) return;
    InitializeCriticalSection(&tt_cs); tt_cs_ok = 1;
    void *w[TT_N] = {tt_timeGetTime, tt_Sleep, tt_SleepEx, tt_GetTickCount, tt_QPC, tt_Peek};
    for (int i = 0; i < TT_N; i++) { DWORD o; tt_orig[i] = *(DWORD *)tt_iat[i]; VirtualProtect((void *)tt_iat[i], 4, PAGE_READWRITE, &o); *(DWORD *)tt_iat[i] = (DWORD)w[i]; VirtualProtect((void *)tt_iat[i], 4, o, &o); }
    CreateThread(NULL, 0, tt_dump, NULL, 0, NULL);
    LOG("tt tracer installed");
}

// ================= feature: 回合快進 (turn fast-forward) =================
// The game paces everything with timeGetTime/GetTickCount (fixed-step loop at 0x435b40). While the turn is being processed
// (progress phase: timeGetTime is called from 0x53d4fc / 0x53d690) we hand the game a virtual clock running SPD x faster.
// F10 = faster, F9 = slower; the current speed is shown in the window title.
static const int spd_tab[] = {1, 2, 3, 4, 6, 8, 12, 16}; static volatile int spd_i = 3;
static volatile int sh_dirty;   // set when the shadow frame or the label changes; the presenter redraws
static volatile DWORD prog_last; static volatile int cur_scale = 1;
typedef struct { DWORD r0, v0; int sc; } Vclk;
static Vclk vc_t = {0, 0, 1}, vc_g = {0, 0, 1};
static DWORD (WINAPI *real_tgt)(void), (WINAPI *real_gtc)(void);
static DWORD vclk(Vclk *c, DWORD real) {   // ponytail: no lock; clocks are only read by the game thread in practice
    if (c->sc != cur_scale) { c->v0 += (real - c->r0) * c->sc; c->r0 = real; c->sc = cur_scale; }
    return c->v0 + (real - c->r0) * c->sc;
}
// Duels (CIkkiDlg, 0x555190) and tactic close-ups (CZoomInDlg, 0x553550) are modal windows: the map stops ticking under them, so prog_last goes stale.
static volatile int anim_on;   // > 0 while one of them is open
static int spd_want(DWORD now) { return anim_on > 0 || (prog_last && now - prog_last < 700) ? spd_tab[spd_i] : 1; }
static int anim_speed(void) { return anim_on > 0 ? spd_tab[spd_i] : 1; }
static DWORD WINAPI sp_timeGetTime(void) {
    DWORD ra = (DWORD)__builtin_return_address(0), r = real_tgt();
    if (ra == 0x53d4fc || ra == 0x53d690) prog_last = r;
    int want = spd_want(r);
    if (want != cur_scale) { vclk(&vc_t, r); cur_scale = want; }   // re-anchor timeGetTime clock before the switch (vc_g re-anchors lazily)
    return vclk(&vc_t, r);
}
static void anim_run(DWORD fn, DWORD arg, const char *name) {
    DWORD t = real_tgt(); anim_on++;
    ((void (__cdecl *)(DWORD))fn)(arg);
    anim_on--; LOG("%s x%d: %lu ms", name, spd_tab[spd_i], real_tgt() - t);
}
static void __cdecl duel_run(DWORD arg) { anim_run(0x555190, arg, "duel"); }
static void __cdecl zoom_run(DWORD arg) { anim_run(0x553550, arg, "tactic"); }
static DWORD WINAPI sp_GetTickCount(void) { return vclk(&vc_g, real_gtc()); }
static volatile int lab_on; static volatile DWORD lab_until;   // the label sits where windows have their title, so it must not stay on screen
static int lab_want(DWORD now) { if (cur_scale > 1) lab_until = now + 1000; return (int)(lab_until - now) > 0; }
static void spd_title(HWND w) {
    static int shown = -1; int n = spd_tab[spd_i], on = cur_scale > 1;
    int key = n * 2 + on; if (key == shown) return; shown = key;
    wchar_t b[96]; if (n == 1) swprintf(b, L"三國志IXPK"); else swprintf(b, L"三國志IXPK　快進 ×%d%ls", n, on ? L" >>" : L"");
    SetWindowTextW(w, b);
}
static DWORD WINAPI spd_thread(LPVOID p) {
    int up = 0, dn = 0;
    for (;;) {
        Sleep(40);
        HWND w = FindWindowA("KOEI_SAN9WINDOW", NULL); if (!w) continue;
        if (GetForegroundWindow() == w) {
            int u = (GetAsyncKeyState(VK_F10) & 0x8000) != 0, d = (GetAsyncKeyState(VK_F9) & 0x8000) != 0;
            if (u && !up && spd_i < 7) { spd_i++; lab_until = real_gtc() + 2000; sh_dirty = 1; LOG("speed x%d", spd_tab[spd_i]); }
            if (d && !dn && spd_i > 0) { spd_i--; lab_until = real_gtc() + 2000; sh_dirty = 1; LOG("speed x%d", spd_tab[spd_i]); }
            up = u; dn = d;
        }
        int on = lab_want(real_gtc());
        if (on != lab_on) { lab_on = on; sh_dirty = 1; if (!on) InvalidateRect(w, NULL, FALSE); }   // 1024x768 mode draws on the window itself: ask for a repaint
        spd_title(w);
    }
    return 0;
}
// ---- on-screen speed label: the game presents through GDI BitBlt/StretchDIBits; draw the label on the window DC after each present that touches it ----
static BOOL (WINAPI *real_bitblt)(HDC, int, int, int, int, HDC, int, int, DWORD);
static int (WINAPI *real_sdib)(HDC, int, int, int, int, int, int, int, int, const void *, const BITMAPINFO *, UINT, DWORD);
static HWND game_wnd; static HFONT ov_font;
// ---- 1920x1080 mode: the game draws a 1024x768 frame into its window DC. The window becomes a borderless popup covering the screen (GetSystemMetrics = 1536x864 logical at 125% scaling = the 1920x1080 panel); the frame is stretched over the whole window; presents are mapped in and mouse messages are mapped back where the game pumps its queue (PeekMessageA).
#define GW 1024
#define GH 768
static int fit_x, fit_y, fit_w = GW, fit_h = GH;   // current game->window mapping (identity until the window is resized)
static void fit_calc(HWND w) {
    RECT c; if (!GetClientRect(w, &c) || c.right <= 0 || c.bottom <= 0) return;
    fit_x = 0; fit_y = 0; fit_w = c.right; fit_h = c.bottom;   // ponytail: non-4:3 stretch to fill the screen; add a 4:3 letterbox here if wanted
}
static int fit_is_id(void) { return fit_w == GW && fit_h == GH && fit_x == 0 && fit_y == 0; }
static void fit_rect(HWND w, int *x, int *y, int *dw, int *dh) {   // game-space rect -> window-space rect (seamless edges)
    fit_calc(w);
    int X = *x, Y = *y, W = *dw, H = *dh;
    *x = fit_x + X * fit_w / GW; *y = fit_y + Y * fit_h / GH;
    *dw = fit_x + (X + W) * fit_w / GW - *x; *dh = fit_y + (Y + H) * fit_h / GH - *y;
}
// the game runs its own message pump (PeekMessageA): mouse messages are remapped where they leave the queue
static BOOL (WINAPI *real_peek)(LPMSG, HWND, UINT, UINT, UINT);
static BOOL WINAPI sp_peek(LPMSG m, HWND h, UINT a, UINT b, UINT c) {
    BOOL r = real_peek(m, h, a, b, c);
    if (r && game_wnd && m->hwnd == game_wnd && m->message >= WM_MOUSEFIRST && m->message <= WM_MOUSELAST && m->message != WM_MOUSEWHEEL) {
        fit_calc(game_wnd);
        int x = (short)LOWORD(m->lParam), y = (short)HIWORD(m->lParam);
        m->lParam = MAKELPARAM((x - fit_x) * GW / fit_w, (y - fit_y) * GH / fit_h);
    }
    return r;
}
// GetCursorPos (map drag / 建設 cursor code at 0x434560 reads it directly): give the game the same game-space coordinates as the remapped mouse messages
static BOOL (WINAPI *real_getcp)(LPPOINT);
static BOOL WINAPI sp_getcp(LPPOINT p) {
    BOOL r = real_getcp(p);
    if (r && game_wnd) {
        fit_calc(game_wnd);
        POINT o = {0, 0}; ClientToScreen(game_wnd, &o);
        p->x = (p->x - o.x - fit_x) * GW / fit_w; p->y = (p->y - o.y - fit_y) * GH / fit_h;
    }
    return r;
}
static void iat_hook(const char *dll, const char *fn, void *nf, void **of) {   // patch the game exe's own import table (image base 0x400000, PE32)
    BYTE *base = (BYTE *)0x400000;
    DWORD nt = *(DWORD *)(base + 0x3c);
    IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(base + *(DWORD *)(base + nt + 0x80));   // DataDirectory[IMPORT]
    for (; d->Name; d++) {
        if (_stricmp((char *)(base + d->Name), dll)) continue;
        DWORD *iat = (DWORD *)(base + d->FirstThunk), *ilt = (DWORD *)(base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
        for (int i = 0; iat[i]; i++) {
            if (ilt[i] & 0x80000000) continue;
            if (strcmp((char *)((IMAGE_IMPORT_BY_NAME *)(base + ilt[i]))->Name, fn)) continue;
            DWORD o; *of = (void *)iat[i];
            VirtualProtect(&iat[i], 4, PAGE_READWRITE, &o); iat[i] = (DWORD)nf; VirtualProtect(&iat[i], 4, o, &o);
            LOG("iat %s hooked", fn); return;
        }
    }
    LOG("iat %s not found", fn);
}
static void res_fit(HWND w) {   // the game is DPI-unaware: its coordinates are the logical screen (1536x864 at 125% = the 1920x1080 panel)
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    RECT c; GetClientRect(w, &c);
    if (c.right == sw && c.bottom == sh) return;
    SetClassLongA(w, GCL_HBRBACKGROUND, (LONG)GetStockObject(BLACK_BRUSH));
    SetWindowLongA(w, GWL_STYLE, WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN);
    SetWindowPos(w, HWND_TOP, 0, 0, sw, sh, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    SetForegroundWindow(w);
    RECT all = {0, 0, sw, sh}; HDC dc = GetDC(w); FillRect(dc, &all, (HBRUSH)GetStockObject(BLACK_BRUSH)); ReleaseDC(w, dc);   // clear stale pixels in the bars
    LOG("window -> %dx%d (screen)", sw, sh);
}
#define OV_X 108
#define OV_Y 66
#define OV_W 150
#define OV_H 22
static void draw_label(HDC dc, int x, int y, int w, int h) {   // (x,y,w,h): the rectangle just presented
    int n = spd_tab[spd_i]; if (!lab_on) return;
    if (x > OV_X + OV_W || x + w < OV_X || y > OV_Y + OV_H || y + h < OV_Y) return;
    if (!ov_font) ov_font = CreateFontW(16, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"MS Gothic");
    int sv = SaveDC(dc);
    int cx = x, cy = y, cw = w, ch = h; fit_rect(game_wnd, &cx, &cy, &cw, &ch);
    IntersectClipRect(dc, cx, cy, cx + cw, cy + ch);
    SelectObject(dc, ov_font); SetBkColor(dc, RGB(20, 20, 30)); SetTextColor(dc, cur_scale > 1 ? RGB(255, 220, 80) : RGB(200, 200, 200));
    wchar_t b[48]; int l = swprintf(b, L" 快進 ×%d %ls", n, cur_scale > 1 ? L"▶▶" : L"  ");
    int lx = OV_X, ly = OV_Y, lw = OV_W, lh = OV_H; fit_rect(game_wnd, &lx, &ly, &lw, &lh);
    RECT r = {lx, ly, lx + lw, ly + lh};
    ExtTextOutW(dc, lx, ly + 2, ETO_OPAQUE | ETO_CLIPPED, &r, b, l, NULL);
    RestoreDC(dc, sv);
}
static int ov_is_game(HDC dc) { if (!game_wnd) game_wnd = FindWindowA("KOEI_SAN9WINDOW", NULL); return game_wnd && WindowFromDC(dc) == game_wnd; }
// ---- recolour the text of approved rows to HOT_COLOR inside the pixels the game is about to present (client coords: dest rect (dx,dy,dw,dh), source origin (sx,sy)) ----
static void pix_get(const BYTE *px, int bpp, int rgb565, int *r, int *g, int *b) {
    if (bpp == 16) { WORD v = *(const WORD *)px; if (rgb565) { *r = (v >> 11) << 3; *g = ((v >> 5) & 63) << 2; } else { *r = ((v >> 10) & 31) << 3; *g = ((v >> 5) & 31) << 3; } *b = (v & 31) << 3; }
    else { *b = px[0]; *g = px[1]; *r = px[2]; }
}
static void pix_put(BYTE *px, int bpp, int rgb565, int r, int g, int b) {
    if (bpp == 16) *(WORD *)px = rgb565 ? (WORD)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)) : (WORD)(((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3));
    else { px[0] = (BYTE)b; px[1] = (BYTE)g; px[2] = (BYTE)r; }
}
static int pix_band(const BYTE *px, int bpp, int rgb565) {   // part of the selection bar: gold, or already turned blue
    int r, g, b; pix_get(px, bpp, rgb565, &r, &g, &b); return (r > 56 || b > 56) && abs(r - b) > 28;
}
static void recolor_pix(BYTE *px, int bpp, int rgb565, int band) {
    int r, g, b; pix_get(px, bpp, rgb565, &r, &g, &b);
    if (band) { if (r - b > 28) pix_put(px, bpp, rgb565, b, g * 3 / 4, r); return; }   // selected row: gold bar -> blue bar, the text keeps the game's colour
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    if (mx < 96 || abs(r - g) > 28 || abs(g - b) > 28) return;   // not (grey) text pixel
    pix_put(px, bpp, rgb565, GetRValue(HOT_COLOR) * mx / 255, GetGValue(HOT_COLOR) * mx / 255, GetBValue(HOT_COLOR) * mx / 255);
}
static void hot_refresh(void) {   // row objects are reused when the list scrolls: ask each one where it is NOW
    for (int i = 0; i < hot_rows_n; ) {
        DWORD obj = hot_rows[i].obj; int rc[4] = {0, 0, 0, 0}, ok = 0;
        if (obj && !IsBadReadPtr((void *)obj, 8)) { DWORD *vt = *(DWORD **)obj; if (!IsBadReadPtr(vt, 32) && !setjmp(pj)) { probing = 1; ((void (__attribute__((thiscall)) *)(DWORD, int *))vt[7])(obj, rc); probing = 0; ok = rc[2] - rc[0] >= 100 && rc[3] - rc[1] >= 8 && rc[3] - rc[1] <= 60; } }
        if (ok) { hot_rows[i].l = rc[0]; hot_rows[i].t = rc[1]; hot_rows[i].r = rc[2]; hot_rows[i].b = rc[3]; i++; } else hot_rows[i] = hot_rows[--hot_rows_n];
    }
}
static void recolor_rows(BYTE *bits, int bpp, int width, int height, int topdown, int rgb565, int dx, int dy, int dw, int dh, int sx, int sy) {
    if (!hot_rows_n || !bits || (bpp != 16 && bpp != 24 && bpp != 32)) return;
    hot_refresh();
    int pitch = ((width * bpp + 31) / 32) * 4, bytes = bpp / 8;
    for (int i = 0; i < hot_rows_n; i++) {
        int x0 = hot_rows[i].l > dx ? hot_rows[i].l : dx, x1 = hot_rows[i].r < dx + dw ? hot_rows[i].r : dx + dw;
        int y0 = hot_rows[i].t > dy ? hot_rows[i].t : dy, y1 = hot_rows[i].b < dy + dh ? hot_rows[i].b : dy + dh;
        int band = 0, all = 0;
        for (int pass = 0; pass < 2; pass++) {   // first pass: is this the selected row?
            for (int y = y0; y < y1; y++) {
                int row = sy + (y - dy); if (row < 0 || row >= height) continue;
                BYTE *line = bits + (topdown ? row : height - 1 - row) * pitch;
                for (int x = x0; x < x1; x++) {
                    int col = sx + (x - dx); if (col < 0 || col >= width) continue;
                    if (pass) recolor_pix(line + col * bytes, bpp, rgb565, band); else { all++; band += pix_band(line + col * bytes, bpp, rgb565); }
                }
            }
            if (!pass) band = band * 2 > all;
        }
    }
}
static void recolor_for_blt(HDC s, int dx, int dy, int dw, int dh, int sx, int sy) {
    if (!hot_rows_n) return;
    HBITMAP hb = (HBITMAP)GetCurrentObject(s, OBJ_BITMAP); DIBSECTION ds;
    if (!hb || GetObject(hb, sizeof ds, &ds) < (int)sizeof(BITMAP) || !ds.dsBm.bmBits) return;
    static int dbg; if (dbg < 6) { dbg++; LOG("recolor via BitBlt: bpp=%d %dx%d topdown=%d comp=%lu", ds.dsBm.bmBitsPixel, (int)ds.dsBm.bmWidth, (int)ds.dsBm.bmHeight, ds.dsBmih.biHeight < 0, ds.dsBmih.biCompression); }
    recolor_rows(ds.dsBm.bmBits, ds.dsBm.bmBitsPixel, ds.dsBm.bmWidth, ds.dsBm.bmHeight, ds.dsBmih.biHeight < 0, ds.dsBmih.biCompression == BI_BITFIELDS && ds.dsBitfields[1] == 0x07e0, dx, dy, dw, dh, sx, sy);
}
static void recolor_for_dib(const void *p, const BITMAPINFO *bi, int dx, int dy, int dw, int dh, int sx, int sy) {
    if (!hot_rows_n || !p || !bi) return;
    int w = bi->bmiHeader.biWidth, h = bi->bmiHeader.biHeight < 0 ? -bi->bmiHeader.biHeight : bi->bmiHeader.biHeight;
    static int dbg; if (dbg < 6) { dbg++; LOG("recolor via StretchDIBits: bpp=%d %dx%d topdown=%d comp=%lu", bi->bmiHeader.biBitCount, w, h, bi->bmiHeader.biHeight < 0, bi->bmiHeader.biCompression); }
    recolor_rows((BYTE *)p, bi->bmiHeader.biBitCount, w, h, bi->bmiHeader.biHeight < 0, bi->bmiHeader.biCompression == BI_BITFIELDS && *(DWORD *)bi->bmiColors == 0xf800, dx, dy, dw, dh, sx, sy);
}
// ---- shadow frame: the game repaints only changed rectangles. Stretching each rectangle on its own samples static pixels at a different phase depending on how the frame was split, which shows as jitter. So the 1024x768 frame is kept in memory (exact copies of the game's blits) and stretched as one piece by a presenter thread.
static HDC sh_dc; static CRITICAL_SECTION sh_cs; static volatile int sh_on;
static DWORD *sh_px;                     // shadow frame bits (GW x GH, 0x00RRGGBB, top-down DIB)
static void shadow_init(HWND w) {
    BITMAPINFO bi; memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = GW; bi.bmiHeader.biHeight = -GH;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    HDC wd = GetDC(w); sh_dc = CreateCompatibleDC(wd);
    HBITMAP bm = CreateDIBSection(wd, &bi, DIB_RGB_COLORS, (void **)&sh_px, NULL, 0); ReleaseDC(w, wd);
    SelectObject(sh_dc, bm); memset(sh_px, 0, GW * GH * 4);
    InitializeCriticalSection(&sh_cs);
}
// sharp bilinear: bilinear interpolation whose transitions are squeezed into one output pixel, so pixel edges stay crisp and even
static int tab_x0[4096], tab_x1[4096], tab_xw[4096], tab_y0[4096], tab_y1[4096], tab_yw[4096];
static int tab_w, tab_h;
static void axis_tab(int n_out, int n_in, int *i0, int *i1, int *wt) {
    double sc = (double)n_out / n_in;
    for (int o = 0; o < n_out; o++) {
        double u = (o + 0.5) / sc - 0.5;
        int f = (int)floor(u); double t = u - f;
        double tt = (t - 0.5) * sc + 0.5;
        if (tt < 0) tt = 0; if (tt > 1) tt = 1;
        int a = f < 0 ? 0 : f >= n_in ? n_in - 1 : f;
        int b = f + 1 < 0 ? 0 : f + 1 >= n_in ? n_in - 1 : f + 1;
        i0[o] = a; i1[o] = b; wt[o] = (int)(tt * 256 + 0.5);
    }
}
static void sharp_scale(const DWORD *src, DWORD *dst, int ow, int oh) {
    for (int oy = 0; oy < oh; oy++) {
        const DWORD *r0 = src + tab_y0[oy] * GW, *r1 = src + tab_y1[oy] * GW;
        int wy = tab_yw[oy];
        DWORD *d = dst + oy * ow;
        for (int ox = 0; ox < ow; ox++) {
            DWORD a = r0[tab_x0[ox]], b = r0[tab_x1[ox]], c = r1[tab_x0[ox]], e = r1[tab_x1[ox]];
            int wx = tab_xw[ox]; DWORD o = 0;
            for (int sh = 0; sh < 24; sh += 8) {
                int pa = (a >> sh) & 255, pb = (b >> sh) & 255, pc = (c >> sh) & 255, pe = (e >> sh) & 255;
                int top = (pa * (256 - wx) + pb * wx) >> 8, bot = (pc * (256 - wx) + pe * wx) >> 8;
                o |= (DWORD)(((top * (256 - wy) + bot * wy) >> 8)) << sh;
            }
            d[ox] = o;
        }
    }
}
// ---- FSR 1.0 presenter (D3D11): EASU into an intermediate texture, RCAS into the swap chain. Falls back to the CPU path if D3D11 is unavailable.
typedef HRESULT (WINAPI *PFN_D3D11CDSC)(IDXGIAdapter *, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL *, UINT, UINT, const DXGI_SWAP_CHAIN_DESC *, IDXGISwapChain **, ID3D11Device **, D3D_FEATURE_LEVEL *, ID3D11DeviceContext **);
typedef HRESULT (WINAPI *PFN_D3DCompile)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO *, ID3DInclude *, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob **, ID3DBlob **);
typedef struct { float in_[4], out_[4], fit_[4]; } GpuCb;
static ID3D11Device *g_dev; static ID3D11DeviceContext *g_ctx; static IDXGISwapChain *g_sc;
static ID3D11Texture2D *g_src, *g_easu; static ID3D11ShaderResourceView *g_srcV, *g_easuV; static ID3D11RenderTargetView *g_easuR, *g_backR;
static ID3D11VertexShader *g_vs; static ID3D11PixelShader *g_psE, *g_psR; static ID3D11SamplerState *g_samp; static ID3D11Buffer *g_cb;
static HDC snap_dc; static DWORD *snap_px;   // CPU copy of the 1024x768 frame; the speed label is drawn into it
static int g_ew, g_eh, g_bw, g_bh;
static PFN_D3DCompile g_comp;
static ID3DBlob *gpu_blob(const char *entry, const char *target) {
    ID3DBlob *b = NULL, *err = NULL;
    HRESULT hr = g_comp(fsr_src, strlen(fsr_src), "fsr_pass", NULL, NULL, entry, target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &b, &err);
    if (FAILED(hr) || !b) { LOG("FSR shader %s failed hr=%08lx: %.400s", entry, (unsigned long)hr, err ? (const char *)ID3D10Blob_GetBufferPointer(err) : "?"); return NULL; }
    return b;
}
static ID3D11Texture2D *gpu_tex(int w, int h, DXGI_FORMAT f, UINT bind) {
    D3D11_TEXTURE2D_DESC td; memset(&td, 0, sizeof td);
    td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1; td.Format = f; td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = bind;
    ID3D11Texture2D *t = NULL; ID3D11Device_CreateTexture2D(g_dev, &td, NULL, &t); return t;
}
static int gpu_init(HWND w) {
    HMODULE d3d = LoadLibraryA("d3d11.dll"), cmp = LoadLibraryA("d3dcompiler_47.dll");
    if (!d3d || !cmp) return 0;
    PFN_D3D11CDSC cdsc = (PFN_D3D11CDSC)GetProcAddress(d3d, "D3D11CreateDeviceAndSwapChain");
    g_comp = (PFN_D3DCompile)GetProcAddress(cmp, "D3DCompile");
    if (!cdsc || !g_comp) return 0;
    RECT c; GetClientRect(w, &c);
    DXGI_SWAP_CHAIN_DESC sd; memset(&sd, 0, sizeof sd);
    sd.BufferCount = 2; sd.BufferDesc.Width = c.right; sd.BufferDesc.Height = c.bottom; sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.OutputWindow = w; sd.SampleDesc.Count = 1; sd.Windowed = TRUE; sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    D3D_FEATURE_LEVEL want[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0}, got;
    HRESULT hr = cdsc(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, want, 3, D3D11_SDK_VERSION, &sd, &g_sc, &g_dev, &got, &g_ctx);
    if (FAILED(hr)) { LOG("D3D11 device failed hr=%08lx", (unsigned long)hr); return 0; }
    ID3DBlob *bv = gpu_blob("VS", "vs_5_0"), *be = gpu_blob("PS_EASU", "ps_5_0"), *br = gpu_blob("PS_RCAS", "ps_5_0");
    if (!bv || !be || !br) return 0;
    ID3D11Device_CreateVertexShader(g_dev, ID3D10Blob_GetBufferPointer(bv), ID3D10Blob_GetBufferSize(bv), NULL, &g_vs);
    ID3D11Device_CreatePixelShader(g_dev, ID3D10Blob_GetBufferPointer(be), ID3D10Blob_GetBufferSize(be), NULL, &g_psE);
    ID3D11Device_CreatePixelShader(g_dev, ID3D10Blob_GetBufferPointer(br), ID3D10Blob_GetBufferSize(br), NULL, &g_psR);
    g_src = gpu_tex(GW, GH, DXGI_FORMAT_B8G8R8A8_UNORM, D3D11_BIND_SHADER_RESOURCE);
    ID3D11Device_CreateShaderResourceView(g_dev, (ID3D11Resource *)g_src, NULL, &g_srcV);
    D3D11_SAMPLER_DESC sm; memset(&sm, 0, sizeof sm);
    sm.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; sm.MaxLOD = D3D11_FLOAT32_MAX;
    ID3D11Device_CreateSamplerState(g_dev, &sm, &g_samp);
    D3D11_BUFFER_DESC bd; memset(&bd, 0, sizeof bd);
    bd.ByteWidth = sizeof(GpuCb); bd.Usage = D3D11_USAGE_DEFAULT; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    ID3D11Device_CreateBuffer(g_dev, &bd, NULL, &g_cb);
    BITMAPINFO bi; memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = GW; bi.bmiHeader.biHeight = -GH;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    snap_dc = CreateCompatibleDC(NULL);
    SelectObject(snap_dc, CreateDIBSection(snap_dc, &bi, DIB_RGB_COLORS, (void **)&snap_px, NULL, 0));
    LOG("FSR presenter on (feature level %x)", (unsigned)got);
    return 1;
}
// the speed label in game coordinates, drawn into the CPU copy (the GPU path scales it with the frame)
static void label_raw(HDC dc) {
    int n = spd_tab[spd_i]; if (!lab_on) return;
    if (!ov_font) ov_font = CreateFontW(16, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"MS Gothic");
    SelectObject(dc, ov_font); SetBkColor(dc, RGB(20, 20, 30)); SetTextColor(dc, cur_scale > 1 ? RGB(255, 220, 80) : RGB(200, 200, 200));
    wchar_t b[48]; int l = swprintf(b, L" 快進 ×%d %ls", n, cur_scale > 1 ? L"▶▶" : L"  ");
    RECT r = {OV_X, OV_Y, OV_X + OV_W, OV_Y + OV_H};
    ExtTextOutW(dc, OV_X, OV_Y + 2, ETO_OPAQUE | ETO_CLIPPED, &r, b, l, NULL);
}
static void gpu_resize(int cw, int ch, int fw, int fh) {
    if (cw != g_bw || ch != g_bh) {
        ID3D11DeviceContext_OMSetRenderTargets(g_ctx, 0, NULL, NULL);
        if (g_backR) { ID3D11RenderTargetView_Release(g_backR); g_backR = NULL; }
        IDXGISwapChain_ResizeBuffers(g_sc, 0, cw, ch, DXGI_FORMAT_UNKNOWN, 0);
        ID3D11Texture2D *bb = NULL;
        IDXGISwapChain_GetBuffer(g_sc, 0, &IID_ID3D11Texture2D_, (void **)&bb);
        ID3D11Device_CreateRenderTargetView(g_dev, (ID3D11Resource *)bb, NULL, &g_backR);
        ID3D11Texture2D_Release(bb);
        g_bw = cw; g_bh = ch;
    }
    if (fw != g_ew || fh != g_eh) {
        if (g_easuR) { ID3D11RenderTargetView_Release(g_easuR); g_easuR = NULL; }
        if (g_easuV) { ID3D11ShaderResourceView_Release(g_easuV); g_easuV = NULL; }
        if (g_easu) { ID3D11Texture2D_Release(g_easu); g_easu = NULL; }
        g_easu = gpu_tex(fw, fh, DXGI_FORMAT_R8G8B8A8_UNORM, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE);
        ID3D11Device_CreateRenderTargetView(g_dev, (ID3D11Resource *)g_easu, NULL, &g_easuR);
        ID3D11Device_CreateShaderResourceView(g_dev, (ID3D11Resource *)g_easu, NULL, &g_easuV);
        g_ew = fw; g_eh = fh;
    }
}
static void gpu_loop(void) {
    ID3D11ShaderResourceView *nul[2] = {NULL, NULL};
    FLOAT black[4] = {0, 0, 0, 1};
    for (;;) {
        Sleep(16);
        if (!sh_dirty || !game_wnd) continue;
        sh_dirty = 0;
        RECT c; GetClientRect(game_wnd, &c);
        fit_calc(game_wnd);                       // picture rect = whole client (full fill)
        gpu_resize(c.right, c.bottom, fit_w, fit_h);
        EnterCriticalSection(&sh_cs); memcpy(snap_px, sh_px, GW * GH * 4); LeaveCriticalSection(&sh_cs);
        label_raw(snap_dc);
        ID3D11DeviceContext_UpdateSubresource(g_ctx, (ID3D11Resource *)g_src, 0, NULL, snap_px, GW * 4, 0);
        GpuCb cb = {{(float)GW, (float)GH, (float)GW, (float)GH}, {(float)fit_w, (float)fit_h, 0.2f, 0}, {(float)fit_x, (float)fit_y, 0, 0}};
        ID3D11DeviceContext_UpdateSubresource(g_ctx, (ID3D11Resource *)g_cb, 0, NULL, &cb, 0, 0);
        ID3D11DeviceContext_IASetPrimitiveTopology(g_ctx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ID3D11DeviceContext_IASetInputLayout(g_ctx, NULL);
        ID3D11DeviceContext_VSSetShader(g_ctx, g_vs, NULL, 0);
        ID3D11DeviceContext_PSSetSamplers(g_ctx, 0, 1, &g_samp);
        ID3D11DeviceContext_PSSetConstantBuffers(g_ctx, 0, 1, &g_cb);
        // pass 1: EASU into easuTex
        ID3D11DeviceContext_OMSetRenderTargets(g_ctx, 1, &g_easuR, NULL);
        D3D11_VIEWPORT vp = {0, 0, (FLOAT)fit_w, (FLOAT)fit_h, 0, 1};
        ID3D11DeviceContext_RSSetViewports(g_ctx, 1, &vp);
        ID3D11DeviceContext_PSSetShader(g_ctx, g_psE, NULL, 0);
        ID3D11DeviceContext_PSSetShaderResources(g_ctx, 0, 1, &g_srcV);
        ID3D11DeviceContext_Draw(g_ctx, 3, 0);
        // pass 2: RCAS into the back buffer
        ID3D11DeviceContext_OMSetRenderTargets(g_ctx, 1, &g_backR, NULL);
        ID3D11DeviceContext_ClearRenderTargetView(g_ctx, g_backR, black);
        vp.TopLeftX = (FLOAT)fit_x; vp.TopLeftY = (FLOAT)fit_y;
        ID3D11DeviceContext_RSSetViewports(g_ctx, 1, &vp);
        ID3D11DeviceContext_PSSetShader(g_ctx, g_psR, NULL, 0);
        ID3D11DeviceContext_PSSetShaderResources(g_ctx, 1, 1, &g_easuV);
        ID3D11DeviceContext_Draw(g_ctx, 3, 0);
        ID3D11DeviceContext_PSSetShaderResources(g_ctx, 0, 2, nul);
        IDXGISwapChain_Present(g_sc, 1, 0);
    }
}
static DWORD WINAPI present_thread(LPVOID p) {
    if (gpu_init(game_wnd)) { gpu_loop(); return 0; }
    static DWORD *snap, *out; static HDC out_dc; static HBITMAP out_bm;
    snap = malloc(GW * GH * 4);
    if (!out_dc) out_dc = CreateCompatibleDC(NULL);
    for (;;) {
        Sleep(16);
        if (!sh_dirty || !game_wnd || !sh_px) continue;
        sh_dirty = 0;
        fit_calc(game_wnd);
        int fw = fit_w, fh = fit_h;
        if (fw <= 0 || fh <= 0) continue;
        if (fw != tab_w || fh != tab_h) {
            axis_tab(fw, GW, tab_x0, tab_x1, tab_xw); axis_tab(fh, GH, tab_y0, tab_y1, tab_yw);
            BITMAPINFO bi; memset(&bi, 0, sizeof bi);
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = fw; bi.bmiHeader.biHeight = -fh;
            bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
            HDC wd = GetDC(game_wnd); HBITMAP nb = CreateDIBSection(wd, &bi, DIB_RGB_COLORS, (void **)&out, NULL, 0); ReleaseDC(game_wnd, wd);
            if (out_bm) DeleteObject(out_bm);
            out_bm = nb; SelectObject(out_dc, out_bm);
            tab_w = fw; tab_h = fh;
        }
        EnterCriticalSection(&sh_cs); memcpy(snap, sh_px, GW * GH * 4); LeaveCriticalSection(&sh_cs);
        sharp_scale(snap, out, fw, fh);
        // the label is drawn into the same buffer, so the screen never shows the frame without it
        SetViewportOrgEx(out_dc, -fit_x, -fit_y, NULL);
        draw_label(out_dc, 0, 0, GW, GH);
        SetViewportOrgEx(out_dc, 0, 0, NULL);
        HDC wd = GetDC(game_wnd);
        BitBlt(wd, fit_x, fit_y, fw, fh, out_dc, 0, 0, SRCCOPY);
        ReleaseDC(game_wnd, wd);
    }
    return 0;
}
static BOOL WINAPI sp_BitBlt(HDC d, int x, int y, int w, int h, HDC s, int sx, int sy, DWORD op) {
    int game = ov_is_game(d);
    if (hot_rows_n && game) recolor_for_blt(s, x, y, w, h, sx, sy);
    if (game && sh_on) {
        EnterCriticalSection(&sh_cs);
        BOOL r = real_bitblt(sh_dc, x, y, w, h, s, sx, sy, op);
        LeaveCriticalSection(&sh_cs);
        sh_dirty = 1;
        return r;
    }
    BOOL r;
    if (game) fit_calc(game_wnd);
    if (game && !fit_is_id()) {
        int dx = x, dy = y, dw = w, dh = h; fit_rect(game_wnd, &dx, &dy, &dw, &dh);
        int sv = SaveDC(d); IntersectClipRect(d, fit_x, fit_y, fit_x + fit_w, fit_y + fit_h);
        SetStretchBltMode(d, COLORONCOLOR);
        r = StretchBlt(d, dx, dy, dw, dh, s, sx, sy, w, h, op);
        RestoreDC(d, sv);
    } else r = real_bitblt(d, x, y, w, h, s, sx, sy, op);
    if (game) draw_label(d, x, y, w, h);
    return r;
}
static int WINAPI sp_SDIB(HDC d, int x, int y, int w, int h, int a, int b, int c, int e, const void *p, const BITMAPINFO *bi, UINT u, DWORD op) {
    int game = ov_is_game(d);
    if (hot_rows_n && game) recolor_for_dib(p, bi, x, y, w, h, a, b);
    if (game && sh_on) {
        EnterCriticalSection(&sh_cs);
        int r = real_sdib(sh_dc, x, y, w, h, a, b, c, e, p, bi, u, op);
        LeaveCriticalSection(&sh_cs);
        sh_dirty = 1;
        return r;
    }
    int dx = x, dy = y, dw = w, dh = h;
    int sv = 0;
    if (game) { fit_calc(game_wnd); if (!fit_is_id()) { fit_rect(game_wnd, &dx, &dy, &dw, &dh); sv = SaveDC(d); IntersectClipRect(d, fit_x, fit_y, fit_x + fit_w, fit_y + fit_h); } }
    int r = real_sdib(d, dx, dy, dw, dh, a, b, c, e, p, bi, u, op);
    if (sv) RestoreDC(d, sv);
    if (game) draw_label(d, x, y, w, h);
    return r;
}
static void hook_overlay(void) {
    static int done; if (done) return; done = 1;   // called by both the speed and the 1080 features
    DWORD o; DWORD *bb = (DWORD *)0x60f068, *sd = (DWORD *)0x60f070;
    real_bitblt = (void *)*bb; real_sdib = (void *)*sd;
    VirtualProtect(bb, 4, PAGE_READWRITE, &o); *bb = (DWORD)sp_BitBlt; VirtualProtect(bb, 4, o, &o);
    VirtualProtect(sd, 4, PAGE_READWRITE, &o); *sd = (DWORD)sp_SDIB; VirtualProtect(sd, 4, o, &o);
    LOG("overlay hook installed");
}
static DWORD WINAPI res_thread(LPVOID p) {
    for (;;) {
        Sleep(100);
        HWND w = FindWindowA("KOEI_SAN9WINDOW", NULL); if (!w) continue;
        res_fit(w);   // the game may resize itself again, so keep checking
    }
    return 0;
}
static void hook_res(void) {   // ponytail: on by default; touch no_1080.on to keep the game's own 1024x768 window
    if (GetFileAttributesA("no_1080.on") != INVALID_FILE_ATTRIBUTES) return;
    game_wnd = FindWindowA("KOEI_SAN9WINDOW", NULL);
    iat_hook("USER32.dll", "PeekMessageA", sp_peek, (void **)&real_peek);
    iat_hook("USER32.dll", "GetCursorPos", sp_getcp, (void **)&real_getcp);
    hook_overlay();
    shadow_init(game_wnd);
    sh_on = 1;
    CreateThread(NULL, 0, present_thread, NULL, 0, NULL);
    CreateThread(NULL, 0, res_thread, NULL, 0, NULL);
    LOG("1920x1080 mode on");
}

// ---- advisor-approved list rows: remember which visible rows are approved and where they are on screen (the row labels are set by 0x578f30, then the row's sprite object comes from 0x5cbdc0) ----
int __attribute__((cdecl, used)) pal_fix(const char *text, int color, DWORD lbl) {   // runs on every label text set; only notes whether this text is an approved row
    hot_pending = row_hot(cur_row_item);
    return color;
}
__asm__(".globl _pal_detour\n_pal_detour:\n pushl %ecx\n pushl %ecx\n pushl 16(%esp)\n pushl 16(%esp)\n call _pal_fix\n addl $12,%esp\n popl %ecx\n movl %eax,8(%esp)\n movl 8(%esp),%eax\n pushl %ebx\n pushl $0x578f35\n ret\n");
extern void pal_detour(void);
// row formatter 0x57e0d0(this=list, out CString*, row index): remember which item (officer / facility / force / region object) the row about to be set belongs to
typedef DWORD (__attribute__((thiscall)) *item_at_t)(DWORD, int);
void __attribute__((cdecl, used)) fmt_note(DWORD list, int idx) {
    cur_row_item = 0;
    if ((!appr_n && !marking && !marking_rg) || IsBadReadPtr((void *)(list + 0x154), 4)) return;
    if (setjmp(pj)) return;
    probing = 1; cur_row_item = ((item_at_t)0x578300)(list + 0x154, idx); probing = 0;
}
static BYTE tramp_fmt[24]; BYTE *tramp_fmt_p = tramp_fmt;
__asm__(".globl _fmt_detour\n_fmt_detour:\n pushl %ecx\n pushl 12(%esp)\n pushl %ecx\n call _fmt_note\n addl $8,%esp\n popl %ecx\n jmp *_tramp_fmt_p\n");
extern void fmt_detour(void);
static BYTE tramp_row[16]; BYTE *tramp_row_p = tramp_row;
DWORD __attribute__((cdecl, used)) rowobj_after(DWORD obj) {   // 0x5cbdc0 returned the row's sprite object: its rect (vslot 7) is where the row is drawn
    int p = hot_pending; hot_pending = -1;
    if (p < 0 || !obj || IsBadReadPtr((void *)obj, 8)) return obj;
    static __attribute__((aligned(16))) int rc[8]; memset(rc, 0, sizeof rc);
    DWORD *vt = *(DWORD **)obj;
    if (IsBadReadPtr(vt, 32)) return obj;
    if (setjmp(pj)) return obj;
    probing = 1; ((void (__attribute__((thiscall)) *)(DWORD, int *))vt[7])(obj, rc); probing = 0;
    if (rc[2] - rc[0] < 100 || rc[3] - rc[1] < 8 || rc[3] - rc[1] > 60) return obj;   // not a list row
    for (int i = 0; i < hot_rows_n; i++) if (hot_rows[i].obj == obj) {
        if (p) { hot_rows[i].l = rc[0]; hot_rows[i].t = rc[1]; hot_rows[i].r = rc[2]; hot_rows[i].b = rc[3]; } else hot_rows[i] = hot_rows[--hot_rows_n];
        return obj;
    }
    if (p && hot_rows_n < HR_MAX) { Hrect *h = &hot_rows[hot_rows_n++]; h->obj = obj; h->l = rc[0]; h->t = rc[1]; h->r = rc[2]; h->b = rc[3]; }
    return obj;
}
__asm__(".globl _rowobj_detour\n_rowobj_detour:\n pushl 4(%esp)\n call *_tramp_row_p\n pushl %eax\n call _rowobj_after\n addl $4,%esp\n ret $4\n");
extern void rowobj_detour(void);
static void hook_pal(void) {
    BYTE *f = (BYTE *)0x578f30; static const BYTE exp[] = {0x8b, 0x44, 0x24, 0x08, 0x53};
    BYTE *g = (BYTE *)0x5cbdc0; static const BYTE exp2[] = {0x53, 0x56, 0x57, 0x33, 0xf6, 0x56};
    BYTE *h = (BYTE *)0x57e0d0; static const BYTE exp3[] = {0x6a, 0xff, 0x68, 0x80, 0x65, 0x60, 0x00};
    if (memcmp(f, exp, 5) || memcmp(g, exp2, 6) || memcmp(h, exp3, 7)) { LOG("hook_pal: prologue mismatch"); return; }
    DWORD o;
    VirtualProtect(tramp_fmt, 24, PAGE_EXECUTE_READWRITE, &o);
    memcpy(tramp_fmt, exp3, 7); tramp_fmt[7] = 0xe9; *(DWORD *)(tramp_fmt + 8) = 0x57e0d7 - (DWORD)(tramp_fmt + 12);
    VirtualProtect(h, 7, PAGE_EXECUTE_READWRITE, &o);
    h[0] = 0xe9; *(DWORD *)(h + 1) = (DWORD)fmt_detour - (DWORD)(h + 5); h[5] = h[6] = 0x90;
    VirtualProtect(h, 7, o, &o);
    VirtualProtect(tramp_row, 16, PAGE_EXECUTE_READWRITE, &o);
    memcpy(tramp_row, exp2, 6); tramp_row[6] = 0xe9; *(DWORD *)(tramp_row + 7) = 0x5cbdc6 - (DWORD)(tramp_row + 11);
    VirtualProtect(f, 5, PAGE_EXECUTE_READWRITE, &o);
    f[0] = 0xe9; *(DWORD *)(f + 1) = (DWORD)pal_detour - (DWORD)(f + 5);
    VirtualProtect(f, 5, o, &o);
    VirtualProtect(g, 6, PAGE_EXECUTE_READWRITE, &o);
    g[0] = 0xe9; *(DWORD *)(g + 1) = (DWORD)rowobj_detour - (DWORD)(g + 5); g[5] = 0x90;
    VirtualProtect(g, 6, o, &o);
    LOG("row hooks installed");
}


// ---- debug probe: which dialog owns which executor-picker site (probe_sites.on) ----
int __attribute__((cdecl, used)) psite_wrap(DWORD site, DWORD dlg, DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6) {
    LOG("probe exec-picker site %lx dlg=%lx", site, dlg);
    return ((pick_t)0x57da10)(a1, a2, a3, a4, a5, a6);
}
#define PSITE_STUB(N, SITE) __asm__(".globl _psite" #N "_detour" "\n" "_psite" #N "_detour:" "\n" \
    " pushl 24(%esp)" "\n" " pushl 24(%esp)" "\n" " pushl 24(%esp)" "\n" " pushl 24(%esp)" "\n" " pushl 24(%esp)" "\n" " pushl 24(%esp)" "\n" \
    " pushl %esi" "\n" " pushl $" #SITE "\n" " call _psite_wrap" "\n" " addl $32,%esp" "\n" " ret" "\n"); \
    extern void psite##N##_detour(void);
PSITE_STUB(0, 0x4d8e2e)
PSITE_STUB(1, 0x4d912b)
PSITE_STUB(2, 0x4da97b)
PSITE_STUB(3, 0x4e36cb)
PSITE_STUB(4, 0x4e810b)
PSITE_STUB(5, 0x4fa6b9)
static void hook_psites(void) {
    if (GetFileAttributesA("probe_sites.on") == INVALID_FILE_ATTRIBUTES) return;
    patch_call_to(0x4d8e2e, 0x57da10, psite0_detour); patch_call_to(0x4d912b, 0x57da10, psite1_detour); patch_call_to(0x4da97b, 0x57da10, psite2_detour);
    patch_call_to(0x4e36cb, 0x57da10, psite3_detour); patch_call_to(0x4e810b, 0x57da10, psite4_detour); patch_call_to(0x4fa6b9, 0x57da10, psite5_detour);
    LOG("probe sites installed");
}
static void hook_speed(void) {
    if (GetFileAttributesA("no_speed.on") != INVALID_FILE_ATTRIBUTES) return;
    DWORD o; DWORD *t = (DWORD *)0x60f4d0, *g = (DWORD *)0x60f144;
    real_tgt = (void *)*t; real_gtc = (void *)*g;
    VirtualProtect(t, 4, PAGE_READWRITE, &o); *t = (DWORD)sp_timeGetTime; VirtualProtect(t, 4, o, &o);
    VirtualProtect(g, 4, PAGE_READWRITE, &o); *g = (DWORD)sp_GetTickCount; VirtualProtect(g, 4, o, &o);
    patch_call_to(0x5424d8, 0x555190, duel_run); patch_call_to(0x541a62, 0x553550, zoom_run);
    CreateThread(NULL, 0, spd_thread, NULL, 0, NULL);
    hook_overlay();
    LOG("speed hook installed");
}

#ifndef HOST_TEST
static DWORD WINAPI init(LPVOID p) {
    LOG("init pid=%lu", GetCurrentProcessId());
    for (int i = 0; i < 600 && !FindWindowA("KOEI_SAN9WINDOW", NULL); i++) Sleep(100);
    Sleep(2000);
    LOG("window up");
    dump_text();
    hook_msg();
    hook_adv();
    hook_recruit_marks();
    hook_messages();
    hook_tt();
    hook_speed();
    hook_res();
    hook_pal();
    hook_psites();
    // watch_advisor();  // ponytail: page-guard watcher off, hook_msg gives ids directly
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r) {
    if (why == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        // 1920x1080 mode: render at physical pixels. A DPI-unaware window is bitmap-stretched by DWM every frame, which judders when things move.
        if (GetFileAttributesA("no_1080.on") == INVALID_FILE_ATTRIBUTES) { FARPROC f = GetProcAddress(GetModuleHandleA("user32.dll"), "SetProcessDPIAware"); if (f) ((BOOL (WINAPI *)(void))f)(); }
        lg = fopen("san9patch.log", "a");
        CreateThread(NULL, 0, init, NULL, 0, NULL);
    }
    return TRUE;
}
#endif
