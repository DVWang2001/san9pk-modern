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
void LOG(const char *f, ...) {
    if (!lg) return;
    fprintf(lg, "%ld ", (long)time(NULL)); va_list a; va_start(a, f); vfprintf(lg, f, a); va_end(a); fputc('\n', lg); fflush(lg);
}

// ---- crash guard for probing game functions: access violation -> longjmp back ----
static volatile int probing; static jmp_buf pj;
static void probe_bail(void) { longjmp(pj, 1); }
static LONG CALLBACK probe_veh(EXCEPTION_POINTERS *e) {
    if (probing && e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION) { probing = 0; e->ContextRecord->Eip = (DWORD)probe_bail; return EXCEPTION_CONTINUE_EXECUTION; }
    return EXCEPTION_CONTINUE_SEARCH;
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
static int verdict(DWORD exec, DWORD tgt) {     // 1 good, 0 bad, -1 error; runs the game's own advisor with show=0
    static __attribute__((aligned(16))) BYTE ctx[0x400];
    int r = -1;
    if (setjmp(pj)) return -1;
    probing = 1;
    ((ctor_t)0x49b540)(ctx, 0, exec, tgt);
    int q = ((adv_t)0x49bac0)(ctx, 0);
    ((dtor_t)0x49b570)(ctx);
    probing = 0;
    r = q == 1 ? 1 : q == 3 ? 0 : -1;
    return r;
}
// patched call sites of the picker 0x57da10 inside the 登庸 dialog (esi = dialog at both sites)
typedef int (__attribute__((cdecl)) *pick_t)(DWORD, DWORD, DWORD, DWORD, DWORD, DWORD);
static int epick_multi(DWORD dlg, DWORD out, DWORD cand, DWORD msg, DWORD help);
static int lst_items(DWORD l, DWORD *out, int max);
static int mark_targets(DWORD dlg, int ltype, int kind, DWORD cur, DWORD *c, int nc, DWORD *pre, DWORD *pre2, int *np2);
static void sort_front(DWORD cand, DWORD *pre, int npre);
static void sort_recruit(DWORD cand, DWORD *pre, int npre);
// ---- advisor-approved rows: decided by the object the row stands for (officer / region / facility / force), never by its text: other columns repeat names (都市, 鄰接, 君主 ...) ----
static DWORD appr[512]; static int appr_n; static DWORD cur_row_item;   // approved item objects (facilities / forces / ...) for pickers whose rows carry no officer name
static int appr_has(DWORD p) { for (int i = 0; i < appr_n; i++) if (appr[i] == p) return 1; return 0; }
static void hot_clear(void) { appr_n = 0; cur_row_item = 0; }
static DWORD best_exec(DWORD dlg, DWORD tgt); static int rec_n;
static DWORD rec_tgt;                                         // recruit target chosen in the dialog (for the queued extra executors)
int __attribute__((cdecl, used)) pick_wrap(DWORD dlg, DWORD ret, DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6) {
    int picking_exec = (ret == 0x4f5b53);
    if (picking_exec) return epick_multi(dlg, a1, a2, a3, a4);
    {   // target picker: a target is approved when ANY idle officer of this city would succeed; approved first
        DWORD c[512], pre[512]; int nc = lst_items(a2, c, 512);
        DWORD pre2[512]; int np2;
        int np = mark_targets(dlg, 0x1e, 1, 0, c, nc, pre, pre2, &np2);   // the order does not depend on the current executor
        sort_recruit(a2, pre, np);
        LOG("target picker cand=%d approved=%d", nc, np);
    }
    marking = 1; hot_clear();
    int r = ((pick_t)0x57da10)(a1, a2, a3, a4, a5, a6);
    marking = 0; hot_clear();
    if (r) {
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
static int multi_pick(DWORD cand, DWORD *pre, int npre, int maxsel, DWORD msg, DWORD help, DWORD *sel) {
    static __attribute__((aligned(16))) BYTE outl[0x40];
    ((lst_ctor_t)0x476190)(outl);
    sort_front(cand, pre, npre);
    marking = 1; hot_clear();
    int r = ((mpick_t)0x57db90)(outl, cand, maxsel, msg, help, 1, 0);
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
    memset(good, 0, sizeof good);
    for (int i = 0; i < nc; i++) if (tg && verdict(c[i], tg) == 1) {
        pre[np++] = c[i];
        if (c[i] >= OFF_BASE && c[i] < OFF_BASE + OFF_N * OFF_SIZE) good[(c[i] - OFF_BASE) / OFF_SIZE] = 1;
    }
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
// While a turn runs its messages follow the fast-forward speed too, by the square root so that they stay readable; the player's own commands and the advice at the start of a turn keep 2 s.
static int turn_on;                                           // > 0 inside 0x53d9e0, the map's step of a running turn; everything said during the turn is called from there
static const WORD msg_tab[] = {MSG_MS, 1400, 1150, 1000, 800, 700, 600, 500};   // by speed: x1 2 3 4 6 8 12 16
static DWORD msg_ms(void);
static int __attribute__((thiscall)) turn_step(DWORD self, DWORD a) {
    turn_on++; int r = ((int (__attribute__((thiscall)) *)(DWORD, DWORD))0x53d9e0)(self, a); turn_on--; return r;
}
static int msg_left(DWORD now) { return now - msg_t0 >= msg_ms() - 50 ? 50 : 100000; }   // the game subtracts 50 and closes at 0; the real clock decides, not the timer's rate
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

// ================= feature: 相性 as the first column behind the name in the 能力 tab of all officer lists and in the 出征 tab of the marching list =================
// A list tab is {column ids, count, title}. An officer answers for a column id through its vtable: +0x18 number (sorting), +0x24 text, +0x28 {id, title string, width, align}.
#define MASTERY_FMT "\x1b[6b%d\x1b[b"                       // the game's own colour codes; its lists leave them out of the text width
#define COL_AISHO 200                                         // the game's own ids end at 186
static const BYTE ability_cols[] = {COL_AISHO, 27, 28, 29, 30, 162, 88, 163, 22};   // the game's own columns behind the new one
#define COL_LINK 212
static const BYTE march_cols[] = {COL_AISHO, COL_LINK, 83, 84, 27, 28, 29, 30, 162, 81, 96};
static const struct { DWORD tab, ids; const BYTE *cols; DWORD n, own; } AISHO_TAB[3] = {   // 能力 in the shared tab row, 能力 as a list's default, 出征
    {0x67c4b0, 0x67c250, ability_cols, sizeof ability_cols, 1}, {0x67c85c, 0x67c250, ability_cols, sizeof ability_cols, 1}, {0x67c5c8, 0x67c2c8, march_cols, sizeof march_cols, 2}};   // own: columns of ours at the front
// 隱藏 tab of the shared officer list: what the game keeps to itself. 情義, 野心, 親密 to the player's force; 警戒: the 忠誠 from which an officer never leaves; 叛離: his chance to leave at the monthly check (0x489670); 壽限: the age from which he can die (0x486ef0).
typedef int (__attribute__((thiscall)) *get0_t)(DWORD);
#define LK_MAX 128
#define COL_HID 206                                           // 206 .. 211; 201 .. 204 belong to the event list
static const BYTE hid_cols[] = {206, 207, 208, 81, 209, 210, 10, 211};   // 81 忠誠 and 10 年齡 are the game's own
static int hid_num(DWORD off, int k) {                        // -1: does not apply
    int *o = (int *)off, line = 2 * (o[29] - o[28]) + 69, serves = o[33] >= 1 && o[33] <= 3;
    if (k == 0) return o[28];
    if (k == 1) return o[29];
    if (k == 2) { DWORD f = ((get0_t)0x46f440)(0x12426c8); return f ? ((int (__attribute__((thiscall)) *)(DWORD, DWORD))0x450380)(off, f) : -1; }
    if (k == 5) return 35 + 6 * o[31];
    if (!serves) return -1;
    if (line < 0) line = 0;
    if (k == 4) { line -= ((get0_t)0x450500)(off); if (line < 0) line = 0; }
    return line;
}
// 連鎖 column of the marching list: the chance (0x50ae30) that a tactic of one officer is followed by the other's, with the best of the checked officers. Nothing is shown until somebody, the unit's general, is checked.
// The list keeps {officer, flags} pairs at +4 and their number at +8; flag 2 is the check mark. The officers are copied while a row is built, so that sorting never reads a list that is gone.
static DWORD cur_list, lk_off[LK_MAX]; static int lk_n, lk_wedge;   // lk_wedge: the unit stands in 錐行
static int march_pick(DWORD dst, DWORD list, int max, DWORD help, DWORD tab, int a, int b) {   // the marching window opens its officer list; it keeps the result at +0x72c and the formation at +0x74c
    DWORD form = *(DWORD *)(dst + 0x20); lk_wedge = form && *(WORD *)(form + 4) == 2;
    int r = ((int (*)(DWORD, DWORD, int, DWORD, DWORD, int, int))0x57db90)(dst, list, max, help, tab, a, b); lk_wedge = 0; return r;
}
static int link_bonus(DWORD a, DWORD b) { int x = ((int (*)(DWORD, DWORD))0x5084a0)(a, b), y = ((int (*)(DWORD, DWORD))0x5084a0)(b, a); return x > y ? x : y; }
static void link_scan(void) {
    const DWORD *v = *(const DWORD **)(cur_list + 4); int cap = *(int *)(cur_list + 8); lk_n = 0;
    for (int i = 0; i < cap && v[i * 2] && lk_n < LK_MAX; i++) if (v[i * 2 + 1] & 2) lk_off[lk_n++] = v[i * 2];
}
static int link_num(DWORD off, int *best) {                   // -1: nobody to go with
    int r = -1; *best = 0;
    for (int i = 0; i < lk_n; i++) if (lk_off[i] != off) {
        int gap = ((int (__attribute__((thiscall)) *)(DWORD, DWORD))0x44f670)(off, lk_off[i]), n = link_bonus(off, lk_off[i]), p = (25 + (gap < 5 ? (5 - gap) * 5 : 0)) * (2 + lk_wedge) / 2 + n; if (p > 100) p = 100;
        if (p > r) { r = p; *best = n; }
    }
    return r;
}
static void link_text(DWORD off, char *b) { int n, p; link_scan(); p = link_num(off, &n); if (p < 0) strcpy(b, "--"); else sprintf(b, n >= 20 ? "\x1b[6b%d%%\x1b[b" : "%d%%", p); }   // gold: one of the game's special pairs
static void hid_text(DWORD off, int k, char *b) {
    int v = hid_num(off, k); if (v < 0) strcpy(b, "--"); else sprintf(b, k == 4 ? v ? "\x1b[2b%d%%\x1b[b" : "%d%%" : k == 5 && ((get0_t)0x44f4d0)(off) > v ? "\x1b[2b%d\x1b[b" : "%d", v);   // red: he may leave, he may die
}
static int __attribute__((thiscall)) col_num(DWORD off, DWORD col) {
    if (col - COL_HID < 6) return hid_num(off, col - COL_HID);
    if (col == COL_LINK) { int n; return link_num(off, &n); }
    return col == COL_AISHO ? *(int *)(off + 0x6c) : ((int (__attribute__((thiscall)) *)(DWORD, DWORD))0x453bd0)(off, col);
}
// 精通 of a tactic line (+0xe8, bits 3-11): its proficiency grows faster. The game shows it nowhere but in the officer editor; here the line's proficiency (+0xa4, columns 98, 100 .. 114) turns gold.
static int mastery(DWORD off, DWORD col) { return col >= 98 && col <= 114 && !(col & 1) && *(DWORD *)(off + 0xe8) >> (3 + (col - 98) / 2) & 1; }
static int __attribute__((thiscall)) col_text(DWORD off, DWORD out, DWORD col) {
    if (mastery(off, col)) { char b[24]; sprintf(b, MASTERY_FMT, *(WORD *)(off + 0xa4 + col - 98)); ((csasg_t)0x5c5fb0)(out, b); return strlen(b); }
    if (col - COL_HID < 7) { char b[24]; if (col == COL_LINK) link_text(off, b); else hid_text(off, col - COL_HID, b); ((csasg_t)0x5c5fb0)(out, b); return strlen(b); }
    if (col != COL_AISHO) return ((int (__attribute__((thiscall)) *)(DWORD, DWORD, DWORD))0x454940)(off, out, col);
    char b[16]; sprintf(b, "%d", *(int *)(off + 0x6c)); ((csasg_t)0x5c5fb0)(out, b); return strlen(b);
}
static void __attribute__((thiscall)) col_info(DWORD off, DWORD col, DWORD *info) {   // same width and alignment as 統率
    ((void (__attribute__((thiscall)) *)(DWORD, DWORD, DWORD *))0x44e220)(off, col == COL_AISHO || col - COL_HID < 7 ? 27 : col, info);
    if (col == COL_AISHO || col - COL_HID < 7) info[0] = col;
}
static int __attribute__((thiscall)) col_title(DWORD obj, DWORD col, DWORD out) {
    static const char *const H[7] = {"\xb1\xa1\xb8\x71", "\xb3\xa5\xa4\xdf", "\xbf\xcb\xb1\x4b", "\xc4\xb5\xa7\xd9", "\xab\x71\xc2\xf7", "\xb9\xd8\xad\xad", "\xb3\x73\xc2\xea"};
    if (col - COL_HID < 7) { ((csasg_t)0x5c5fb0)(out, H[col - COL_HID]); return 4; }
    if (col != COL_AISHO) return ((int (__attribute__((thiscall)) *)(DWORD, DWORD, DWORD))0x4492b0)(obj, col, out);
    ((csasg_t)0x5c5fb0)(out, "\xac\xdb\xa9\xca"); return 4;   // 相性
}
// Tab buttons stand seven to a row in two rows, and lists with a tab of their own (出征 ..) already have 14: make it eight to a row, or the 15th covers another one.
static const struct { DWORD at; BYTE was, now; } TAB8[] = {{0x5839e4, 0x74, 0xb2}, {0x5839f2, 7, 8},   // offset of the last button in the first row (62 pixels each), buttons per row
    {0x580df2, 7, 8}, {0x5847d2, 7, 8}, {0x5841dc, 7, 8}};                                            // least window width (twice), more than one row
static int tabs_wide(void) {
    static const BYTE op[] = {0x81, 0xfb, 0x74, 1, 0, 0}; DWORD o; const int n = sizeof TAB8 / sizeof *TAB8;
    if (memcmp((void *)0x5839e2, op, sizeof op)) return 0;
    for (int i = 0; i < n; i++) if (*(BYTE *)TAB8[i].at != TAB8[i].was) return 0;
    for (int i = 0; i < n; i++) { BYTE *p = (BYTE *)TAB8[i].at; VirtualProtect(p, 1, PAGE_EXECUTE_READWRITE, &o); *p = TAB8[i].now; VirtualProtect(p, 1, o, &o); }
    return 1;
}
static void hook_aisho(void) {
    if (GetFileAttributesA("no_hdr.on") != INVALID_FILE_ATTRIBUTES) return;
    static const DWORD vt[3] = {0x616120, 0x616428, 0x6165b8};   // officer and the two classes made from it
    for (int i = 0; i < 3; i++)
        if (*(DWORD *)AISHO_TAB[i].tab != AISHO_TAB[i].ids || *(DWORD *)(AISHO_TAB[i].tab + 4) != AISHO_TAB[i].n - AISHO_TAB[i].own || memcmp((void *)AISHO_TAB[i].ids, AISHO_TAB[i].cols + AISHO_TAB[i].own, AISHO_TAB[i].n - AISHO_TAB[i].own)) { LOG("hook_aisho: unexpected tab"); return; }
    for (int i = 0; i < 3; i++) { set_vslot(vt[i] + 0x18, 0x453bd0, col_num); set_vslot(vt[i] + 0x24, 0x454940, col_text); set_vslot(vt[i] + 0x28, 0x44e220, col_info); }
    patch_call_to(0x57e177, 0x4492b0, col_title); patch_call_to(0x57e4b4, 0x4492b0, col_title);   // column widths of a row, header buttons
    for (int i = 0; i < 3; i++) { *(DWORD *)AISHO_TAB[i].tab = (DWORD)AISHO_TAB[i].cols; *(DWORD *)(AISHO_TAB[i].tab + 4) = AISHO_TAB[i].n; }
    patch_call_to(0x4f2cb4, 0x57db90, march_pick);
    LOG("aisho column installed");
    static DWORD tabs[14][3]; DWORD *row = (DWORD *)0x67c868;   // the tab row of the shared officer list: {tabs, count}; its window has room for 18
    if (GetFileAttributesA("no_hidden.on") != INVALID_FILE_ATTRIBUTES) return;
    if (row[0] != 0x67c4b0 || row[1] != 13 || !tabs_wide()) { LOG("hook_aisho: unexpected tab row"); return; }
    memcpy(tabs, (void *)0x67c4b0, 13 * 12); tabs[13][0] = (DWORD)hid_cols; tabs[13][1] = sizeof hid_cols; tabs[13][2] = (DWORD)"\xc1\xf4\xc2\xc3"; row[0] = (DWORD)tabs; row[1] = 14;
    LOG("hidden tab installed");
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
    marking = 1; hot_clear();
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
            if (ok) { pre[np++] = c[t]; appr[appr_n++] = c[t]; }
        }
        sort_front(cand, pre, np);
    }
    LOG("target picker kind %d slot %d: cand=%d approved=%d%s", kind, slot, nc, np, known ? "" : (pairwise ? " (any second target)" : " (the other target is not chosen yet: no marks)"));
    return np;
}
int __attribute__((cdecl, used)) fpick_wrap(int code, DWORD dlg, DWORD out, DWORD cand, DWORD msg, DWORD help, DWORD a5, DWORD a6) {
    tgt_pick_prep(code, dlg, cand);
    int r = ((int (__attribute__((cdecl)) *)(DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD))0x506200)(dlg, out, cand, msg, help, a5, a6);
    appr_n = 0;
    return r;
}
int __attribute__((cdecl, used)) gpick_wrap(int code, DWORD dlg, DWORD out, DWORD cand, DWORD msg, DWORD help, DWORD a5, DWORD a6) {
    tgt_pick_prep(code, dlg, cand);
    int r = ((pick_t)0x57d980)(out, cand, msg, help, a5, a6);
    appr_n = 0;
    return r;
}
int __attribute__((cdecl, used)) upick_wrap(int code, DWORD dlg, DWORD out, DWORD cand, DWORD msg, DWORD help, DWORD a5, DWORD a6) {
    tgt_pick_prep(code, dlg, cand);
    int r = ((int (__attribute__((cdecl)) *)(DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD))0x506230)(dlg, out, cand, msg, help, a5, a6);
    appr_n = 0;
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
    hook_aisho();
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

// ================= feature: what an exploration event will do for this officer, written into its question =================
// Three events (this: +0x38 officer, +0x3c place, +0x40 force). Memorial stone (0x58cea0, 1500 gold, 12 places) and rite with a treasure (0x58d420, 1000 gold, 16 places), each place once per game:
// one ability +2 and the first tactic of a list of five the officer does not know yet. Training of a tactic line (0x58d830, 500 gold): proficiency + a quarter of 統率.
#define NO_TAC 0x29
static const BYTE rite_tac[8][5] = {   // by kind of person honoured: 4 for stones, 4 for treasures (the lists inside 0x58cd10 and 0x58d2b0)
    {29, 22, 21, 25, 23}, {20, 15, 18, 13, 29}, {1, 4, 8, 9, 10}, {24, 3, 22, 16, 28},
    {8, 11, 10, 15, 14}, {22, 4, 27, 24, 28}, {13, 20, 17, 22, 29}, {21, 23, 24, 16, 29}};
static const BYTE rite_abl[8] = {2, 3, 1, 0, 1, 0, 3, 2};                                       // 0 統率 1 武力 2 智力 3 政治
static const BYTE rite_place[16] = {30, 113, 80, 110, 11, 77, 9, 5, 78, 76, 105, 16, 21, 82, 15, 85};   // place of each treasure rite; treasure ids at 0x67ca50, kinds at 0x67ca90
static const char *const ABL[4] = {"\xb2\xce\xb2\x76", "\xaa\x5a\xa4\x4f", "\xb4\xbc\xa4\x4f", "\xac\x46\xaa\x76"};

typedef int (__attribute__((thiscall)) *get1_t)(DWORD, int);
static const char *tac_name(int t) { return (const char *)(0x150db10 + t * 0x8c + 0x10); }
static int knows(DWORD off, int t) { return ((get1_t)0x44ebd0)(off, t) != 0; }
static int abl_base(DWORD off, int a) { return ((get1_t)0x44f910)(off, a); }
static int rite_next(DWORD off, int kind, int also) {   // the tactic a rite teaches; also = one more to count as known
    for (int i = 0; i < 5; i++) if (rite_tac[kind][i] != also && !knows(off, rite_tac[kind][i])) return rite_tac[kind][i];
    return NO_TAC;
}
static int place_id(DWORD p) { return ((get0_t)(*(DWORD **)p)[3])(p); }
static const char *place_name(int id) { return (const char *)((id < 50 ? CT_BASE + id * CT_SIZE : RG_BASE + (id - 50) * RG_SIZE) + 0x20); }
static DWORD holder(int tre, DWORD force, DWORD self) {   // who has the treasure: the officer himself, else somebody of his force, else 0
    if (((get1_t)0x44ec50)(self, tre)) return self;
    for (int i = 0; i < 850; i++) {
        DWORD o = OFF_BASE + i * OFF_SIZE;
        if (*(DWORD *)(o + 0x84) <= 3 && (DWORD)((get0_t)(*(DWORD **)o)[12])(o) == force && ((get1_t)0x44ec50)(o, tre)) return o;
    }
    return 0;
}
static int rite_best(DWORD off, DWORD force, int here, int skip, int learnt, int abl, DWORD *who) {   // the treasure rite to go for next: same place, then a treasure already owned, then one that teaches a tactic
    int best = -1, top = -1;
    for (int j = 0; j < 16; j++) {
        if (j == skip || ((get1_t)0x46f280)(0x12426c8, 0x21 + j)) continue;
        int kind = 4 + ((int *)0x67ca90)[j], t = rite_next(off, kind, learnt), a = rite_abl[kind];
        if (t == NO_TAC && abl_base(off, a) + (a == abl ? 2 : 0) >= 100) continue;
        DWORD h = holder(((int *)0x67ca50)[j], force, off);
        int sc = (rite_place[j] == here ? 8 : 0) + (h == off ? 4 : h ? 2 : 0) + (t != NO_TAC);
        if (sc > top) { top = sc; best = j; *who = h; }
    }
    return best;
}
static char ask_buf[1024];
static int gain_text(char *p, int cur) { int n = cur < 98 ? cur + 2 : cur < 100 ? 100 : cur; return sprintf(p, "%d" "\xa1\xf7" "\x1b[2b%d\x1b[b", cur, n); }
char *__attribute__((cdecl, used)) rite_text(const char *q, DWORD ev) {
    DWORD off = *(DWORD *)(ev + 0x38), force = *(DWORD *)(ev + 0x40), who = 0; int tre = *(DWORD *)ev == 0x630c0c;
    int site = ((get0_t)(tre ? 0x58d170 : 0x58cbc0))(ev), kind = tre ? 4 + ((int *)0x67ca90)[site] : site / 3, a = rite_abl[kind], t = rite_next(off, kind, -1);
    char *p = ask_buf; p += sprintf(p, "%s\n\n%s ", q, ABL[a]); p += gain_text(p, abl_base(off, a));
    if (t == NO_TAC) p += sprintf(p, "\xa1\x40\xa7\x4c\xaa\x6b\x20\xa4\xad\xba\xd8\xb3\xa3\xb7\x7c\xa4\x46"); else p += sprintf(p, "\xa1\x40\xb2\xdf\xb1\x6f" " \x1b[2b%s\x1b[b", tac_name(t));
    p += sprintf(p, "\n" "\xb6\xb6\xa7\xc7\x20");
    for (int i = 0; i < 5; i++) { int x = rite_tac[kind][i]; p += sprintf(p, "%s%s%s%s", i ? "\xa1\xf7" : "", x == t ? "\x1b[2b" : knows(off, x) ? "\x1b[4b" : "", tac_name(x), "\x1b[b"); }
    for (int i = 0; i < 5; i++) if (knows(off, rite_tac[kind][i])) { p += sprintf(p, "%s", "\xa1\x5d\xba\xf1\xa6\xe2\xa4\x77\xb7\x7c\xa1\x5e"); break; }
    int j = rite_best(off, force, place_id(*(DWORD *)(ev + 0x3c)), tre ? site : -1, t, a, &who);
    if (j < 0) { strcpy(p, "\n" "\xa4\x55\xa6\xb8\x20\xa8\x53\xa6\xb3\xa8\xe4\xa5\x4c\xb2\xbd\xaa\xc1\xa5\x69\xa5\x68\xa4\x46"); return ask_buf; }
    int k = 4 + ((int *)0x67ca90)[j], n = rite_next(off, k, t);
    p += sprintf(p, "\n" "\xa4\x55\xa6\xb8\x20\xab\xf9" "\x1b[1b%s\x1b[b" "\xb1\xb4\xaf\xc1" "\x1b[1b%s\x1b[b" "\xa1\x5d", (char *)(0x12665e0 + ((int *)0x67ca50)[j] * 0x58 + 0x10), place_name(rite_place[j]));
    if (who == off) p += sprintf(p, "\xa6\xdb\xa4\x76\xab\xf9\xa6\xb3"); else if (who) p += sprintf(p, "%.4s%.4s" "\xab\xf9\xa6\xb3", (char *)(who + 0x10), (char *)(who + 0x15)); else p += sprintf(p, "\xa7\xda\xa4\xe8\xa5\xbc\xab\xf9\xa6\xb3");
    p += sprintf(p, "\xa1\x5e" "\n" "\xa1\x40\xa1\x40\x20\xa5\x69\xb1\x6f" "%s+2", ABL[rite_abl[k]]); if (n != NO_TAC) sprintf(p, "\xa1\x42" "%s", tac_name(n));
    return ask_buf;
}
__asm__(".globl _rite_ask\n_rite_ask:\n pushl %esi\n pushl 8(%esp)\n call _rite_text\n addl $8,%esp\n movl %eax,4(%esp)\n movl $0x4338d0,%eax\n jmp *%eax\n");   // the event is in esi
extern void rite_ask(void);
static int __attribute__((thiscall)) train_ask(DWORD ev, DWORD options, const char *q) {
    DWORD off = *(DWORD *)(ev + 0x38); int line = ((get0_t)0x58d700)(ev), cur = *(WORD *)(off + 0xa4 + line * 2), add = *(int *)(off + 0x68) / 4, n = cur + add > 1000 ? 1000 : cur + add;
    sprintf(ask_buf, "%s\n\n%s" "\xbc\xf4\xbd\x6d" " %d" "\xa1\xf7" "\x1b[2b%d\x1b[b" "\xa1\x5d" "+%d" "\xa1\x5e", q, ((char **)0x67a95c)[line], cur, n, n - cur);
    return ((int (__attribute__((thiscall)) *)(DWORD, DWORD, const char *))0x597ba0)(ev, options, ask_buf);
}
static void hook_rites(void) { patch_call_to(0x58cf0d, 0x4338d0, rite_ask); patch_call_to(0x58d4a7, 0x4338d0, rite_ask); patch_call_to(0x58d897, 0x597ba0, train_ask); }

// ================= fixes of the game's own mistakes in exploration events =================
// 驅逐賊匪, 以金錢懷柔: the window offers (120 - 政治) * 6, kept in the event at +0x44, but a fixed 800 was taken. 懲治惡人 and 為民除妖: 智力解決 is decided by 政治, so it is called 政治解決.
// 左慈討回天書 (give the book back?): the game takes the first option, 允諾, for a refusal; swap the two answers.
static int __attribute__((thiscall)) book_ask(DWORD ev, DWORD options, const char *q) { int r = ((int (__attribute__((thiscall)) *)(DWORD, DWORD, const char *))0x597ba0)(ev, options, q); return r == 0 || r == 1 ? !r : r; }
// The game only hints at what two formations do: 0x451db0 doubles the chance to take prisoners for 鶴翼 (id 1), 0x50ae30 multiplies the basic chance of a 連鎖 by 1.5 for 錐行 (id 2). Say so in the glossary and in the 說明 tab of the formation list.
static const struct { DWORD help; const char *key, *add, *line; } FORM[2] = {   // glossary page, the words to add to, the addition; the whole line of the tab, which has no room for more than 43 bytes
    {0x2382, "\xa9\xf6\xb8\xb8\xc0\xf2\xbc\xc4\xb1\x4e", "\xa1\x5d\xab\x52\xb8\xb8\xbe\xf7\xb2\x76\x32\xad\xbf\xa1\x5e", "\xa7\x51\xa9\xf3\xa8\x42\xa7\x4c\xa8\x74\xa7\x4c\xaa\x6b\xa1\x42\xab\x52\xb8\xb8\xbe\xf7\xb2\x76\x32\xad\xbf\xaa\xba\xaa\xef\xc0\xbb\xa5\xce\xb0\x7d\xa7\xce\xa1\x43"},
    {0x237c, "\xa9\xf6\xa4\xde\xb0\x5f\xa7\x4c\xaa\x6b\xb3\x73\xc2\xea", "\xa1\x5d\xb0\xf2\xa5\xbb\xbe\xf7\xb2\x76\x31\x2e\x35\xad\xbf\xa1\x5e", "\xbe\xf7\xb0\xca\xa4\x4f\xa8\xce\xa5\x42\xa7\x4c\xaa\x6b\xb3\x73\xc2\xea\xbe\xf7\xb2\x76\x31\x2e\x35\xad\xbf\xaa\xba\xaa\x78\xa5\xce\xb0\x7d\xa7\xce\xa1\x43"}};
static const char *help_text(DWORD id, DWORD n) {
    static char b[600]; const char *t = ((const char *(*)(DWORD, DWORD))0x5744d0)(id, n), *p;
    for (int i = 0; i < 2; i++) if (id == FORM[i].help && (p = strstr(t, FORM[i].key)) && strlen(t) <= 500) { p += strlen(FORM[i].key); sprintf(b, "%.*s%s%s", (int)(p - t), t, FORM[i].add, p); return b; }
    return t;
}
static int __attribute__((thiscall)) form_text(DWORD form, DWORD out, DWORD col) {
    DWORD i = *(WORD *)(form + 4) - 1; if (col != 17 || i > 1) return ((int (__attribute__((thiscall)) *)(DWORD, DWORD, DWORD))0x44b830)(form, out, col);
    ((csasg_t)0x5c5fb0)(out, FORM[i].line); return strlen(FORM[i].line);
}
static void hook_fixes(void) {
    set_vslot(0x615eec, 0x44b830, form_text);
    patch_call_to(0x412ac2, 0x5744d0, help_text); patch_call_to(0x412fce, 0x5744d0, help_text);
    patch_call_to(0x5917ae, 0x597ba0, book_ask);
    static const BYTE was[5] = {0x68, 0x20, 0x03, 0, 0}, now[5] = {0xff, 0x76, 0x44, 0x90, 0x90}; DWORD o; BYTE *p = (BYTE *)0x58f080;   // push 800 -> push [esi+0x44]
    if (memcmp(p, was, 5)) LOG("hook_fixes: unexpected bytes"); else { VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &o); memcpy(p, now, 5); VirtualProtect(p, 5, o, &o); }
    set_vslot(0x67adf0, 0x62cc34, (void *)"\xac\x46\xaa\x76\xb8\xd1\xa8\x4d"); set_vslot(0x67ae3c, 0x62cc34, (void *)"\xac\x46\xaa\x76\xb8\xd1\xa8\x4d");
}

// ================= feature: 全事件 in the 情報 menu: every event, its conditions, and who can set it off now =================
// The answer comes from the game's own condition function of each event (vtable +0x20); dice are answered for it, so nothing is rolled. Events that fire by themselves are built with (owner), exploration events with (owner, officer, place, force at +0x40).
// slot: where the event keeps its force; 0x100 + k: the function that looks for the force. done: the game's once-only flag.
typedef struct { BYTE x, id, done; WORD slot; DWORD ctor, cond, site; BYTE none; const char *name, *txt, *res; } Evt;   // res: what each choice brings; {n} is the name of tactic n
static const Evt EV[] = {
    {0, 0x0, 1, 0x0, 0x589d70, 0x589e10, 0x0, 0, "\xb3\x73\xc0\xf4\xad\x70\xa1\xd0\xa4\x57",
     "\xc4\x6d\xab\xd2\xa9\x7c\xa6\x62\xa6\xec\xa1\x41\x31\x39\x32\xa6\x7e\x34\xa4\xeb\xa5\x48\xab\x65\xa1\x43\n\xb8\xb3\xa8\xf4\xac\x4f\xa7\x67\xa5\x44\xa1\x41\xa7\x66\xa5\xac\xa9\x4d\xa4\xfd\xa4\xb9\xa6\x62\xa5\x4c\xba\x58\xa4\x55\xa1\x41\n\xac\xd3\xab\xd2\xa9\xd2\xa6\x62\xaa\xba\xab\xb0\xa4\x5d\xc4\xdd\xa9\xf3\xb8\xb3\xa8\xf4\xa1\x43\n\xad\x59\xa7\x66\xa5\xac\xa9\xce\xa4\xfd\xa4\xb9\xa9\xbe\xb8\xdb\x39\x35\xa5\x48\xa4\x57\xa1\x41\n\xb8\xb3\xa8\xf4\xaa\xba\xab\x48\xb1\xe6\xad\x6e\xa7\x43\xa9\xf3\x31\x30\x30\x30\xa1\x43",
     "\xb3\x6f\xac\x4f\xac\x47\xa8\xc6\xaa\xba\xab\x65\xa5\x62\xa1\x41\xbc\xc6\xad\xc8\xa8\x53\xa6\xb3\xc5\xdc\xa4\xc6\xa1\x43\n\xa4\xa7\xab\xe1\xa4\x7e\xb7\x7c\xb5\x6f\xa5\xcd\xa1\x75\xb3\x73\xc0\xf4\xad\x70\xa1\xd0\xa4\x55\xa1\x76\xa1\x43"},
    {0, 0x1, 2, 0x44, 0x589f60, 0x58a000, 0x0, 0, "\xb3\x73\xc0\xf4\xad\x70\xa1\xd0\xa4\x55",
     "\xa1\x75\xb3\x73\xc0\xf4\xad\x70\xa1\xd0\xa4\x57\xa1\x76\xb5\x6f\xa5\xcd\xb9\x4c\xa1\x43\n\xb8\xb3\xa8\xf4\xa4\xb4\xac\x4f\xa7\x67\xa5\x44\xa1\x41\xa7\x66\xa5\xac\xa9\x4d\xa4\xfd\xa4\xb9\xc1\xd9\xa6\x62\xa5\x4c\xba\x58\xa4\x55\xa1\x41\n\xac\xd3\xab\xd2\xa9\xd2\xa6\x62\xaa\xba\xab\xb0\xa4\xb4\xc4\xdd\xa9\xf3\xb8\xb3\xa8\xf4\xa1\x43",
     "\xb8\xb3\xa8\xf4\xa8\xad\xa4\x60\xa1\x41\xa7\x66\xa5\xac\xb1\xb5\xa6\xac\xa5\x4c\xaa\xba\xb6\xd5\xa4\x4f\xa6\xa8\xac\xb0\xa7\x67\xa5\x44\xa1\x43\n\xa4\xfd\xa4\xb9\xa9\x4d\xa7\xf5\xb5\xc2\xaa\xba\xbf\xcb\xb1\x4b\xa6\xdc\xa4\xd6\xc5\xdc\xa6\xa8\x39\x36\xa1\x43\n\xa7\xf5\xd8\x52\xa1\x42\xb3\xa2\xc9\xfa\xa1\x42\xb1\x69\xc0\xd9\xb5\xa5\xc2\xc2\xb3\xa1\xaa\xba\xbf\xcb\xb1\x4b\n\xb3\xcc\xb0\xaa\xa5\x75\xb3\xd1\x38\x30\xa1\x41\xa8\xe4\xa5\x4c\xa4\x48\xa8\xcc\xac\xdb\xa9\xca\xa4\x55\xad\xb0\xa1\x43"},
    {0, 0x5, 15, 0x44, 0x58b920, 0x58b810, 0x0, 0, "\xa8\xaa\xbe\xc0\xa4\xa7\xbe\xd4",
     "\xa9\x50\xb7\xec\xaa\xba\xb3\xa1\xb6\xa4\xa6\x62\xb3\xb0\xa4\x66\xaa\xfe\xaa\xf1\xb9\x4a\xa4\x57\xbc\xc4\xad\x78\xa1\x41\n\xbc\xc4\xad\x78\xa7\x4c\xa4\x4f\x33\xb8\x55\xa5\x48\xa4\x57\xa1\x43\n\xc1\xb8\xb6\xa7\xc4\xdd\xa9\xf3\xbc\xc4\xb9\xef\xb6\xd5\xa4\x4f\xa1\x41\n\xa6\xd3\xa5\x42\xb8\xd3\xb6\xd5\xa4\x4f\xaa\xba\xa7\x67\xa5\x44\xa4\xa3\xac\x4f\xbc\x42\xb3\xc6\xa1\x43",
     "\xc0\xf2\xb3\xd3\xaa\xba\xa4\x40\xa4\xe8\xa1\x47\xab\x48\xa5\xce\xa1\xcf\x35\x30\xa1\x41\n\xba\x58\xa4\x55\xaa\x5a\xb1\x4e\xbf\xcb\xb1\x4b\xa1\xcf\x31\x35\xa1\x43\n\xbe\xd4\xb1\xd1\xaa\xba\xa4\x40\xa4\xe8\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x31\x35\xa1\x41\n\xa8\xfc\xa8\xec\xa4\xf5\xa7\xf0\xaa\xba\xb3\xa1\xb6\xa4\xb7\x6c\xa5\xa2\xa4\x45\xa6\xa8\xa4\x68\xa7\x4c\xa1\x43"},
    {0, 0x8, 8, 0x3c, 0x587d50, 0x587e90, 0x0, 0, "\xba\x7e\xa4\xa4\xa4\xfd",
     "\xba\x7e\xb4\xc2\xa9\x7c\xa6\x62\xa1\x41\xb6\x7d\xa7\xbd\xba\xa1\x33\x30\xa4\xd1\xa1\x43\n\xbc\x42\xb3\xc6\xac\x4f\xa7\x67\xa5\x44\xa1\x41\xab\x48\xb1\xe6\x36\x30\x30\xa5\x48\xa4\x57\xa1\x41\n\xbe\xd6\xa6\xb3\xba\x7e\xa4\xa4\xa1\x41\xc1\xd9\xa8\x53\xa6\xb3\xba\xd9\xa4\xfd\xa9\xce\xba\xd9\xab\xd2\xa1\x43",
     "\xa9\x78\xc0\xef\xc5\xdc\xa6\xa8\xa4\xfd\xa1\x41\xab\x48\xa5\xce\xa1\xcf\x32\x30\xa1\x41\n\xba\x58\xa4\x55\xaa\x5a\xb1\x4e\xbf\xcb\xb1\x4b\xa1\xcf\x33\xa1\x43"},
    {0, 0xa, 10, 0x3c, 0x58c410, 0x58c710, 0x0, 0, "\xa5\x58\xae\x76\xaa\xed",
     "\xb0\xea\xb8\xb9\xac\xb0\xb8\xbe\xba\x7e\xa1\x41\xbd\xd1\xb8\xaf\xab\x47\xa6\x62\xba\x58\xa4\x55\xa1\x43\n\xbe\xd6\xa6\xb3\xbe\xe3\xad\xd3\xaf\x71\xa6\x7b\xa1\x41\n\xac\xa5\xb6\xa7\xa6\x62\xa7\x4f\xaa\xba\xb6\xd5\xa4\x4f\xa4\xe2\xa4\xa4\xa1\x43",
     "\xab\x48\xa5\xce\xa1\xcf\x31\x30\xa1\x41\xba\x58\xa4\x55\xaa\x5a\xb1\x4e\xbf\xcb\xb1\x4b\xa1\xcf\x31\x35\xa1\x43\n\xa5\xd1\xaa\xb1\xae\x61\xb1\xb1\xa8\xee\xae\xc9\xa1\x41\xa5\xfe\xb3\xa1\xaa\x5a\xb1\x4e\xbe\xc7\xb7\x7c\n\x7b\x31\x31\x7d\xa9\x4d\x7b\x31\x35\x7d\xa1\x43"},
    {0, 0xb, 11, 0x4c, 0x5863d0, 0x5865f0, 0x0, 0, "\xa4\xad\xaa\xea\xb1\x4e\xad\x78",
     "\xc3\xf6\xa6\xd0\xa1\x42\xb1\x69\xad\xb8\xa1\x42\xbb\xaf\xb6\xb3\xa1\x42\xb0\xa8\xb6\x57\xa1\x42\xb6\xc0\xa9\xbe\n\xb3\xa3\xa6\x62\xa6\x50\xa4\x40\xad\xd3\xb6\xd5\xa4\x4f\xa1\x41\xa6\xd3\xa5\x42\xb3\xa3\xa4\xa3\xac\x4f\xa7\x67\xa5\x44\xa1\x43\n\xb6\x7d\xa7\xbd\xba\xa1\x33\x30\xa4\xd1\xa1\x43",
     "\xab\x48\xa5\xce\xa1\xcf\x31\x35\xa1\x41\xa4\xad\xa4\x48\xbf\xcb\xb1\x4b\xa1\xcf\x32\x30\x30\xa1\x41\n\xa4\xad\xa4\x48\xb3\xa3\xbe\xc7\xb7\x7c\x7b\x32\x31\x7d\xa9\x4d\x7b\x32\x38\x7d\xa1\x43"},
    {0, 0xc, 12, 0x40, 0x588710, 0x5888e0, 0x0, 0, "\xa4\x47\xb3\xec",
     "\x31\x39\x39\xa6\x7e\xa5\x48\xab\x65\xb6\x7d\xa9\x6c\xaa\xba\xbc\x40\xa5\xbb\xa1\x41\x32\x30\x39\xa6\x7e\xa5\x48\xab\x65\xa1\x43\n\xae\x5d\xb5\xa6\xac\x4f\xa7\x67\xa5\x44\xa1\x41\xa9\x50\xb7\xec\xa6\x62\xba\x58\xa4\x55\xa1\x41\n\xa4\x6a\xb3\xec\xa9\x4d\xa4\x70\xb3\xec\xb3\xa3\xc1\xd9\xa6\x62\xa5\x40\xa1\x43\n\xbe\xd6\xa6\xb3\xb9\xd8\xac\x4b\xa5\x48\xa5\x7e\xaa\xba\xbe\xe3\xad\xd3\xb4\xad\xa6\x7b\xa1\x43",
     "\xae\x5d\xb5\xa6\xa9\x4d\xa9\x50\xb7\xec\xaa\xba\xb9\xd8\xa9\x52\xa6\x55\xa1\xcf\x33\xa1\x41\xab\x48\xa5\xce\xa1\xcf\x32\x30\xa1\x43\n\xb1\xe4\xbe\xde\xac\x4f\xa7\x67\xa5\x44\xae\xc9\xa1\x41\xa9\x4d\xa5\x4c\xaa\xba\xa4\xcd\xa6\x6e\xa1\xd0\x32\x35\xa1\x43"},
    {0, 0xd, 13, 0x44, 0x58c290, 0x58c000, 0x0, 0, "\xae\x5d\xa9\x7c\xad\xbb",
     "\x32\x30\x39\xa6\x7e\xa5\x48\xab\x65\xa1\x41\xa4\xd1\xa4\x55\xc1\xd9\xa6\xb3\x33\xad\xd3\xa5\x48\xa4\x57\xaa\xba\xb6\xd5\xa4\x4f\xa1\x43\n\xbc\x42\xb3\xc6\xac\x4f\xa7\x67\xa5\x44\xa1\x41\xae\x5d\xa9\x7c\xad\xbb\xa6\x62\xae\x5d\xae\x61\xba\x58\xa4\x55\xa1\x41\n\xa8\xe2\xae\x61\xaa\xba\xa4\xcd\xa6\x6e\xb6\x57\xb9\x4c\x37\x30\xa1\x43",
     "\xae\x5d\xa9\x7c\xad\xbb\xa5\x5b\xa4\x4a\xbc\x42\xb3\xc6\xad\x78\xa1\x41\xbf\xcb\xb1\x4b\xc5\xdc\xa6\xa8\x31\x35\x30\xa1\x41\n\xa8\xe2\xae\x61\xa4\xcd\xa6\x6e\xa1\xcf\x32\x30\xa1\x43\n\xa5\xd1\xaa\xb1\xae\x61\xb1\xb1\xa8\xee\xbc\x42\xb3\xc6\xae\xc9\xa1\x41\xbc\x42\xb3\xc6\xa9\x4d\xae\x5d\xa9\x7c\xad\xbb\n\xb3\xa3\xbe\xc7\xb7\x7c\x7b\x31\x33\x7d\xa9\x4d\x7b\x31\x7d\xa1\x43"},
    {0, 0x12, 5, 0x0, 0x58ae30, 0x58aee0, 0x0, 0, "\xaa\xd7\xc0\x73\xa5\x58\xa5\x40",
     "\xae\x7d\xb1\x66\xb1\xc0\xc2\xcb\xb9\x4c\xbd\xd1\xb8\xaf\xab\x47\xa1\x41\n\xba\xa1\xa4\x40\xa6\x7e\xa4\xb4\xa8\x53\xa6\xb3\xbd\xd0\xa5\x4c\xa5\x58\xa4\x73\xa1\x43\n\xbd\xd1\xb8\xaf\xab\x47\xaa\xba\xa6\x57\xc1\x6e\xb7\x7c\xb6\xc7\xb9\x4d\xa4\xd1\xa4\x55\xa1\x43",
     "\xa4\x54\xc5\x55\xad\x54\xc3\x66\xa4\xa3\xb7\x7c\xa6\x41\xb5\x6f\xa5\xcd\xa1\x41\n\xbd\xd1\xb8\xaf\xab\x47\xa7\xef\xa6\xa8\xad\x6e\xa5\xce\xa4\x40\xaf\xeb\xa4\xe8\xa6\xa1\xb4\x4d\xa7\xe4\xa1\x43"},
    {0, 0x14, 0, 0x100, 0x5875f0, 0x587740, 0x0, 0, "\xc1\x49\xc5\xfd\xa1\x5d\xa8\xfc\xc1\x49\xba\xd9\xab\xd2\xa1\x5e",
     "\xba\x7e\xb4\xc2\xa9\x7c\xa6\x62\xa1\x41\xac\xd3\xab\xd2\xa6\x62\xa6\xdb\xa4\x76\xaa\xba\xab\xb0\xb8\xcc\xa1\x43\n\xa9\x78\xc0\xef\xac\x4f\xa4\xfd\xa1\x41\xab\x48\xb1\xe6\x31\x30\x30\x30\xa5\x48\xa4\x57\xa1\x43",
     "\xa6\xa8\xac\xb0\xac\xd3\xab\xd2\xa1\x41\xba\x7e\xb4\xc2\xb5\xb2\xa7\xf4\xa1\x41\xa5\x69\xa5\x48\xa9\x77\xb0\xea\xb8\xb9\xa1\x43\n\xab\x48\xa5\xce\xa1\xcf\x31\x30\x30\xa1\x41\xba\x58\xa4\x55\xaa\x5a\xb1\x4e\xbf\xcb\xb1\x4b\xa1\xcf\x35\xa1\x43"},
    {0, 0x15, 255, 0x101, 0x5872b0, 0x5873d0, 0x0, 0, "\xa6\xdb\xa5\xdf\xac\xb0\xab\xd2",
     "\xba\x7e\xb4\xc2\xa4\x77\xb8\x67\xb7\xc0\xa4\x60\xa1\x43\n\xa9\x78\xc0\xef\xac\x4f\xa4\xfd\xa1\x41\xab\x48\xb1\xe6\x31\x30\x30\x30\xa5\x48\xa4\x57\xa1\x43",
     "\xa6\xa8\xac\xb0\xac\xd3\xab\xd2\xa1\x41\xa5\x69\xa5\x48\xa9\x77\xb0\xea\xb8\xb9\xa1\x43\n\xba\x58\xa4\x55\xaa\x5a\xb1\x4e\xbf\xcb\xb1\x4b\xa1\xcf\x35\xa1\x41\xab\x48\xa5\xce\xa4\xa3\xc5\xdc\xa1\x43"},
    {0, 0x16, 0, 0x102, 0x586b50, 0x586c90, 0x0, 0, "\xb4\xc2\xa7\xca\xab\xca\xa9\x78",
     "\xba\x7e\xb4\xc2\xa9\x7c\xa6\x62\xa1\x41\xab\x48\xb1\xe6\xb9\x46\xa8\xec\xa4\x55\xa4\x40\xaf\xc5\xa9\x78\xc0\xef\xaa\xba\xad\x6e\xa8\x44\xa1\x43\n\xa4\x77\xb8\x67\xac\x4f\xa4\xfd\xaa\xba\xb6\xd5\xa4\x4f\xb0\xa3\xa5\x7e\xa1\x43",
     "\xa9\x78\xc0\xef\xa4\xc9\xa4\x40\xaf\xc5\xa1\x41\xab\x48\xa5\xce\xa1\xcf\x31\x30\xa1\x41\n\xba\x58\xa4\x55\xaa\x5a\xb1\x4e\xbf\xcb\xb1\x4b\xa8\xcc\xb7\x73\xa9\x78\xc0\xef\xbc\x57\xa5\x5b\x30\xa8\xec\x33\xa1\x43"},
    {0, 0x17, 255, 0x103, 0x586810, 0x586930, 0x0, 0, "\xa6\xdb\xa6\xe6\xa4\xc9\xa9\x78",
     "\xba\x7e\xb4\xc2\xa4\x77\xb8\x67\xb7\xc0\xa4\x60\xa1\x41\n\xab\x48\xb1\xe6\xb9\x46\xa8\xec\xa4\x55\xa4\x40\xaf\xc5\xa9\x78\xc0\xef\xaa\xba\xad\x6e\xa8\x44\xa1\x43",
     "\xa9\x78\xc0\xef\xa4\xc9\xa4\x40\xaf\xc5\xa1\x41\xab\x48\xa5\xce\xa1\xcf\x31\x30\xa1\x41\n\xba\x58\xa4\x55\xaa\x5a\xb1\x4e\xbf\xcb\xb1\x4b\xa8\xcc\xb7\x73\xa9\x78\xc0\xef\xbc\x57\xa5\x5b\x30\xa8\xec\x33\xa1\x43"},
    {0, 0x18, 255, 0x0, 0x587160, 0x587220, 0x0, 0, "\xc6\x46\xab\xd2\xbe\x72\xb1\x59",
     "\x31\x38\x39\xa6\x7e\x34\xa4\xeb\xa5\x48\xab\x65\xb6\x7d\xa9\x6c\xaa\xba\xbc\x40\xa5\xbb\xa1\x41\n\xa8\xec\xa4\x46\x31\x38\x39\xa6\x7e\x34\xa4\xeb\xa5\x48\xab\xe1\xa1\x41\xc6\x46\xab\xd2\xc1\xd9\xa6\x62\xa5\x40\xa1\x43\n\xa8\x43\xa6\xb8\xa7\x50\xa9\x77\xaa\xba\xbe\xf7\xb2\x76\xac\x4f\x34\x30\xa2\x48\xa1\x43",
     "\xc6\x46\xab\xd2\xbe\x72\xb1\x59\xa1\x41\xa4\xd6\xab\xd2\xbc\x42\xc5\x47\xa7\x59\xa6\xec\xa1\x43\n\xa6\x55\xb6\xd5\xa4\x4f\xaa\xba\xbc\xc6\xad\xc8\xa8\x53\xa6\xb3\xc5\xdc\xa4\xc6\xa1\x43"},
    {0, 0x19, 255, 0x0, 0x587000, 0x5870d0, 0x0, 0, "\xa4\xd6\xab\xd2\xbe\x72\xb1\x59",
     "\x31\x38\x39\xa6\x7e\x38\xa4\xeb\xa5\x48\xab\x65\xb6\x7d\xa9\x6c\xaa\xba\xbc\x40\xa5\xbb\xa1\x41\n\xa8\xec\xa4\x46\x31\x39\x37\xa6\x7e\x34\xa4\xeb\xa5\x48\xab\xe1\xa1\x41\xa4\xd6\xab\xd2\xc1\xd9\xa6\x62\xa5\x40\xa1\x43\n\xa8\x43\xa6\xb8\xa7\x50\xa9\x77\xaa\xba\xbe\xf7\xb2\x76\xac\x4f\x34\x30\xa2\x48\xa1\x43",
     "\xa4\xd6\xab\xd2\xbe\x72\xb1\x59\xa1\x41\xc4\x6d\xab\xd2\xbc\x42\xa8\xf3\xa7\x59\xa6\xec\xa1\x43\n\xa6\x55\xb6\xd5\xa4\x4f\xaa\xba\xbc\xc6\xad\xc8\xa8\x53\xa6\xb3\xc5\xdc\xa4\xc6\xa1\x43"},
    {0, 0x1a, 255, 0x104, 0x588c10, 0x588ef0, 0x0, 0, "\xb0\x51\xa5\xef\xc1\x70\xb7\xf9",
     "\xb6\x7d\xa7\xbd\xba\xa1\xa4\x40\xa6\x7e\xa1\x41\xa5\xd8\xab\x65\xa8\x53\xa6\xb3\xc1\x70\xb7\xf9\xa1\x43\n\xa6\xb3\xb6\xd5\xa4\x4f\xc1\x60\xa7\x4c\xa4\x4f\xb6\x57\xb9\x4c\x33\x30\xb8\x55\xa1\x41\n\xa9\xce\xac\x4f\xb6\x57\xb9\x4c\x32\x30\xb8\x55\xa6\xd3\xa5\x42\xab\x48\xa5\xce\xa7\x43\xa9\xf3\x33\x30\xa1\x41\n\xa8\xc3\xa6\xb3\x33\xad\xd3\xa5\x48\xa4\x57\xaa\xba\xb6\xd5\xa4\x4f\xc4\x40\xb7\x4e\xa5\x5b\xa4\x4a\xa1\x43\n\xa8\x43\xa6\xb8\xa7\x50\xa9\x77\xaa\xba\xbe\xf7\xb2\x76\xac\x4f\x32\x35\xa2\x48\xa1\x43\n\xb2\x4d\xb3\xe6\xaa\xba\xb6\xd5\xa4\x4f\xc4\xe6\xac\x4f\xb3\x51\xb0\x51\xa5\xef\xaa\xba\xb9\xef\xb6\x48\xa1\x43",
     "\xaa\xb1\xae\x61\xa5\x69\xa5\x48\xbf\xef\xbe\xdc\xad\x6e\xa4\xa3\xad\x6e\xa5\x5b\xa4\x4a\xa1\x43\n" "\x1b[4b" "\xa6\xa8\xa5\x5c" "\x1b[b" "\xa1\x5d\x32\xad\xd3\xa5\x48\xa4\x57\xb6\xd5\xa4\x4f\xa5\x5b\xa4\x4a\xa1\x5e\xa1\x47\n\xab\x48\xb1\xe6\xb3\xcc\xb0\xaa\xaa\xba\xb6\xd5\xa4\x4f\xb7\xed\xb7\xf9\xa5\x44\xa1\x41\xab\x48\xa5\xce\xa1\xcf\x32\x35\xa1\x43\n\xb7\xf9\xa4\xcd\xa9\xbc\xa6\xb9\xaa\xba\xa4\xcd\xa6\x6e\xa1\xcf\x32\x30\xa1\x41\xa6\xdc\xa4\xd6\xa8\xec\x36\x30\xa1\x43\n\xa9\x4d\xb0\x51\xa5\xef\xb9\xef\xb6\x48\xaa\xba\xa4\xcd\xa6\x6e\xa6\xdc\xa4\xd6\xa1\xd0\x32\x30\xa1\x41\n\xb3\xcc\xb0\xaa\xa5\x75\xb3\xd1\x33\x35\xa1\x43\n" "\x1b[2b" "\xa5\xa2\xb1\xd1" "\x1b[b" "\xa1\x5d\xa4\xa3\xa8\xec\x32\xad\xd3\xb6\xd5\xa4\x4f\xa1\x5e\xa1\x47\xa8\x53\xa6\xb3\xc5\xdc\xa4\xc6\xa1\x43"},
    {1, 0x2, 4, 0x0, 0x58a960, 0x58aa10, 0x0, 0, "\xa4\x54\xc5\x55\xad\x54\xc3\x66\xa1\xd0\xa4\x57",
     "\xae\x7d\xb1\x66\xb1\xc0\xc2\xcb\xb9\x4c\xbd\xd1\xb8\xaf\xab\x47\xa1\x41\xbd\xd1\xb8\xaf\xab\x47\xa4\xb4\xa6\x62\xb3\xa5\xa1\x43\n\xa5\xd1\xa7\x67\xa5\x44\xbc\x42\xb3\xc6\xa5\xbb\xa4\x48\xa8\xec\xb6\xa9\xa4\xa4\xb1\xb4\xaf\xc1\xa1\x41\n\xc3\xf6\xa6\xd0\xa9\x4d\xb1\x69\xad\xb8\xb3\xa3\xa6\x62\xba\x58\xa4\x55\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb1\xf8\xa5\xf3\xb2\xc5\xa6\x58\xb4\x4e\xb7\x7c\xb5\x6f\xa5\xcd",
     "\xbc\xc6\xad\xc8\xa8\x53\xa6\xb3\xc5\xdc\xa4\xc6\xa1\x43\n\xa4\xa7\xab\xe1\xa6\x41\xa5\x68\xb6\xa9\xa4\xa4\xa1\x41\xb7\x7c\xb5\x6f\xa5\xcd\xa1\x75\xa4\x54\xc5\x55\xad\x54\xc3\x66\xa1\xd0\xa4\x55\xa1\x76\xa1\x43"},
    {1, 0x3, 5, 0x0, 0x58ab60, 0x58ac50, 0x0, 0, "\xa4\x54\xc5\x55\xad\x54\xc3\x66\xa1\xd0\xa4\x55",
     "\xa1\x75\xa4\x54\xc5\x55\xad\x54\xc3\x66\xa1\xd0\xa4\x57\xa1\x76\xb5\x6f\xa5\xcd\xb9\x4c\xa1\x43\n\xa5\xd1\xa7\x67\xa5\x44\xbc\x42\xb3\xc6\xa5\xbb\xa4\x48\xa6\x41\xa8\xec\xb6\xa9\xa4\xa4\xb1\xb4\xaf\xc1\xa1\x41\n\xc3\xf6\xa6\xd0\xa9\x4d\xb1\x69\xad\xb8\xb3\xa3\xa6\x62\xba\x58\xa4\x55\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb1\xf8\xa5\xf3\xb2\xc5\xa6\x58\xb4\x4e\xb7\x7c\xb5\x6f\xa5\xcd",
     "\xbd\xd1\xb8\xaf\xab\x47\xa5\x5b\xa4\x4a\xa1\x41\xbf\xcb\xb1\x4b\xc5\xdc\xa6\xa8\x31\x35\x30\xa1\x41\n\xab\x48\xa5\xce\xa1\xcf\x31\x30\xa1\x43"},
    {1, 0x6, 6, 0x0, 0x586040, 0x586140, 0x0, 0, "\xb1\xe6\xbd\xb4\xb5\xdc",
     "\xa8\xec\xb2\x77\xa8\xb8\xb1\xb4\xaf\xc1\xa1\x41\xab\x48\xb1\xe6\x37\x30\x30\xa5\x48\xa4\x57\xa1\x41\n\xa6\xb3\x32\xae\x79\xa5\x48\xa4\x57\xaa\xba\xab\xb0\xa1\x41\n\xad\xd8\xb0\xea\xc1\xd9\xa8\x53\xa6\xb3\xb3\x51\xa4\x48\xb5\x6f\xb2\x7b\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb1\xf8\xa5\xf3\xb2\xc5\xa6\x58\xb4\x4e\xb7\x7c\xb5\x6f\xa5\xcd",
     "\xb5\x6f\xb2\x7b\xad\xd8\xb0\xea\xa1\x41\xab\x48\xa5\xce\xa1\xcf\x31\x30\xa1\x43"},
    {1, 0x7, 7, 0x0, 0x587a60, 0x587bb0, 0x0, 0, "\xab\xca\xc1\x49",
     "\xa5\xd1\xa4\x77\xb8\x67\xba\xd9\xab\xd2\xaa\xba\xa7\x67\xa5\x44\xa5\xbb\xa4\x48\xa8\xec\xae\xf5\xa4\x73\xb1\xb4\xaf\xc1\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb1\xf8\xa5\xf3\xb2\xc5\xa6\x58\xb4\x4e\xb7\x7c\xb5\x6f\xa5\xcd",
     "\xab\x48\xa5\xce\xa1\xcf\x35\x30\xa1\x41\xba\x58\xa4\x55\xaa\x5a\xb1\x4e\xbf\xcb\xb1\x4b\xa1\xcf\x31\x30\xa1\x41\n\xa7\x67\xa5\x44\xaa\xba\xa5\x7c\xb6\xb5\xaf\xe0\xa4\x4f\xa6\x55\xa1\xcf\x35\xa1\x43"},
    {1, 0x9, 9, 0x0, 0x58afc0, 0x58b040, 0x0, 0, "\xb5\x6f\xb2\x7b\xc4\x6d\xab\xd2",
     "\xba\x7e\xb4\xc2\xa4\x77\xb8\x67\xb7\xc0\xa4\x60\xa1\x41\xc4\x6d\xab\xd2\xc1\xd9\xa6\x62\xa5\x40\xa1\x43\n\xa8\xec\xaa\x65\xa4\xba\xb1\xb4\xaf\xc1\xa1\x41\xab\x48\xb1\xe6\x37\x30\x30\xa5\x48\xa4\x57\xa1\x41\n\xa6\xb3\x32\xae\x79\xa5\x48\xa4\x57\xaa\xba\xab\xb0\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb1\xf8\xa5\xf3\xb2\xc5\xa6\x58\xb4\x4e\xb7\x7c\xb5\x6f\xa5\xcd",
     "" "\x1b[1b" "\xab\x4f\xc5\x40" "\x1b[b" "\xa1\x47\xc4\x6d\xab\xd2\xc5\xfd\xa6\xec\xa1\x41\xa7\xda\xa4\xe8\xa6\xa8\xac\xb0\xac\xd3\xab\xd2\xa1\x43\n\xab\x48\xa5\xce\xa1\xcf\x32\x30\xa1\x41\xba\x58\xa4\x55\xaa\x5a\xb1\x4e\xbf\xcb\xb1\x4b\xa1\xcf\x31\x35\xa1\x41\n\xa9\x4d\xa8\xe4\xa5\x4c\xac\xd3\xab\xd2\xb6\xd5\xa4\x4f\xaa\xba\xa4\xcd\xa6\x6e\xa1\xd0\x34\x30\xa1\x43\n" "\x1b[1b" "\xb3\x42\xb1\xd9" "\x1b[b" "\xa1\x47\xc4\x6d\xab\xd2\xa6\xba\xa4\x60\xa1\x41\n\xb3\xa1\xa4\xc0\xaa\x5a\xb1\x4e\xaa\xba\xbf\xcb\xb1\x4b\xa1\xd0\x32\x30\xa1\x41\n\xa9\x4d\xbc\x42\xa9\x6d\xa7\x67\xa5\x44\xaa\xba\xa4\xcd\xa6\x6e\xa1\xd0\x34\x30\xa1\x43"},
    {1, 0x1f, 255, 0x0, 0x5919b0, 0x591b70, 0x0, 0, "\xab\xf4\xb3\x58\xa5\x71\xb0\xa8\xc0\xb2",
     "\xa8\xec\xc1\xb8\xb6\xa7\xb1\xb4\xaf\xc1\xa1\x41\xab\x48\xa5\xce\xb6\x57\xb9\x4c\x37\x35\xa1\x41\n\xa5\x71\xb0\xa8\xc0\xb2\xa4\xb4\xa6\x62\xb3\xa5\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xac\x46\xaa\x76\xa1\xd2\x36\xa2\x48\xa1\x41\xac\x46\xaa\x76\x39\x30\xae\xc9\xac\x4f\x31\x35\xa2\x48",
     "\xbd\xd1\xb8\xaf\xab\x47\xa1\x42\xc3\x65\xb2\xce\xa1\x42\xae\x7d\xb1\x66\xa1\x42\xbd\xd1\xb8\xaf\xa7\xa1\xa1\x42\xa6\x56\xae\xd4\xa1\x42\n\xc1\xfa\xb7\x43\xa1\x42\xa4\xa8\xc0\x71\xb9\xef\xa7\xda\xa4\xe8\xaa\xba\xbf\xcb\xb1\x4b\xa6\x55\xa1\xcf\x33\xa1\x41\n\xa4\x77\xb8\x67\xb6\x57\xb9\x4c\x38\x30\xaa\xba\xa4\x48\xa4\xa3\xa6\x41\xbc\x57\xa5\x5b\xa1\x43"},
    {1, 0x20, 255, 0x0, 0x590900, 0x590a70, 0x0, 0, "\xab\xf4\xb3\x58\xba\xde\xe0\x78",
     "\xa8\xec\xb9\x79\xa5\x43\xb1\xb4\xaf\xc1\xa1\x41\xab\x48\xb1\xe6\xb6\x57\xb9\x4c\x35\x30\xa1\x41\n\xba\xde\xe0\x78\xa4\xb4\xa6\x62\xb3\xa5\xa1\x41\xa8\x43\xad\xd3\xb6\xd5\xa4\x4f\xa4\x40\xa6\xb8\xa1\x43\n\xa4\xa7\xab\xe1\xa4\x7e\xb7\x7c\xb9\x4a\xa8\xec\xa1\x75\xab\x6e\xa4\x73\xa9\xb5\xb9\xd8\xa1\x76\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xac\x46\xaa\x76\xa1\xd2\x33\xa2\x48\xa1\x41\xac\x46\xaa\x76\x39\x30\xae\xc9\xac\x4f\x33\x30\xa2\x48",
     "\xb1\x6f\xaa\xbe\xae\xdb\xb6\xa7\xab\x6e\xa4\x73\xaa\xba\xae\xf8\xae\xa7\xa1\x41\n\xa4\xa7\xab\xe1\xa5\x69\xa5\x48\xb9\x4a\xa8\xec\xa1\x75\xab\x6e\xa4\x73\xa9\xb5\xb9\xd8\xa1\x76\xa1\x43"},
    {1, 0x21, 255, 0x0, 0x591ff0, 0x592070, 0x0, 0, "\xab\xf4\xb3\x58\xa4\x5f\xa6\x4e\xa1\x42\xb5\xd8\xaa\xfb",
     "\xa4\xa6\xb6\xa7\xb9\x4a\xa8\xec\xa4\x5f\xa6\x4e\xa1\x41\xa5\x4c\xad\x6e\xb1\x61\xb5\xdb\xa4\xd3\xa5\xad\xb2\x4d\xbb\xe2\xb9\x44\xa1\x43\n\xa6\xb1\xaa\xfc\xb9\x4a\xa8\xec\xb5\xd8\xaa\xfb\xa1\x41\xa5\x4c\xad\x6e\xb1\x61\xb5\xdb\xab\x43\xc5\x6e\xae\xd1\xa1\x43\n\xb9\xef\xa4\xe8\xa4\xb4\xa6\x62\xb3\xa5\xa1\x41\xab\x48\xa5\xce\xb6\x57\xb9\x4c\x37\x35\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xac\x46\xaa\x76\xa1\xd2\x36\xa2\x48\xa1\x41\xac\x46\xaa\x76\x39\x30\xae\xc9\xac\x4f\x31\x35\xa2\x48",
     "\xa4\xa6\xb6\xa7\xa1\x47\xb1\x6f\xa8\xec\xa4\x5f\xa6\x4e\xaa\xba\xa4\xd3\xa5\xad\xb2\x4d\xbb\xe2\xb9\x44\xa1\x43\n\xa6\xb1\xaa\xfc\xa1\x47\xb1\x6f\xa8\xec\xb5\xd8\xaa\xfb\xaa\xba\xab\x43\xc5\x6e\xae\xd1\xa1\x43\n\xc4\x5f\xaa\xab\xc2\x6b\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xa1\x43"},
    {1, 0x22, 255, 0x0, 0x590180, 0x5903e0, 0x5901c0, 4, "\xab\xf4\xb3\x58\xa4\x7e\xa4\x6b",
     "\xb9\x4a\xa8\xec\xa4\x6a\xb3\xec\xa1\x42\xa4\x70\xb3\xec\xa1\x42\xb6\x49\xc2\xcd\xa9\xce\xbd\xb2\xda\x7c\xa1\x41\n\xb7\x7c\xb6\xc7\xb1\xc2\xa4\x40\xba\xd8\xa7\x4c\xaa\x6b\xa1\x43\n\xab\x48\xa5\xce\xb6\x57\xb9\x4c\x35\x30\xa1\x41\xab\x48\xb1\xe6\xa7\x43\xa9\xf3\x31\x30\x30\x30\xa1\x41\n\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xc1\xd9\xa6\xb3\xa7\x4c\xaa\x6b\xa8\x53\xbe\xc7\xb7\x7c\xa1\x43\n\xa4\x6a\xb3\xec\xa9\x4d\xa4\x70\xb3\xec\xa5\x75\xa8\xa3\xae\x5d\xb5\xa6\xa9\xce\xae\x5d\xc5\x76\xba\x58\xa4\x55\xaa\xba\xa4\x48\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xac\x46\xaa\x76\xa1\xd2\x38\xa2\x48\xa1\x41\xac\x46\xaa\x76\x39\x30\xae\xc9\xac\x4f\x31\x31\xa2\x48",
     "\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xbe\xc7\xb7\x7c\xa4\x40\xba\xd8\xa7\x4c\xaa\x6b\xa1\x41\n\xa8\xcc\xa7\xc7\xb1\xd0\xb2\xc4\xa4\x40\xad\xd3\xc1\xd9\xa4\xa3\xb7\x7c\xaa\xba\xa1\x47\n\xa4\x6a\xb3\xec\xa1\x5d\xa4\x55\xcd\xd6\xa1\x5e\xa1\x47\x7b\x31\x33\x7d\xa1\x42\x7b\x32\x37\x7d\xa1\x42\x7b\x32\x34\x7d\xa1\x42\x7b\x32\x31\x7d\n\xa4\x70\xb3\xec\xa1\x5d\xac\xa5\xb6\xa7\xa1\x5e\xa1\x47\x7b\x31\x35\x7d\xa1\x42\x7b\x31\x39\x7d\xa1\x42\x7b\x32\x34\x7d\xa1\x42\x7b\x32\x38\x7d\n\xb6\x49\xc2\xcd\xa1\x5d\xaf\xb0\xb3\xae\xa1\x5e\xa1\x47\x7b\x31\x32\x7d\xa1\x42\x7b\x31\x31\x7d\xa1\x42\x7b\x32\x34\x7d\xa1\x42\x7b\x32\x32\x7d\n\xbd\xb2\xda\x7c\xa1\x5d\xae\xe3\xae\xe1\xa1\x5e\xa1\x47\x7b\x32\x33\x7d\xa1\x42\x7b\x31\x30\x7d\xa1\x42\x7b\x32\x34\x7d\xa1\x42\x7b\x31\x37\x7d"},
    {1, 0x24, 255, 0x0, 0x5905d0, 0x5906f0, 0x0, 0, "\xb5\xd8\xaa\xfb\xa8\xd3\xb3\x58",
     "\xa6\x62\xa6\xdb\xa4\x76\xaa\xba\xbb\xe2\xa6\x61\xb1\xb4\xaf\xc1\xa1\x41\n\xa7\xda\xa4\xe8\xa6\xb3\xaa\x5a\xb1\x4e\xa8\xfc\xb6\xcb\xa1\x41\xb5\xd8\xaa\xfb\xc1\xd9\xa6\x62\xa5\x40\xa1\x43\n\xb1\xe4\xbe\xde\xb9\x4a\xa4\xa3\xa8\xec\xa1\x43\n\xa5\xfe\xb3\xa1\xaa\x5a\xb1\x4e\xb3\xa3\xb7\x7c\xab\xec\xb4\x5f\xb0\xb7\xb1\x64\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xaa\x5a\xa4\x4f\xa1\xd2\x36\xa2\x48\xa1\x41\xaa\x5a\xa4\x4f\x39\x30\xae\xc9\xac\x4f\x31\x35\xa2\x48",
     "\xa7\xda\xa4\xe8\xa5\xfe\xb3\xa1\xaa\x5a\xb1\x4e\xab\xec\xb4\x5f\xb0\xb7\xb1\x64\xa1\x43"},
    {1, 0x25, 255, 0x0, 0x58fe40, 0x590080, 0x0, 0, "\xab\x6e\xa4\x73\xa9\xb5\xb9\xd8",
     "\xab\xf4\xb3\x58\xb9\x4c\xba\xde\xe0\x78\xa1\x41\xba\xde\xe0\x78\xa4\xb4\xa6\x62\xb3\xa5\xa1\x43\n\xa8\xec\xae\xdb\xb6\xa7\xb1\xb4\xaf\xc1\xa1\x41\xb8\xea\xaa\xf7\xb6\x57\xb9\x4c\x32\x35\x30\x30\xa1\x43\n\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xb9\xd8\xa9\x52\xb7\x7c\xb4\xa3\xb0\xaa\xa8\xec\xb3\xcc\xb0\xaa\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb4\xbc\xa4\x4f\xa1\xd2\x33\xa2\x48\xa1\x41\xb4\xbc\xa4\x4f\x39\x30\xae\xc9\xac\x4f\x33\x30\xa2\x48",
     "" "\x1b[1b" "\xac\x4f" "\x1b[b" "\xa1\x47\xb8\xea\xaa\xf7\xa1\xd0\x35\x30\x30\xa1\x41\n\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xb9\xd8\xa9\x52\xc5\xdc\xa6\xa8\xb3\xcc\xb0\xaa\xaa\xba\x37\xa1\x43\n" "\x1b[1b" "\xa7\x5f" "\x1b[b" "\xa1\x47\xa8\xe2\xa4\x48\xc2\xf7\xb6\x7d\xa1\x41\xa8\x53\xa6\xb3\xc5\xdc\xa4\xc6\xa1\x41\n\xa5\x48\xab\xe1\xc1\xd9\xa5\x69\xa5\x48\xa6\x41\xb9\x4a\xa8\xec\xa1\x43"},
    {1, 0x26, 255, 0x0, 0x590b70, 0x590d60, 0x590bb0, 4, "\xa6\x57\xa4\x68\xc1\xbf\xb9\x44",
     "\xb9\x4a\xa8\xec\xa4\x5f\xa6\x4e\xa1\x42\xb5\xd8\xaa\xfb\xa1\x42\xf2\xa5\xbf\xc5\xa9\xce\xa5\xaa\xb7\x4f\xa1\x43\n\xab\x48\xa5\xce\xb6\x57\xb9\x4c\x37\x30\xa1\x41\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xa8\x53\xa6\xb3\xad\xab\xb6\xcb\xa1\x43\n\xa8\x43\xa4\x48\xa8\x43\xad\xd3\xb6\xd5\xa4\x4f\xa4\x40\xa6\xb8\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xac\x46\xaa\x76\xa1\xd2\x36\xa2\x48\xa1\x41\xac\x46\xaa\x76\x39\x30\xae\xc9\xac\x4f\x31\x35\xa2\x48",
     "" "\x1b[1b" "\xae\x65\xb3\x5c" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xcf\x33\xa1\x41\xbe\xc7\xb7\x7c\xa4\x40\xba\xd8\xa7\x4c\xaa\x6b\xa1\x43\n\xa8\xcc\xa7\xc7\xb1\xd0\xb2\xc4\xa4\x40\xad\xd3\xc1\xd9\xa4\xa3\xb7\x7c\xaa\xba\xa1\x47\n\xa4\x5f\xa6\x4e\xa1\x5d\xb3\x5c\xa9\xf7\xa1\x5e\xa1\x47\x7b\x32\x33\x7d\xa1\x42\x7b\x31\x34\x7d\xa1\x42\x7b\x32\x36\x7d\xa1\x42\x7b\x33\x30\x7d\n\xb5\xd8\xaa\xfb\xa1\x5d\xaf\xb0\xb3\xae\xa1\x5e\xa1\x47\x7b\x32\x31\x7d\xa1\x42\x7b\x32\x32\x7d\xa1\x42\x7b\x32\x39\x7d\xa1\x42\x7b\x32\x35\x7d\n\xf2\xa5\xbf\xc5\xa1\x5d\xc1\xb8\xb6\xa7\xa1\x5e\xa1\x47\x7b\x32\x37\x7d\xa1\x42\x7b\x32\x34\x7d\xa1\x42\x7b\x31\x39\x7d\xa1\x42\x7b\x32\x32\x7d\n\xa5\xaa\xb7\x4f\xa1\x5d\xa6\xa8\xb3\xa3\xa1\x5e\xa1\x47\x7b\x32\x30\x7d\xa1\x42\x7b\x32\x33\x7d\xa1\x42\x7b\x32\x36\x7d\xa1\x42\x7b\x33\x30\x7d\n" "\x1b[1b" "\xb3\x42\xb1\xd9" "\x1b[b" "\xa1\x47\xb9\xef\xa4\xe8\xa6\xba\xa4\x60\xa1\x41\xab\x48\xa5\xce\xa1\xd0\x32\xa1\x41\n\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xad\xab\xb6\xcb\xa1\x41\xb9\xd8\xa9\x52\xad\xb0\xa8\xec\x31\xa1\x43"},
    {1, 0x27, 255, 0x0, 0x5913d0, 0x5915f0, 0x0, 0, "\xa5\xaa\xb7\x4f\xb6\xc7\xb1\xc2\xa5\x50\xb9\x44",
     "\xa8\xec\xae\x6f\xac\xdc\xb1\xb4\xaf\xc1\xa1\x41\xa5\xaa\xb7\x4f\xa4\xb4\xa6\x62\xb3\xa5\xa1\x41\n\xb9\x50\xa5\xd2\xa4\xd1\xae\xd1\xa6\x62\xa5\x4c\xa8\xad\xa4\x57\xa1\x41\n\xb8\xea\xaa\xf7\xb6\x57\xb9\x4c\x31\x35\x30\x30\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb2\xce\xb2\x76\xa1\xd2\x33\xa2\x48\xa1\x41\xb2\xce\xb2\x76\x39\x30\xae\xc9\xac\x4f\x33\x30\xa2\x48",
     "" "\x1b[1b" "\xa4\xb9\xbf\xd5" "\x1b[b" "\xa1\x47\xb8\xea\xaa\xf7\xa1\xd0\x35\x30\x30\xa1\x41\xb1\x6f\xa8\xec\xb9\x50\xa5\xd2\xa4\xd1\xae\xd1\xa1\x43\n" "\x1b[1b" "\xa9\xda\xb5\xb4" "\x1b[b" "\xa1\x47\xb8\xea\xaa\xf7\xa1\xd0\x31\x30\x30\xa1\x41\xa4\xb0\xbb\xf2\xb3\xa3\xa8\x53\xa6\xb3\xa1\x43"},
    {1, 0x28, 255, 0x0, 0x5916d0, 0x5918e0, 0x0, 0, "\xa5\xaa\xb7\x4f\xb0\x51\xa6\x5e\xa4\xd1\xae\xd1",
     "\xb1\x61\xb5\xdb\xb9\x50\xa5\xd2\xa4\xd1\xae\xd1\xaa\xba\xaa\x5a\xb1\x4e\xa8\xec\xae\x6f\xac\xdc\xb1\xb4\xaf\xc1\xa1\x41\n\xa5\xaa\xb7\x4f\xa4\xb4\xa6\x62\xb3\xa5\xa1\x41\n\xb3\x6f\xa6\x57\xaa\x5a\xb1\x4e\xc1\xd9\xa6\xb3\xa7\x4c\xaa\x6b\xa5\x69\xbe\xc7\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb2\xce\xb2\x76\xa1\xd2\x36\xa2\x48\xa1\x41\xb2\xce\xb2\x76\x39\x30\xae\xc9\xac\x4f\x31\x35\xa2\x48",
     "" "\x1b[1b" "\xa4\xb9\xbf\xd5" "\x1b[b" "\xa1\x47\xa4\xd1\xae\xd1\xa5\x69\xa5\x48\xaf\x64\xb5\xdb\xa1\x41\n\xc1\xd9\xbe\xc7\xb7\x7c\xa4\x40\xba\xd8\xa7\x4c\xaa\x6b\xa1\x41\xa8\xcc\xa7\xc7\xac\x4f\n\x7b\x32\x36\x7d\xa1\x42\x7b\x33\x30\x7d\xa1\x42\x7b\x32\x39\x7d\xa1\x42\x7b\x32\x32\x7d\xa1\x43\n" "\x1b[1b" "\xa9\xda\xb5\xb4" "\x1b[b" "\xa1\x47\xb9\x50\xa5\xd2\xa4\xd1\xae\xd1\xb3\x51\xa5\xaa\xb7\x4f\xae\xb3\xa8\xab\xa1\x41\n\xa8\x53\xa6\xb3\xa8\xe4\xa5\x4c\xa6\x6e\xb3\x42\xa1\x43"},
    {1, 0x29, 255, 0x0, 0x58fb70, 0x58fbd0, 0x0, 0, "\xb9\x4a\xa8\xa3\xf2\xa5\xbf\xc5",
     "\xa6\x62\xa6\xdb\xa4\x76\xaa\xba\xbb\xe2\xa6\x61\xb1\xb4\xaf\xc1\xa1\x41\xf2\xa5\xbf\xc5\xc1\xd9\xa6\x62\xa5\x40\xa1\x41\n\xab\x48\xa5\xce\xa7\x43\xa9\xf3\x32\x30\x30\xa1\x41\n\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xa8\x53\xa6\xb3\xad\xab\xb6\xcb\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb4\xbc\xa4\x4f\xa1\xd2\x33\x30\xa2\x48\xa1\x41\xb4\xbc\xa4\x4f\x39\x30\xae\xc9\xac\x4f\x33\xa2\x48",
     "" "\x1b[1b" "\xb5\x4c\xb5\xf8" "\x1b[b" "\xa1\x47\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xb4\xbc\xa4\x4f\xa4\xa3\xa8\xec\x31\x31\x35\xae\xc9\xa1\x41\n\xb4\xbc\xa4\x4f\xa1\xcf\x32\xa1\x41\x31\x31\x35\xa5\x48\xa4\x57\xab\x68\xac\x4f\xab\x48\xa5\xce\xa1\xcf\x32\xa1\x43\n" "\x1b[1b" "\xb3\x42\xb1\xd9" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32\xa1\x41\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xad\xab\xb6\xcb\xa1\x43"},
    {1, 0x2a, 255, 0x0, 0x591c30, 0x591ed0, 0x0, 0, "\xb4\xc0\xf2\xa5\xbf\xc5\xa1\x42\xa5\xaa\xb7\x4f\xa5\x49\xbf\xfa",
     "\xf2\xa5\xbf\xc5\xa9\xce\xa5\xaa\xb7\x4f\xc1\xd9\xa6\x62\xa5\x40\xa1\x41\xab\x48\xa5\xce\xa7\x43\xa9\xf3\x33\x30\x30\xa1\x41\n\xb8\xea\xaa\xf7\xb6\x57\xb9\x4c\x33\x30\x30\x30\xa1\x41\n\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xa8\x53\xa6\xb3\xad\xab\xb6\xcb\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb4\xbc\xa4\x4f\xa1\xd2\x32\x30\xa2\x48\xa1\x41\xb4\xbc\xa4\x4f\x39\x30\xae\xc9\xac\x4f\x34\xa2\x48",
     "" "\x1b[1b" "\xa4\xb9\xbf\xd5" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xcf\x32\xa1\x41\xb8\xea\xaa\xf7\xa1\xd0\x32\x30\x30\n\xa1\x5d\xac\x46\xaa\x76\x31\x30\x30\xa5\x48\xa4\x57\xa5\x75\xad\x6e\x31\x30\x30\xa1\x5e\xa1\x43\n" "\x1b[1b" "\xb1\xd9\xb1\xfe" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32\xa1\x41\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xad\xab\xb6\xcb\xa1\x43"},
    {1, 0x2b, 16, 0x0, 0x591010, 0x591270, 0x0, 0, "\xc5\xab\xa6\x5e\xbd\xb2\xda\x7c",
     "\x31\x39\x35\xa6\x7e\xa8\xec\x32\x30\x37\xa6\x7e\xa1\x41\xa8\xec\xa5\xad\xb6\xa7\xb1\xb4\xaf\xc1\xa1\x43\n\xab\x48\xb1\xe6\xb6\x57\xb9\x4c\x33\x30\x30\xa1\x41\xab\x48\xa5\xce\xa7\x43\xa9\xf3\x31\x30\x30\x30\xa1\x41\n\xb8\xea\xaa\xf7\xb6\x57\xb9\x4c\x33\x30\x30\x30\xa1\x41\xbd\xb2\xda\x7c\xc1\xd9\xa6\x62\xa5\x40\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xac\x46\xaa\x76\xa1\xd2\x33\xa2\x48\xa1\x41\xac\x46\xaa\x76\x39\x30\xae\xc9\xac\x4f\x33\x30\xa2\x48",
     "" "\x1b[1b" "\xac\x4f" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xcf\x32\xa1\x41\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xb4\xbc\xa4\x4f\xa1\xcf\x32\xa1\x41\n\xb8\xea\xaa\xf7\xb7\x7c\xb0\x68\xa6\x5e\xa8\xd3\xa1\x43\xa8\xc3\xbe\xc7\xb7\x7c\xa4\x40\xba\xd8\xa7\x4c\xaa\x6b\xa1\x41\n\xa8\xcc\xa7\xc7\xac\x4f\x7b\x31\x30\x7d\xa1\x42\x7b\x32\x35\x7d\xa1\x42\x7b\x32\x32\x7d\xa1\x42\n\x7b\x32\x39\x7d\xa1\x43\xb3\xa3\xb7\x7c\xa4\x46\xb4\x4e\xa7\xef\xa6\xa8\xac\x46\xaa\x76\xa1\xcf\x32\xa1\x43\n" "\x1b[1b" "\xa7\x5f" "\x1b[b" "\xa1\x47\xbd\xb2\xda\x7c\xa4\xa3\xb7\x7c\xa6\x41\xa6\x5e\xa8\xd3\xa1\x41\n\xb3\x6f\xad\xd3\xa8\xc6\xa5\xf3\xa4\x5d\xa4\xa3\xa6\x41\xb5\x6f\xa5\xcd\xa1\x43"},
    {1, 0x2c, 255, 0x0, 0x592c30, 0x592ee0, 0x0, 0, "\xa5\xc1\xb2\xb3\xa8\x44\xa7\x55",
     "\xa6\x62\xa6\xdb\xa4\x76\xaa\xba\xbb\xe2\xa6\x61\xb1\xb4\xaf\xc1\xa1\x41\xab\x48\xa5\xce\xa7\x43\xa9\xf3\x32\x35\x30\xa1\x41\n\xb8\xea\xaa\xf7\xa9\x4d\xa7\x4c\xc2\xb3\xb3\xa3\xb6\x57\xb9\x4c\x33\x30\x30\x30\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xac\x46\xaa\x76\xa1\xd2\x32\x30\xa2\x48\xa1\x41\xac\x46\xaa\x76\x39\x30\xae\xc9\xac\x4f\x34\xa2\x48",
     "" "\x1b[1b" "\xac\x49\xbb\x50\xaa\xf7\xbf\xfa" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xcf\x32\xa1\x41\n\xb8\xea\xaa\xf7\xb4\xee\xa4\xd6\xa1\x5d\x31\x32\x30\xa1\xd0\xac\x46\xaa\x76\xa1\x5e\xa1\xd1\x34\xa1\x43\n" "\x1b[1b" "\xac\x49\xbb\x50\xa7\x4c\xc2\xb3" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xcf\x32\xa1\x41\n\xa7\x4c\xc2\xb3\xb4\xee\xa4\xd6\xa1\x5d\x31\x32\x30\xa1\xd0\xb4\xbc\xa4\x4f\xa1\x5e\xa1\xd1\x36\xa1\x43\n" "\x1b[1b" "\xb5\x4c\xb5\xf8" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32\xa1\x43"},
    {1, 0x2d, 255, 0x0, 0x592650, 0x5926b0, 0x0, 0, "\xb8\x71\xab\x69\xa7\x4c",
     "\xa6\x62\xa6\xdb\xa4\x76\xaa\xba\xbb\xe2\xa6\x61\xb1\xb4\xaf\xc1\xa1\x41\xac\x4b\xa4\xd1\xa9\xce\xac\xee\xa4\xd1\xa1\x41\n\xab\x48\xa5\xce\xa7\x43\xa9\xf3\x33\x30\x30\xa1\x41\xc1\x60\xa7\x4c\xa4\x4f\xa7\x43\xa9\xf3\x32\xb8\x55\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb2\xce\xb2\x76\xa1\xd2\x36\xa2\x48\xa1\x41\xb2\xce\xb2\x76\x39\x30\xae\xc9\xac\x4f\x31\x35\xa2\x48",
     "" "\x1b[1b" "\xa4\xb9\xbf\xd5" "\x1b[b" "\xa1\x47\xa5\x58\xb5\x6f\xaa\xba\xab\xb0\xbc\x57\xa5\x5b\xa4\x68\xa7\x4c\xa1\x41\n\xa4\x48\xbc\xc6\xac\x4f\xb2\xce\xb2\x76\xa1\xd1\x32\x30\xa1\x43\n" "\x1b[1b" "\xa9\xda\xb5\xb4" "\x1b[b" "\xa1\x47\xa8\x53\xa6\xb3\xc5\xdc\xa4\xc6\xa1\x43"},
    {1, 0x2e, 255, 0x0, 0x5922c0, 0x592320, 0x0, 0, "\xc3\x67\xaa\x76\xb4\x63\xa4\x48",
     "\xa6\x62\xa6\xdb\xa4\x76\xaa\xba\xbb\xe2\xa6\x61\xb1\xb4\xaf\xc1\xa1\x41\xae\x4c\xa4\xd1\xa9\xce\xa5\x56\xa4\xd1\xa1\x41\n\xab\x48\xa5\xce\xa7\x43\xa9\xf3\x32\x30\x30\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xac\x46\xaa\x76\xa1\xd2\x31\x35\xa2\x48\xa1\x41\xac\x46\xaa\x76\x39\x30\xae\xc9\xac\x4f\x36\xa2\x48",
     "" "\x1b[1b" "\xaa\x5a\xa4\x4f\xb8\xd1\xa8\x4d" "\x1b[b" "\xa1\x47\xa6\xa8\xa5\x5c\xb2\x76\xac\x4f\xaa\x5a\xa4\x4f\xa2\x48\n" "\x1b[1b" "\xac\x46\xaa\x76\xb8\xd1\xa8\x4d" "\x1b[b" "\xa1\x47\xa6\xa8\xa5\x5c\xb2\x76\xac\x4f\xac\x46\xaa\x76\xa2\x48\n\xa1\x5d\xa8\xe2\xba\xd8\xb3\xa3\xa6\xdc\xa4\xd6\x35\x30\xa2\x48\xa1\x5e\n" "\x1b[4b" "\xa6\xa8\xa5\x5c" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xcf\x32\n" "\x1b[2b" "\xa5\xa2\xb1\xd1" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32\n" "\x1b[1b" "\xa9\xda\xb5\xb4" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32"},
    {1, 0x2f, 255, 0x0, 0x5932b0, 0x593310, 0x0, 0, "\xa6\xac\xa8\xfc\xb8\xec\xb8\xef",
     "\xa6\x62\xa6\xdb\xa4\x76\xaa\xba\xbb\xe2\xa6\x61\xb1\xb4\xaf\xc1\xa1\x41\xab\x48\xa5\xce\xa7\x43\xa9\xf3\x37\x30\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb4\xbc\xa4\x4f\xa1\xd2\x31\x35\xa2\x48\xa1\x41\xb4\xbc\xa4\x4f\x39\x30\xae\xc9\xac\x4f\x36\xa2\x48",
     "" "\x1b[1b" "\xa4\xb9\xbf\xd5" "\x1b[b" "\xa1\x47\xb8\xea\xaa\xf7\xa1\xcf\x35\x30\xa1\x41\xab\x48\xa5\xce\xa1\xd0\x32\xa1\x43\n" "\x1b[1b" "\xad\x6e\xa8\x44\xb0\x6c\xa5\x5b" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32\xa1\x41\n\xb8\xea\xaa\xf7\xbc\x57\xa5\x5b\xac\x46\xaa\x76\xa1\xd1\x32\xa1\xcf\x35\x30\xa1\x41\xa4\x40\xa9\x77\xa6\xa8\xa5\x5c\xa1\x43\n" "\x1b[1b" "\xa9\xda\xb5\xb4" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xcf\x32\xa1\x43"},
    {1, 0x30, 255, 0x0, 0x592fc0, 0x593020, 0x0, 0, "\xae\xc8\xa4\x48\xb8\x67\xb0\xd3",
     "\xa6\x62\xa6\xdb\xa4\x76\xaa\xba\xbb\xe2\xa6\x61\xb1\xb4\xaf\xc1\xa1\x41\xab\x48\xa5\xce\xa7\x43\xa9\xf3\x32\x35\x30\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xac\x46\xaa\x76\xa1\xd2\x31\x35\xa2\x48\xa1\x41\xac\x46\xaa\x76\x39\x30\xae\xc9\xac\x4f\x36\xa2\x48",
     "" "\x1b[1b" "\xa4\xb9\xbf\xd5" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xcf\x32\xa1\x43\n" "\x1b[1b" "\xad\x6e\xa8\x44\xaa\xf7\xbf\xfa" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32\xa1\x41\n\xb8\xea\xaa\xf7\xbc\x57\xa5\x5b\xac\x46\xaa\x76\xa1\xd1\x32\xa1\xcf\x31\x30\xa1\x43\n" "\x1b[1b" "\xa9\xda\xb5\xb4" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32\xa1\x43"},
    {1, 0x31, 255, 0x0, 0x592940, 0x592b20, 0x0, 0, "\xa5\xc1\xb6\xa1\xbc\x79\xa8\xe5",
     "\xa6\x62\xa6\xdb\xa4\x76\xaa\xba\xbb\xe2\xa6\x61\xb1\xb4\xaf\xc1\xa1\x41\xac\x4b\xa4\xd1\xa9\xce\xac\xee\xa4\xd1\xa1\x41\n\xab\x48\xa5\xce\xa7\x43\xa9\xf3\x32\x35\x30\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xac\x46\xaa\x76\xa1\xd2\x33\x34\xa2\x48\xa1\x41\xac\x46\xaa\x76\x39\x30\xae\xc9\xac\x4f\x32\xa2\x48",
     "" "\x1b[1b" "\xa4\xb9\xbf\xd5" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xcf\x32\xa1\x43\n" "\x1b[1b" "\xa9\xda\xb5\xb4" "\x1b[b" "\xa1\x47\xa8\x53\xa6\xb3\xc5\xdc\xa4\xc6\xa1\x43\n" "\x1b[1b" "\xb3\x42\xb1\xd9" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x34\xa1\x43"},
    {1, 0x32, 255, 0x0, 0x58f790, 0x58fa70, 0x0, 0, "\xac\xb0\xa5\xc1\xb0\xa3\xa7\xaf",
     "\xa6\x62\xa6\xdb\xa4\x76\xaa\xba\xbb\xe2\xa6\x61\xb1\xb4\xaf\xc1\xa1\x41\xae\x4c\xa4\xd1\xa9\xce\xa5\x56\xa4\xd1\xa1\x41\n\xab\x48\xa5\xce\xa7\x43\xa9\xf3\x32\x36\x30\xa1\x41\n\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xa8\x53\xa6\xb3\xad\xab\xb6\xcb\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xac\x46\xaa\x76\xa1\xd2\x38\xa2\x48\xa1\x41\xac\x46\xaa\x76\x39\x30\xae\xc9\xac\x4f\x31\x31\xa2\x48",
     "" "\x1b[1b" "\xaa\x5a\xa4\x4f\xb8\xd1\xa8\x4d" "\x1b[b" "\xa1\x47\xa6\xa8\xa5\x5c\xb2\x76\xac\x4f\xaa\x5a\xa4\x4f\xa2\x48\n" "\x1b[1b" "\xac\x46\xaa\x76\xb8\xd1\xa8\x4d" "\x1b[b" "\xa1\x47\xa6\xa8\xa5\x5c\xb2\x76\xac\x4f\xac\x46\xaa\x76\xa2\x48\n\xa1\x5d\xa8\xe2\xba\xd8\xb3\xa3\xa6\xdc\xa4\xd6\x35\x30\xa2\x48\xa1\x5e\n" "\x1b[4b" "\xa6\xa8\xa5\x5c" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xcf\x32\xa1\x41\xb8\xea\xaa\xf7\xa1\xcf\x32\x30\x30\n" "\x1b[2b" "\xa5\xa2\xb1\xd1" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32\xa1\x41\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xad\xab\xb6\xcb\n" "\x1b[1b" "\xa9\xda\xb5\xb4" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32"},
    {1, 0x33, 255, 0x0, 0x58ed20, 0x58f0d0, 0x0, 0, "\xc5\x58\xb3\x76\xb8\xe9\xad\xea",
     "\xa6\x62\xa6\xdb\xa4\x76\xaa\xba\xbb\xe2\xa6\x61\xb1\xb4\xaf\xc1\xa1\x41\xab\x48\xa5\xce\xa7\x43\xa9\xf3\x32\x36\x30\xa1\x41\n\xb8\xea\xaa\xf7\xb6\x57\xb9\x4c\x32\x30\x30\x30\xa1\x41\n\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xa8\x53\xa6\xb3\xad\xab\xb6\xcb\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb2\xce\xb2\x76\xa1\xd2\x32\x35\xa2\x48\xa1\x41\xb2\xce\xb2\x76\x39\x30\xae\xc9\xac\x4f\x33\xa2\x48",
     "" "\x1b[1b" "\xb0\x51\xa5\xef" "\x1b[b" "\xa1\x47\xa6\xa8\xa5\x5c\xb2\x76\xac\x4f\xb2\xce\xb2\x76\xa2\x48\xa1\x41\xa6\xdc\xa4\xd6\x35\x30\xa2\x48\n" "\x1b[4b" "\xa6\xa8\xa5\x5c" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xcf\x32\n" "\x1b[2b" "\xa5\xa2\xb1\xd1" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32\xa1\x41\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xad\xab\xb6\xcb\n" "\x1b[1b" "\xa5\x48\xaa\xf7\xbf\xfa\xc3\x68\xac\x58" "\x1b[b" "\xa1\x47\xa4\x40\xa9\x77\xa6\xa8\xa5\x5c\xa1\x41\xab\x48\xa5\xce\xa1\xcf\x31\xa1\x41\n\xb8\xea\xaa\xf7\xb4\xee\xa4\xd6\xa1\x5d\x31\x32\x30\xa1\xd0\xac\x46\xaa\x76\xa1\x5e\xa1\xd1\x36\xa1\x43\n" "\x1b[1b" "\xa9\xda\xb5\xb4" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32"},
    {1, 0x34, 255, 0x0, 0x58e960, 0x58ec60, 0x0, 0, "\xac\x40\xb1\xcf\xae\xc8\xa4\x48",
     "\xa6\x62\xa6\xdb\xa4\x76\xaa\xba\xbb\xe2\xa6\x61\xb1\xb4\xaf\xc1\xa1\x41\n\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xa8\x53\xa6\xb3\xad\xab\xb6\xcb\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb2\xce\xb2\x76\xa1\xd2\x33\x34\xa2\x48\xa1\x41\xb2\xce\xb2\x76\x39\x30\xae\xc9\xac\x4f\x32\xa2\x48",
     "" "\x1b[1b" "\xb0\x51\xa5\xef" "\x1b[b" "\xa1\x47\xa6\xa8\xa5\x5c\xb2\x76\xac\x4f\xb2\xce\xb2\x76\xa2\x48\n" "\x1b[4b" "\xa6\xa8\xa5\x5c" "\x1b[b" "\xa1\x47\xb8\xea\xaa\xf7\xbc\x57\xa5\x5b\xb4\xbc\xa4\x4f\xa1\xd1\x32\xa1\xcf\x35\x30\n" "\x1b[2b" "\xa5\xa2\xb1\xd1" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32\xa1\x41\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xad\xab\xb6\xcb\n" "\x1b[1b" "\xb5\x4c\xb5\xf8" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32"},
    {1, 0x35, 255, 0x0, 0x58f1b0, 0x58f650, 0x0, 0, "\xa5\xf2\xb5\xf4\xb8\xe9\xb2\xb3",
     "\xb6\xad\xaa\xf9\xa1\x42\xe5\xf9\xa4\x74\xa1\x42\xaa\xf7\xab\xb0\xa1\x42\xb4\x4d\xb6\xa7\xa1\x41\n\xa6\xd3\xa5\x42\xad\x6e\xac\x4f\xa6\xdb\xa4\x76\xaa\xba\xbb\xe2\xa6\x61\xa1\x43\n\xab\x48\xa5\xce\xa7\x43\xa9\xf3\x32\x36\x30\xa1\x41\n\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xa8\x53\xa6\xb3\xad\xab\xb6\xcb\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xaa\x5a\xa4\x4f\xa1\xd2\x34\xa2\x48\xa1\x41\xaa\x5a\xa4\x4f\x39\x30\xae\xc9\xac\x4f\x32\x32\xa2\x48",
     "" "\x1b[1b" "\xaa\x5a\xa4\x4f\xa5\xf2\xb5\xf4" "\x1b[b" "\xa9\x4d" "\x1b[1b" "\xa9\x4d\xa5\xad\xa5\xf2\xb5\xf4" "\x1b[b" "\xae\xc4\xaa\x47\xa4\x40\xbc\xcb\xa1\x41\n\xa6\xa8\xa5\x5c\xb2\x76\xac\x4f\xaa\x5a\xa4\x4f\xa2\x48\xa1\x41\xa6\xdc\xa4\xd6\x35\x30\xa2\x48\xa1\x43\n\xae\x5d\xb0\xed\xa1\x42\xa7\x66\xa5\xac\xa1\x42\xbc\x42\xb3\xc6\xa1\x42\xb0\xa8\xb6\x57\xa4\x40\xa9\x77\xa6\xa8\xa5\x5c\xa1\x43\n" "\x1b[4b" "\xa6\xa8\xa5\x5c" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xcf\x32\xa1\x41\n\xa5\x58\xb5\x6f\xaa\xba\xab\xb0\xa4\x68\xa7\x4c\xbc\x57\xa5\x5b\xaa\x5a\xa4\x4f\xa1\xd1\x31\x35\xa1\x43\n" "\x1b[2b" "\xa5\xa2\xb1\xd1" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32\xa1\x41\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xad\xab\xb6\xcb\xa1\x43\n" "\x1b[1b" "\xb5\x4c\xb5\xf8" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32\xa1\x43\n\xb6\xad\xaa\xf9\xaa\xba\xa7\x66\xa5\xac\xa1\x42\xe5\xf9\xa4\x74\xaa\xba\xbc\x42\xb3\xc6\xa1\x42\n\xaa\xf7\xab\xb0\xaa\xba\xb0\xa8\xb6\x57\xa1\x42\xb4\x4d\xb6\xa7\xaa\xba\xae\x5d\xb0\xed\xac\x4f\xa7\x67\xa5\x44\xae\xc9\xa1\x47\n\xb8\xea\xaa\xf7\xa6\x41\xa1\xcf\x31\x30\x30\x30\xa1\x41\xa4\x68\xa7\x4c\xa7\xef\xa6\xa8\xaa\x5a\xa4\x4f\xa1\xd1\x32\x35\xa1\x43"},
    {1, 0x37, 255, 0x0, 0x58e1f0, 0x58e250, 0x0, 0, "\xac\xb0\xa5\xc1\xb0\xa3\xaa\xea\xae\x60",
     "\xa6\xb3\xb2\x72\xc3\x7e\xa5\x58\xa8\x53\xaa\xba\xa6\x61\xa7\xce\xa1\x41\xab\x48\xa5\xce\xa7\x43\xa9\xf3\x32\x36\x30\xa1\x41\n\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xa8\x53\xa6\xb3\xad\xab\xb6\xcb\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xaa\x5a\xa4\x4f\xa1\xd2\x32\x30\xa2\x48\xa1\x41\xaa\x5a\xa4\x4f\x39\x30\xae\xc9\xac\x4f\x34\xa2\x48",
     "" "\x1b[1b" "\xa4\xb9\xbf\xd5" "\x1b[b" "\xa1\x47\xa6\xa8\xa5\x5c\xb2\x76\xac\x4f\xaa\x5a\xa4\x4f\xa2\x48\xa1\x41\xa6\xdc\xa4\xd6\x32\x30\xa2\x48\n" "\x1b[4b" "\xa6\xa8\xa5\x5c" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xcf\x31\xa1\x41\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xaa\x5a\xa4\x4f\xa1\xcf\x31\n" "\x1b[2b" "\xa5\xa2\xb1\xd1" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32\xa1\x41\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xad\xab\xb6\xcb\n" "\x1b[1b" "\xa9\xda\xb5\xb4" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x32"},
    {1, 0x38, 255, 0x0, 0x58e540, 0x58e6b0, 0x58e5a0, 3, "\xa9\xc7\xad\xb7\xa4\xa4\xaa\xba\xb2\x72\xc3\x7e",
     "\xa6\xe8\xaa\x65\xa1\x42\xab\xd8\xa6\x77\xa1\x42\xa9\x7b\xb7\xc5\xa1\x41\xa8\x43\xb3\x42\xa4\x40\xa6\xb8\xa1\x43\n\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xa8\x53\xa6\xb3\xad\xab\xb6\xcb\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xaa\x5a\xa4\x4f\xa1\xd2\x38\xa2\x48\xa1\x41\xaa\x5a\xa4\x4f\x39\x30\xae\xc9\xac\x4f\x31\x31\xa2\x48",
     "" "\x1b[1b" "\xbe\xd4\xb0\xab" "\x1b[b" "\xa1\x47\xad\x6e\xa5\xfd\xb7\x7c\x7b\x31\x7d\xa9\xce\x7b\x32\x38\x7d\xa1\x41\n\xa6\xa8\xa5\x5c\xb2\x76\xac\x4f\xaa\x5a\xa4\x4f\xa1\xd2\x35\xa2\x48\xa1\x41\xa4\xa3\xb7\x7c\xb4\x4e\xa5\xb2\xb1\xd1\xa1\x43\n" "\x1b[4b" "\xa6\xa8\xa5\x5c" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xcf\x32\xa1\x41\xaa\x5a\xa4\x4f\xa1\xcf\x32\xa1\x41\xbe\xc7\xb7\x7c\xa4\x40\xba\xd8\n\xa7\x4c\xaa\x6b\xa1\x41\xa8\xcc\xa7\xc7\xb1\xd0\xb2\xc4\xa4\x40\xad\xd3\xc1\xd9\xa4\xa3\xb7\x7c\xaa\xba\xa1\x47\n\xa6\xe8\xaa\x65\xa1\x47\x7b\x31\x31\x7d\xa1\x42\x7b\x32\x34\x7d\xa1\x42\x7b\x32\x32\x7d\xa1\x42\x7b\x33\x30\x7d\xa1\x42\x7b\x32\x36\x7d\n\xa9\x7b\xb7\xc5\xa1\x47\x7b\x31\x30\x7d\xa1\x42\x7b\x32\x33\x7d\xa1\x42\x7b\x31\x38\x7d\xa1\x42\x7b\x32\x36\x7d\xa1\x42\x7b\x32\x39\x7d\n\xab\xd8\xa6\x77\xa1\x47\x7b\x31\x33\x7d\xa1\x42\x7b\x32\x34\x7d\xa1\x42\x7b\x38\x7d\xa1\x42\x7b\x32\x39\x7d\xa1\x42\x7b\x33\x30\x7d\n" "\x1b[2b" "\xa5\xa2\xb1\xd1" "\x1b[b" "\xa1\x47\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xad\xab\xb6\xcb\xa1\x41\xb9\xd8\xa9\x52\xa1\xd0\x31\n" "\x1b[1b" "\xb0\x6b\xa8\xab" "\x1b[b" "\xa1\x47\xa8\x53\xa6\xb3\xc5\xdc\xa4\xc6\n\xa4\xa3\xba\xde\xb5\xb2\xaa\x47\xa1\x41\xb3\x6f\xad\xd3\xa6\x61\xa4\xe8\xb3\xa3\xa4\xa3\xb7\x7c\xa6\x41\xb5\x6f\xa5\xcd\xa1\x43"},
    {1, 0x39, 20, 0x0, 0x58c8e0, 0x58ca80, 0x0, 0, "\xbb\xc9\xb3\xb6\xa5\x78",
     "\xbf\xf3\xac\x4f\xa6\xdb\xa4\x76\xaa\xba\xbb\xe2\xa6\x61\xa1\x41\xbb\xc9\xb3\xb6\xa6\x62\xa7\xda\xa4\xe8\xa4\xe2\xa4\xa4\xa1\x41\n\xa9\x78\xc0\xef\xb0\xf7\xb0\xaa\xa1\x41\xb8\xea\xaa\xf7\xb6\x57\xb9\x4c\x32\x35\x30\x30\x30\xa1\x43\n\xa7\x67\xa5\x44\xa5\xbb\xa4\x48\xb9\x4a\xa4\xa3\xa8\xec\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb1\xf8\xa5\xf3\xb2\xc5\xa6\x58\xb4\x4e\xb7\x7c\xb5\x6f\xa5\xcd",
     "" "\x1b[1b" "\xac\x4f" "\x1b[b" "\xa1\x47\xb8\xea\xaa\xf7\xa1\xd0\x31\x30\x30\x30\x30\xa1\x41\xab\x48\xa5\xce\xa1\xcf\x35\xa1\x41\n\xa4\xa7\xab\xe1\xa4\xa3\xa6\x41\xb5\x6f\xa5\xcd\xa1\x43\n" "\x1b[1b" "\xa7\x5f" "\x1b[b" "\xa1\x47\xa8\x53\xa6\xb3\xc5\xdc\xa4\xc6\xa1\x41\xa5\x48\xab\xe1\xc1\xd9\xb7\x7c\xa6\x41\xb0\xdd\xa1\x43"},
    {1, 0x3a, 255, 0x0, 0x58cb80, 0x58d040, 0x58cbc0, 12, "\xa5\xdf\xb8\x4f\xb2\xbd\xaa\xc1",
     "\xb8\xea\xaa\xf7\xb6\x57\xb9\x4c\x34\x30\x30\x30\xa1\x41\xab\x48\xa5\xce\x38\x31\xa8\xec\x39\x39\x39\xa1\x43\n\xa8\x43\xb3\x42\xa4\x40\xa6\xb8\xa1\x43\n\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xaf\xe0\xa4\x4f\xa5\x5b\x32\xa1\x41\xa8\xc3\xbe\xc7\xb7\x7c\xa4\x40\xba\xd8\xa7\x4c\xaa\x6b\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb4\xbc\xa4\x4f\xa1\xd2\x34\xa2\x48\xa1\x41\xb4\xbc\xa4\x4f\x39\x30\xae\xc9\xac\x4f\x32\x32\xa2\x48",
     "" "\x1b[1b" "\xac\x4f" "\x1b[b" "\xa1\x47\xb8\xea\xaa\xf7\xa1\xd0\x31\x35\x30\x30\xa1\x41\xab\x48\xa5\xce\xa1\xcf\x32\xa1\x43\n\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xa4\x40\xb6\xb5\xaf\xe0\xa4\x4f\xa1\xcf\x32\xa1\x41\n\xa8\xc3\xbe\xc7\xb7\x7c\xa4\x40\xba\xd8\xa7\x4c\xaa\x6b\xa1\x43\n\xb3\x6f\xad\xd3\xa6\x61\xa4\xe8\xa4\xa7\xab\xe1\xa4\xa3\xa6\x41\xb5\x6f\xa5\xcd\xa1\x43\n" "\x1b[1b" "\xa7\x5f" "\x1b[b" "\xa1\x47\xa8\x53\xa6\xb3\xc5\xdc\xa4\xc6\xa1\x41\xa5\x48\xab\xe1\xc1\xd9\xa5\x69\xa5\x48\xa6\x41\xa8\xd3\xa1\x43"},
    {1, 0x3b, 255, 0x0, 0x58d130, 0x58d5e0, 0x58d170, 16, "\xab\xf9\xc4\x5f\xaa\xab\xb2\xbd\xaa\xc1",
     "\xb1\x61\xb5\xdb\xb9\xef\xc0\xb3\xc4\x5f\xaa\xab\xaa\xba\xaa\x5a\xb1\x4e\xa8\xec\xb7\xed\xa6\x61\xb1\xb4\xaf\xc1\xa1\x41\n\xb8\xea\xaa\xf7\xb6\x57\xb9\x4c\x33\x35\x30\x30\xa1\x41\xab\x48\xa5\xce\xa7\x43\xa9\xf3\x31\x30\x30\x30\xa1\x43\n\xa8\x43\xb3\x42\xa4\x40\xa6\xb8\xa1\x43\n\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xaf\xe0\xa4\x4f\xa5\x5b\x32\xa1\x41\xa8\xc3\xbe\xc7\xb7\x7c\xa4\x40\xba\xd8\xa7\x4c\xaa\x6b\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb1\xf8\xa5\xf3\xb2\xc5\xa6\x58\xb4\x4e\xb7\x7c\xb5\x6f\xa5\xcd",
     "" "\x1b[1b" "\xac\x4f" "\x1b[b" "\xa1\x47\xb8\xea\xaa\xf7\xa1\xd0\x31\x30\x30\x30\xa1\x41\xab\x48\xa5\xce\xa1\xcf\x31\xa1\x43\n\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xa4\x40\xb6\xb5\xaf\xe0\xa4\x4f\xa1\xcf\x32\xa1\x41\n\xa8\xc3\xbe\xc7\xb7\x7c\xa4\x40\xba\xd8\xa7\x4c\xaa\x6b\xa1\x41\xc4\x5f\xaa\xab\xa4\xa3\xb7\x7c\xae\xf8\xa5\xa2\xa1\x43\n\xb3\x6f\xad\xd3\xa6\x61\xa4\xe8\xa4\xa7\xab\xe1\xa4\xa3\xa6\x41\xb5\x6f\xa5\xcd\xa1\x43\n" "\x1b[1b" "\xa7\x5f" "\x1b[b" "\xa1\x47\xa8\x53\xa6\xb3\xc5\xdc\xa4\xc6\xa1\x41\xa5\x48\xab\xe1\xc1\xd9\xa5\x69\xa5\x48\xa6\x41\xa8\xd3\xa1\x43"},
    {1, 0x3c, 255, 0x0, 0x58d6c0, 0x58d9b0, 0x58d700, 9, "\xa7\x4c\xaa\x6b\xb0\x56\xbd\x6d",
     "\xb8\xea\xaa\xf7\xb6\x57\xb9\x4c\x32\x35\x30\x30\xa1\x41\xa7\x4c\xa4\x4f\xb6\x57\xb9\x4c\x31\xb8\x55\xa1\x41\n\xa5\x58\xb5\x6f\xaa\xba\xaa\x5a\xb1\x4e\xb8\xd3\xa8\x74\xbc\xf4\xbd\x6d\xab\xd7\xa7\x43\xa9\xf3\x36\x30\x30\xa1\x43\n\xbc\xf4\xbd\x6d\xab\xd7\xbc\x57\xa5\x5b\xb2\xce\xb2\x76\xaa\xba\xa5\x7c\xa4\xc0\xa4\xa7\xa4\x40\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xb2\xce\xb2\x76\xa1\xd2\x35\xa2\x48\xa1\x41\xb2\xce\xb2\x76\x39\x30\xae\xc9\xac\x4f\x31\x38\xa2\x48",
     "" "\x1b[1b" "\xc0\xb3\xa4\xb9" "\x1b[b" "\xa1\x47\xb8\xea\xaa\xf7\xa1\xd0\x35\x30\x30\xa1\x41\xb8\xd3\xa8\x74\xbc\xf4\xbd\x6d\xab\xd7\n\xbc\x57\xa5\x5b\xb2\xce\xb2\x76\xaa\xba\xa5\x7c\xa4\xc0\xa4\xa7\xa4\x40\xa1\x41\xa4\x57\xad\xad\x31\x30\x30\x30\xa1\x43\n" "\x1b[1b" "\xa9\xf1\xb1\xf3" "\x1b[b" "\xa1\x47\xa8\x53\xa6\xb3\xc5\xdc\xa4\xc6\xa1\x43"},
    {1, 0x3d, 255, 0x0, 0x58da90, 0x58dda0, 0x58dad0, 8, "\xa7\xeb\xb8\xea\xb0\xd3\xa4\x48",
     "\xab\x48\xa5\xce\xb6\x57\xb9\x4c\x35\x30\xa1\x41\xb8\xea\xaa\xf7\xb6\x57\xb9\x4c\x31\x30\x30\x30\xa1\x41\n\xb8\xea\xaa\xf7\xa9\x4d\xa7\x4c\xc2\xb3\xb3\xa3\xc1\xd9\xa8\x53\xa8\xec\xa4\x57\xad\xad\xa1\x41\n\xa8\x53\xa6\xb3\xbb\xb0\xa8\xab\xb9\x4c\xb3\x6f\xba\xd8\xb0\xd3\xa4\x48\xa1\x43\n\xb5\x6f\xa5\xcd\xb2\x76\xa1\x47\xac\x46\xaa\x76\xa1\xd2\x31\x32\xa2\x48\xa1\x41\xac\x46\xaa\x76\x39\x30\xae\xc9\xac\x4f\x37\xa2\x48",
     "" "\x1b[1b" "\xa4\xb9\xbf\xd5" "\x1b[b" "\xa1\x47\xa7\xeb\xb8\xea\x31\x30\x30\xa8\xec\xb8\xea\xaa\xf7\xaa\xba\xa4\xad\xa4\xc0\xa4\xa7\xa4\x40\xa1\x43\n\xa6\xa8\xa5\x5c\xb2\x76\xac\x4f\xac\x46\xaa\x76\xa2\x48\xa1\x41\xa6\xdc\xa4\xd6\x32\x30\xa2\x48\xa1\x43\n" "\x1b[4b" "\xa6\xa8\xa5\x5c" "\x1b[b" "\xa1\x47\xae\xb3\xa6\x5e\xa7\xeb\xb8\xea\xaa\xba\x31\x2e\x35\xad\xbf\xa1\x41\n\xa6\x41\xa5\x5b\xac\x46\xaa\x76\xa1\xd1\x34\xa1\x43\n\xb9\x41\xa6\x61\xa9\x4d\xaa\x47\xbe\xf0\xb0\xd3\xa4\x48\xa7\xef\xb5\xb9\xb5\xa5\xad\xc8\xaa\xba\xa7\x4c\xc2\xb3\xa1\x43\n" "\x1b[2b" "\xa5\xa2\xb1\xd1" "\x1b[b" "\xa1\x47\xa7\xeb\xb8\xea\xaa\xba\xbf\xfa\xa5\xfe\xb3\xa1\xb7\x6c\xa5\xa2\xa1\x43\n" "\x1b[1b" "\xa9\xda\xb5\xb4" "\x1b[b" "\xa1\x47\xa8\x53\xa6\xb3\xc5\xdc\xa4\xc6\xa1\x43\n" "\x1b[1b" "\xb3\x42\xb1\xd9\xb0\xd3\xa4\x48" "\x1b[b" "\xa1\x47\xab\x48\xa5\xce\xa1\xd0\x35\xa1\x41\n\xa5\x48\xab\xe1\xa4\xa3\xa6\x41\xb9\x4a\xa8\xec\xb3\x6f\xba\xd8\xb0\xd3\xa4\x48\xa1\x43"}
};
#define EV_N ((int)(sizeof EV / sizeof EV[0]))
#define EV_CMD 0x2b05                                         // a menu command number the game does not use
#define FO_BASE 0x1263c78
#define FO_SIZE 0xd4
#define PL_N (RG_N + CT_N)
typedef struct { DWORD *vt; int i; } EvRow;                   // a list row: answers like the game's own objects
static int __attribute__((thiscall)) evr_num(EvRow *o, DWORD col); static int __attribute__((thiscall)) evr_text(EvRow *o, DWORD out, DWORD col); static void __attribute__((thiscall)) evr_info(EvRow *o, DWORD col, DWORD *info);
static DWORD __attribute__((thiscall)) evr_rtti(EvRow *o) { return 0x616304; }
static int __attribute__((thiscall)) evr_yes(EvRow *o) { return 1; }
static int __attribute__((thiscall)) evr_none(EvRow *o) { return 0; }
static int __attribute__((thiscall)) evr_none1(EvRow *o, DWORD a) { return 0; }
static DWORD ev_vt[24] = {(DWORD)evr_rtti, (DWORD)evr_none1, (DWORD)evr_none1, (DWORD)evr_none, (DWORD)evr_yes, (DWORD)evr_none, (DWORD)evr_num, (DWORD)evr_none1, (DWORD)evr_none1, (DWORD)evr_text, (DWORD)evr_info, (DWORD)evr_none1,   // same argument counts as the game's own slots
    (DWORD)evr_none, (DWORD)evr_none, (DWORD)evr_none, (DWORD)evr_none, (DWORD)evr_none, (DWORD)evr_none, (DWORD)evr_none, (DWORD)evr_none, (DWORD)evr_none, (DWORD)evr_none, (DWORD)evr_none, (DWORD)evr_none};
static EvRow ev_row[EV_N]; static BYTE ev_st[EV_N]; static DWORD ev_fo[EV_N][8]; static int ev_nf[EV_N], ev_np[EV_N]; static BYTE ev_pl[EV_N][PL_N];   // state 0 not now, 1 can happen, 2 over
static int ev_zero;                                           // what a die shows: 0 for the events that need a zero, else 1
static int __attribute__((cdecl)) ev_dice(int max, int stream, int n) { return !ev_zero && max > 1; }   // rnd: 0 .. max - 1
static int __attribute__((cdecl)) ev_pct(int p, int stream, int n) { return !ev_zero && p > 0; }        // kakuritsu: true in p per cent of the cases
static int ev_flag(int f) { return ((get1_t)0x46f280)(0x12426c8, f); }
static int ev_ok(DWORD o) { return ((int (__attribute__((cdecl)) *)(DWORD))0x405760)(o); }
static const char *lord_name(DWORD f) {   // a force goes by its ruler
    static char b[16]; DWORD o = ((get0_t)0x441540)(f); if (!ev_ok(o)) return "";
    sprintf(b, "%.4s%.4s", (char *)(o + 0x10), (char *)(o + 0x15)); return b;
}
static void ev_dice_on(int on) {   // the two dice imports used by the conditions
    static DWORD keep[2]; static const DWORD at[2] = {0x60f2f0, 0x60f318}; DWORD o;
    for (int i = 0; i < 2; i++) { DWORD *p = (DWORD *)at[i]; VirtualProtect(p, 4, PAGE_READWRITE, &o); if (on) { keep[i] = *p; *p = i ? (DWORD)ev_dice : (DWORD)ev_pct; } else *p = keep[i]; VirtualProtect(p, 4, o, &o); }
}
static void ev_add_force(int i, DWORD f) { if (!f) return; for (int k = 0; k < ev_nf[i]; k++) if (ev_fo[i][k] == f) return; if (ev_nf[i] < 8) ev_fo[i][ev_nf[i]++] = f; }
static void ev_auto(int i) {
    static DWORD e[256]; const Evt *v = &EV[i]; memset(e, 0, sizeof e); ev_zero = v->id >= 0x18;
    ((void (__attribute__((thiscall)) *)(DWORD *, DWORD))v->ctor)(e, 0);
    if (((get0_t)v->cond)((DWORD)e)) {
        static const DWORD find[5] = {0x587640, 0x587300, 0x586ba0, 0x586860, 0x588cd0}; DWORD f = 0; ev_st[i] = 1;
        if (v->slot >= 0x100) { f = ((get0_t)find[v->slot - 0x100])((DWORD)e); if (v->slot == 0x104 && !(ev_ok(f) && ((get1_t)0x588e90)((DWORD)e, f) >= 3)) f = ((get0_t)0x588d80)((DWORD)e); }
        else if (v->slot) f = e[v->slot / 4];
        else if (v->id == 0) { DWORD o = ((DWORD (__attribute__((cdecl)) *)(DWORD))0x458b80)(0x44); f = ((get0_t)(*(DWORD **)o)[12])(o); }   // 董卓
        ev_add_force(i, f);
    }
    ((void (__attribute__((thiscall)) *)(DWORD *, int))(*(DWORD **)e)[0])(e, 0);
}
static void ev_explore(DWORD f) {   // all exploration events for one player force: any of its officers, any place its cities can explore
    static DWORD of[850]; static BYTE can[PL_N]; int no = 0; memset(can, 0, sizeof can);
    for (int i = 0; i < 850; i++) { DWORD o = OFF_BASE + i * OFF_SIZE; if (*(DWORD *)(o + 0x84) <= 3 && (DWORD)((get0_t)(*(DWORD **)o)[12])(o) == f) of[no++] = o; }
    for (int c = 0; c < CT_N; c++) {
        DWORD city = CT_BASE + c * CT_SIZE, l[8], it[256]; if (!ev_ok(city) || (DWORD)((get0_t)(*(DWORD **)city)[12])(city) != f) continue;
        ((get0_t)0x4715d0)((DWORD)l); ((get1_t)0x472130)((DWORD)l, city); int n = lst_items((DWORD)l, it, 256);
        for (int k = 0; k < n; k++) { int r = region_idx(it[k]); if (r >= 0) can[r] = 1; }
        ((get0_t)0x4715f0)((DWORD)l);
    }
    ev_zero = 0;
    for (int i = 0; i < EV_N && no; i++) {
        static DWORD e[64]; const Evt *v = &EV[i]; if (!v->x || ev_st[i] == 2) continue;
        memset(e, 0, sizeof e); ((void (__attribute__((thiscall)) *)(DWORD *, DWORD, DWORD, DWORD))v->ctor)(e, 0, of[0], region_at(0)); e[16] = f;
        for (int r = 0; r < PL_N; r++) if (can[r]) { e[15] = region_at(r); for (int k = 0; k < no; k++) { e[14] = of[k]; if (((get0_t)v->cond)((DWORD)e)) { if (!ev_pl[i][r]) ev_np[i]++; ev_pl[i][r] = 1; ev_st[i] = 1; ev_add_force(i, f); break; } } }
        ((void (__attribute__((thiscall)) *)(DWORD *, int))(*(DWORD **)e)[0])(e, 0);
    }
}
static void ev_scan(void) {
    DWORD t = GetTickCount(); memset(ev_st, 0, sizeof ev_st); memset(ev_nf, 0, sizeof ev_nf); memset(ev_np, 0, sizeof ev_np); memset(ev_pl, 0, sizeof ev_pl);
    ev_dice_on(1);
    for (int i = 0; i < EV_N; i++) if (EV[i].done != 255 && ev_flag(EV[i].done)) ev_st[i] = 2; else if (!EV[i].x) ev_auto(i);
    for (int i = 0; i < 50; i++) { DWORD f = FO_BASE + i * FO_SIZE; if (ev_ok(f) && ((get0_t)0x440030)(f) && ((get0_t)(*(DWORD **)f)[16])(f)) ev_explore(f); }
    ev_dice_on(0);
    LOG("events scanned in %d ms", (int)(GetTickCount() - t));
}
static int ev_place(int i, int r) {   // has this place to do with the event at all?
    static DWORD e[64]; if (!EV[i].site) return 0; e[15] = region_at(r); return ((get0_t)EV[i].site)((DWORD)e) != EV[i].none;
}
static int ev_places(int i, char *p, int only) {   // names, six to a line; only: where it can happen now
    int n = 0; char *q = p;
    for (int r = 0; r < PL_N; r++) if (only ? ev_pl[i][r] : ev_place(i, r)) { if (n == 18) { q += sprintf(q, "\xb5\xa5"); n++; break; } q += sprintf(q, "%s%s", !n ? "" : n % 6 ? "\xa1\x42" : "\n", (char *)(region_at(r) + 0x20)); n++; }
    return n;
}
static void ev_cell(int i, int col, char *b) {
    static const char *const ST[3] = {"\xa5\xbc\xb9\x46\xa6\xa8", "\x1b[4b" "\xa5\x69\xc4\xb2\xb5\x6f" "\x1b[b", "\xa4\x77\xb5\xb2\xa7\xf4"}; *b = 0;
    if (col == 1) strcpy(b, EV[i].name);
    if (col == 201) strcpy(b, EV[i].x ? "\xb1\xb4\xaf\xc1" : "\xa6\xdb\xb0\xca");
    if (col == 202) strcpy(b, ST[ev_st[i]]);
    if (col == 203 && ev_nf[i]) sprintf(b, ev_nf[i] > 1 ? "%s" "\xb5\xa5" "%d" : "%s", lord_name(ev_fo[i][0]), ev_nf[i]);
    if (col == 204 && ev_np[i]) { int r = 0; while (!ev_pl[i][r]) r++; sprintf(b, ev_np[i] > 1 ? "%s" "\xb5\xa5" "%d" "\xb3\x42" : "%s", (char *)(region_at(r) + 0x20), ev_np[i]); }
}
static int __attribute__((thiscall)) evr_num(EvRow *o, DWORD col) { int i = o->i; return col == 201 ? EV[i].x : col == 202 ? (ev_st[i] == 1 ? 2 : !ev_st[i]) : col == 203 ? (int)(ev_nf[i] ? ev_fo[i][0] : 0) : col == 204 ? ev_np[i] : EV_N - i; }
static int __attribute__((thiscall)) evr_text(EvRow *o, DWORD out, DWORD col) { char b[64]; ev_cell(o->i, col, b); ((csasg_t)0x5c5fb0)(out, b); return strlen(b); }
static void __attribute__((thiscall)) evr_info(EvRow *o, DWORD col, DWORD *info) {   // {id, title string, width | align << 8}
    static const BYTE w[4] = {4, 6, 10, 14}; info[0] = col; info[1] = 0x1d80; info[2] = col == 1 ? 18 : 0x200 | w[(col - 201) & 3];
}
static int __attribute__((thiscall)) evr_title(DWORD obj, DWORD col, DWORD out) {
    static const char *const T[4] = {"\xba\xd8\xc3\xfe", "\xaa\xac\xba\x41", "\xb6\xd5\xa4\x4f", "\xa6\x61\xc2\x49"}; if (((EvRow *)obj)->vt != ev_vt) return col_title(obj, col, out);
    const char *t = col == 1 ? "\xa8\xc6\xa5\xf3" : T[(col - 201) & 3]; ((csasg_t)0x5c5fb0)(out, t); return strlen(t);
}
static char ev_buf[1536];
static const char *ev_detail(int i) {
    char *p = ev_buf; p += sprintf(p, "\x1b[1b%s\x1b[b" "\xa1\x5d" "%s" "\xa1\x5e" "\n%s\n\n", EV[i].name, EV[i].x ? "\xb1\xb4\xaf\xc1" : "\xa6\xdb\xb0\xca\xb5\x6f\xa5\xcd", EV[i].txt);
    if (ev_st[i] == 2) { strcpy(p, "\xb2\x7b\xa6\x62\xa1\x47\xa4\x77\xb5\xb2\xa7\xf4\xa1\x41\xa4\xa3\xb7\x7c\xa6\x41\xb5\x6f\xa5\xcd\xa1\x43"); return ev_buf; }
    if (!ev_st[i]) p += sprintf(p, "\xb2\x7b\xa6\x62\xa1\x47\xa8\x53\xa6\xb3\xb6\xd5\xa4\x4f\xb2\xc5\xa6\x58\xb1\xf8\xa5\xf3\xa1\x43");
    else {
        p += sprintf(p, "\xb2\x7b\xa6\x62\xa1\x47" "\x1b[4b" "\xa5\x69\xc4\xb2\xb5\x6f" "\x1b[b"); for (int k = 0; k < ev_nf[i]; k++) p += sprintf(p, "%s%s", k ? "\xa1\x42" : "\xa1\x40\xb6\xd5\xa4\x4f\x20", lord_name(ev_fo[i][k]));
    }
    if (EV[i].x) { char pl[512]; if (ev_np[i]) { ev_places(i, pl, 1); sprintf(p, "\n" "\xa6\x61\xc2\x49\xa1\x47" "%s", pl); } else if (ev_places(i, pl, 0)) sprintf(p, "\n" "\xac\xdb\xc3\xf6\xa6\x61\xc2\x49\xa1\x47" "%s", pl); }
    return ev_buf;
}
static const char *ev_result(int i) {
    char *p = ev_buf; const BYTE *t = (const BYTE *)EV[i].res; p += sprintf(p, "\x1b[1b%s\x1b[b" "%s" "\n", EV[i].name, "\xa1\x47\xbf\xef\xb6\xb5\xbb\x50\xb5\xb2\xaa\x47");
    while (*t) if (*t >= 0x81) { *p++ = *t++; *p++ = *t++; } else if (*t == '{') { p += sprintf(p, "%s", tac_name(atoi((const char *)t + 1))); while (*t++ != '}'); } else *p++ = *t++;   // two-byte characters may contain a brace
    *p = 0; return ev_buf;
}
static void ev_open(void) {
    static const BYTE cols[] = {201, 202, 203, 204}; static struct { const BYTE *ids; DWORD n; const char *t; } tab = {cols, sizeof cols, "\xa8\xc6\xa5\xf3"};
    static const DWORD win[8] = {(DWORD)"\xa5\xfe\xa8\xc6\xa5\xf3", 0x1cc, 1, (DWORD)cols, sizeof cols, 1, (DWORD)&tab, 1};
    static const char *const opt[2][3] = {{"\xac\xdd\xbf\xef\xb6\xb5\xbb\x50\xb5\xb2\xaa\x47", "\xa6\x5e\xa8\xec\xb2\x4d\xb3\xe6", "\xc3\xf6\xb3\xac"}, {"\xac\xdd\xb5\x6f\xa5\xcd\xb1\xf8\xa5\xf3", "\xa6\x5e\xa8\xec\xb2\x4d\xb3\xe6", "\xc3\xf6\xb3\xac"}};
    ev_scan();
    for (;;) {
        DWORD l[8], keep[8], got = 0; ((get0_t)0x4787e0)((DWORD)l);
        for (int s = 1; s >= -1; s--) for (int i = 0; i < EV_N; i++) if (ev_st[i] == (s < 0 ? 2 : s)) ((void (__attribute__((thiscall)) *)(DWORD, DWORD))0x473de0)((DWORD)l, (DWORD)&ev_row[i]);   // what can happen now comes first
        memcpy(keep, (void *)0x67c8b8, 32); memcpy((void *)0x67c8b8, win, 32);
        int r = ((pick_t)0x57da40)((DWORD)&got, (DWORD)l, 0x1d80, 0, 0, 0);
        memcpy((void *)0x67c8b8, keep, 32); ((get0_t)0x478800)((DWORD)l);
        if (!r || !got) return;
        int page = 0, a, i = ((EvRow *)got)->i;
        while (!(a = ((int (__attribute__((cdecl)) *)(const char *const *, int, const char *, int))0x4338f0)(opt[page], 3, page ? ev_result(i) : ev_detail(i), 0))) page = !page;
        if (a != 1) return;
    }
}
static void __attribute__((thiscall)) ev_cmd(DWORD self, DWORD cmd) { if (cmd == EV_CMD) ev_open(); else ((void (__attribute__((thiscall)) *)(DWORD, DWORD))0x5216a0)(self, cmd); }
static void hook_events(void) {   // one more line in the 情報 menu, right below 全寶物: a menu is {table of {flag, item}, count}
    static DWORD item[9] = {4, (DWORD)"\xa5\xfe\xa8\xc6\xa5\xf3", EV_CMD, 0x1d80}, menu[22]; DWORD *m = (DWORD *)0x65f3f0;
    if (GetFileAttributesA("no_event.on") != INVALID_FILE_ATTRIBUTES) return;
    if (m[0] != 0x65ef70 || m[1] != 10) { LOG("hook_events: unexpected menu"); return; }
    for (int i = 0; i < EV_N; i++) { ev_row[i].vt = ev_vt; ev_row[i].i = i; }
    DWORD to = *(int *)0x57e178 + 0x57e17c; patch_call_to(0x57e177, to, evr_title); patch_call_to(0x57e4b4, to, evr_title);
    const DWORD *old = (const DWORD *)0x65ef70; int at = 0; while (at < 10 && ((const DWORD *)old[at * 2 + 1])[2] != 0x2b13) at++;   // 全寶物; without it the line goes to the end
    if (at < 10) at++; memcpy(menu, old, at * 8); menu[at * 2] = 0; menu[at * 2 + 1] = (DWORD)item; memcpy(menu + at * 2 + 2, old + at * 2, (10 - at) * 8); m[0] = (DWORD)menu; m[1] = 11;
    set_vslot(0x620c18, 0x5216a0, ev_cmd);
    LOG("event list installed");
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
static int slide_on;
static int spd_want(DWORD now) { return slide_on ? 1000 : anim_on > 0 || (prog_last && now - prog_last < 700) ? spd_tab[spd_i] : 1; }
static DWORD msg_ms(void) { return turn_on > 0 ? msg_tab[spd_i] : MSG_MS; }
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
// Banners (CSlideShowDlg: 進行面, 戰略面, effects) and the change of season are modal too.
static int __attribute__((thiscall)) banner_run(DWORD self) {
    anim_on++; int r = ((int (__attribute__((thiscall)) *)(DWORD))0x420760)(self); anim_on--; return r;
}
// Loading a save again: reading and unpacking the file takes the game a few ms (see the log line), the rest is show: the side panel slides out and in (0x537d30, 200 ms each)
// and the greeting "請下令" (message 0x1768) stays 2 s. From the second load of a slot on, the panel jumps and the greeting is left out. No file data is kept, so an overwritten save
// is always read fresh.
static BYTE seen_slot[64]; static int reload; static DWORD reload_t;
static int reloading(void) { return reload && timeGetTime() - reload_t < 5000; }   // the greeting of a later turn is not affected
static int __cdecl load_run(DWORD slot) {
    LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
    int r = ((int (__cdecl *)(DWORD))0x45e9c0)(slot); QueryPerformanceCounter(&b);
    reload = r && slot < sizeof seen_slot && seen_slot[slot]; if (r && slot < sizeof seen_slot) seen_slot[slot] = 1; reload_t = timeGetTime();
    LOG("load slot %lu: %ld us%s", slot, (long)((b.QuadPart - a.QuadPart) * 1000000 / f.QuadPart), reload ? ", again" : ""); return r;
}
static int __attribute__((thiscall)) slide_run(DWORD self, DWORD a, DWORD b) {
    slide_on = reloading(); int r = ((int (__attribute__((thiscall)) *)(DWORD, DWORD, DWORD))0x537d30)(self, a, b); slide_on = 0; return r;
}
static int __cdecl greet_run(DWORD text, DWORD a, DWORD b) {
    if (reloading()) { reload = 0; return 0; }
    return ((int (__cdecl *)(DWORD, DWORD, DWORD))0x484f90)(text, a, b);
}
// The game stands still while music or a voice fades: WmaAudioStop(30 steps) and the volume loops at 0x42af70 / 0x42b0c0 sleep 33 ms per step on the UI thread, 1 s each time
// the music changes; banners and narration add fixed 250 ms sleeps. None of them looks at the clock, so divide them by the chosen speed. The 0 / 1 ms sleeps of the message loops stay.
static DWORD (WINAPI *real_sleepex)(DWORD, BOOL); static void (__cdecl *real_wmastop)(int, int);
static int fade_div(void) { return reloading() ? 1000 : spd_tab[spd_i]; }   // loading a save again: no fade at all
static DWORD WINAPI sp_SleepEx(DWORD ms, BOOL a) { return real_sleepex(ms >= 30 ? ms / fade_div() : ms, a); }
static void __cdecl sp_wmastop(int steps, int vol) { int n = steps / fade_div(); real_wmastop(steps > 0 && !n ? 1 : n, vol); }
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
        DWORD *iat = (DWORD *)(base + d->FirstThunk), *ilt = (DWORD *)(base + d->OriginalFirstThunk);
        for (int i = 0; iat[i]; i++) {
            if (ilt[i] & 0x80000000) continue;   // imported by number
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
        int a = f < 0 ? 0 : f, b = f + 1 >= n_in ? n_in - 1 : f + 1;   // -1 <= f < n_in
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

// ---- advisor-approved list rows: the name (first cell) is blue. The row formatter 0x57e0d0 asks for the row's item (officer / facility / force / region object), then appends the padded cells ----
static DWORD __attribute__((thiscall)) row_item(DWORD items, int idx) { cur_list = items; return cur_row_item = ((DWORD (__attribute__((thiscall)) *)(DWORD, int))0x578300)(items, idx); }
static void __attribute__((thiscall)) row_cell(DWORD out, const char **cell) {
    if (((int *)*(DWORD *)out)[-2] || !row_hot(cur_row_item)) { ((void (__attribute__((thiscall)) *)(DWORD, const char **))0x5c6170)(out, cell); return; }   // not the first cell, or not approved
    char b[128]; snprintf(b, sizeof b, "\x1b[1b%s\x1b[b", *cell); ((csasg_t)0x5c5fb0)(out, b);
}
static void hook_rows(void) { patch_call_to(0x57e101, 0x578300, row_item); patch_call_to(0x57e350, 0x5c6170, row_cell); }


static void hook_speed(void) {
    if (GetFileAttributesA("no_speed.on") != INVALID_FILE_ATTRIBUTES) return;
    DWORD o; DWORD *t = (DWORD *)0x60f4d0, *g = (DWORD *)0x60f144;
    real_tgt = (void *)*t; real_gtc = (void *)*g;
    VirtualProtect(t, 4, PAGE_READWRITE, &o); *t = (DWORD)sp_timeGetTime; VirtualProtect(t, 4, o, &o);
    VirtualProtect(g, 4, PAGE_READWRITE, &o); *g = (DWORD)sp_GetTickCount; VirtualProtect(g, 4, o, &o);
    patch_call_to(0x5424d8, 0x555190, duel_run); patch_call_to(0x541a62, 0x553550, zoom_run);
    patch_call_to(0x519fe1, 0x45e9c0, load_run); patch_call_to(0x56d65e, 0x45e9c0, load_run);   // in the game, from the title screen
    patch_call_to(0x538127, 0x537d30, slide_run); patch_call_to(0x52027f, 0x484f90, greet_run);
    patch_call_to(0x524afc, 0x53d9e0, turn_step);   // not installed with no_speed.on: messages then stay at 2 s
    patch_call_to(0x543b35, 0x420760, banner_run); patch_call_to(0x5456c6, 0x420760, banner_run); patch_call_to(0x523da4, 0x420760, banner_run);
    DWORD *sl = (DWORD *)0x60f118, *ws = (DWORD *)0x60f548; real_sleepex = (void *)*sl; real_wmastop = (void *)*ws;
    VirtualProtect(sl, 4, PAGE_READWRITE, &o); *sl = (DWORD)sp_SleepEx; VirtualProtect(sl, 4, o, &o);
    VirtualProtect(ws, 4, PAGE_READWRITE, &o); *ws = (DWORD)sp_wmastop; VirtualProtect(ws, 4, o, &o);
    CreateThread(NULL, 0, spd_thread, NULL, 0, NULL);
    hook_overlay();
    LOG("speed hook installed");
}

static DWORD WINAPI init(LPVOID p) {
    LOG("init pid=%lu", GetCurrentProcessId());
    for (int i = 0; i < 600 && !FindWindowA("KOEI_SAN9WINDOW", NULL); i++) Sleep(100);
    Sleep(2000);
    LOG("window up");
    AddVectoredExceptionHandler(1, probe_veh);
    hook_recruit_marks();
    hook_messages();
    hook_speed();
    hook_res();
    hook_rows();
    hook_rites();
    hook_events();
    hook_fixes();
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
