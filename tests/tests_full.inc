// ---- full coverage: every hooked place in the game is executed for real, with the game functions behind it replaced by fakes ----
#define C(c) CHECK(c, "%s", #c)
#define TC __attribute__((thiscall))
#define OFFI(i) (OFF_BASE + (i) * OFF_SIZE)
// fake(address, function): the game function at that address becomes ours until unfake()
static struct { DWORD a; BYTE b[5]; } fk[96]; static int nfk;
static void fake_bytes(DWORD a, const void *b, int n) { fk[nfk].a = a; memcpy(fk[nfk++].b, (void *)a, 5); memcpy((void *)a, b, n); }
static void fake(DWORD a, void *fn) { BYTE j[5] = {0xe9}; *(DWORD *)(j + 1) = (DWORD)fn - (a + 5); fake_bytes(a, j, 5); }
static void unfake(int to) { while (nfk > to) { nfk--; memcpy((void *)fk[nfk].a, fk[nfk].b, 5); } }
// harness: load the registers, push 16 arguments, go to an address inside the game and come back at h_back
DWORD h_in[16], h_esi, h_ebx, h_edi, h_ebp, h_ecx, h_target, h_ret, h_save, h_out[8]; void h_go(void); extern BYTE h_back[];
__asm__(".globl _h_go\n_h_go:\n pushal\n movl %esp,_h_save\n movl $15,%eax\n1: pushl _h_in(,%eax,4)\n decl %eax\n jns 1b\n"
        " movl _h_esi,%esi\n movl _h_ebx,%ebx\n movl _h_edi,%edi\n movl _h_ebp,%ebp\n movl _h_ecx,%ecx\n cmpl $0,_h_ret\n je 2f\n pushl _h_ret\n2: jmp *_h_target\n"
        ".globl _h_back\n_h_back:\n movl %eax,_h_out\n movl %esp,_h_out+4\n movl %esi,_h_out+8\n movl %ebx,_h_out+12\n movl %edi,_h_out+16\n movl %ebp,_h_out+20\n"
        " movl _h_save,%esp\n popal\n cld\n ret\n");
static DWORD h_run(DWORD target, DWORD ret, int popped, const char *what) {
    h_target = target; h_ret = ret; h_ebx = 0xb0b0b0b0; h_edi = 0xd1d1d1d1;
    h_go();
    CHECK(h_out[1] == h_save - 64 + popped * 4 && h_out[2] == h_esi && h_out[3] == h_ebx && h_out[4] == h_edi && h_out[5] == h_ebp, "%s %lx: stack or registers changed", what, target);
    return h_out[0];
}
static DWORD run_site(DWORD site, int popped) { int k = nfk; fake(site + 5, h_back); DWORD r = h_run(site, 0, popped, "site"); unfake(k); return r; }   // execute the patched call instruction itself
static DWORD run_call(DWORD fn, int popped) { return h_run(fn, (DWORD)h_back, popped, "call"); }

// ---- fakes ----
static DWORD ct_e, ct_t, ct_t2, ct_menu; static DWORD fvt[64]; static int n_ctor, n_dtor;
static void TC f_ctor3(DWORD *self, DWORD m, DWORD e, DWORD t) { self[0] = (DWORD)fvt; self[16] = t; self[17] = 0x7777; ct_menu = m; ct_e = e; ct_t = t; ct_t2 = 0; n_ctor++; }
static void TC f_ctor4(DWORD *self, DWORD m, DWORD e, DWORD t, DWORD t2) { f_ctor3(self, m, e, t); ct_t2 = t2; }
static void TC f_dtor(DWORD *self) { n_dtor++; }
static int (*rule)(DWORD, DWORD, DWORD);                         // what the fake adviser says: 1 good, 3 bad, 2 unclear, 0 = access violation
static int TC f_adv(DWORD *self, int show) { int r = rule(ct_e, ct_t, ct_t2); if (show) return 99; if (!r) *(volatile int *)16 = 1; return r; }
static int rule_mix(DWORD e, DWORD t, DWORD t2) { unsigned h = (e / 8) * 2654435761u ^ (t / 8) * 40503u ^ (t2 / 4) * 69069u; h ^= h >> 15; h %= 9; return h < 2 ? 1 : h == 2 ? 2 : h == 3 ? 0 : 3; }
static int rule_all(DWORD e, DWORD t, DWORD t2) { return 1; }
static int rule_none(DWORD e, DWORD t, DWORD t2) { return 3; }
static DWORD lb_v[64], lb_nodes[64][3]; static int lb_n; static DWORD lb_list, lb_type, lb_calls;
static void TC f_build(DWORD list, int type, int z) { mk_list((BYTE *)list, (void *)lb_nodes, lb_v, lb_n); lb_list = list; lb_type = type; lb_calls++; }
static DWORD fp_arg[8], fp_got[512], fp_set; static int fp_r, fp_n, fp_marking, fp_rg, fp_appr, fp_calls; static BYTE fp_good[OFF_N];
static void see(DWORD cand) { fp_n = lst_items(cand, fp_got, 512); fp_marking = marking; fp_rg = marking_rg; fp_appr = appr_n; memcpy(fp_good, good, sizeof good); fp_calls++; }
static int f_pick(DWORD out, DWORD cand, DWORD m, DWORD h, DWORD a5, DWORD a6) { DWORD a[6] = {out, cand, m, h, a5, a6}; memcpy(fp_arg, a, 24); see(cand); if (fp_set) *(DWORD *)out = fp_set; return fp_r; }
static int f_pick7(DWORD d, DWORD out, DWORD cand, DWORD m, DWORD h, DWORD a5, DWORD a6) { DWORD a[7] = {out, cand, m, h, a5, a6, d}; memcpy(fp_arg, a, 28); see(cand); return fp_r; }
static int mp_take, mp_max; static DWORD mp_nodes[512][3], mp_v[512]; static int n_lctor, n_ldtor;
static void TC f_lctor(BYTE *l) { memset(l, 0, 0x20); n_lctor++; } static void TC f_ldtor(BYTE *l) { n_ldtor++; }
static int f_mpick(DWORD outl, DWORD cand, int max, DWORD m, DWORD h, int one, int zero) {   // the player ticks the first mp_take rows
    DWORD a[6] = {0, cand, m, h, one, zero}; memcpy(fp_arg, a, 24); see(cand); mp_max = max;
    for (int i = 0; i < mp_take; i++) mp_v[i] = fp_got[i]; mk_list((BYTE *)outl, (void *)mp_nodes, mp_v, mp_take > 0 ? mp_take : 0); return mp_take >= 0;
}
static BYTE nw_buf[8][0x60]; static int nw_n, nw_fail; static DWORD nw_size;
static DWORD f_new(DWORD n) { nw_size = n; return nw_fail ? 0 : (DWORD)nw_buf[nw_n++ & 7]; }
static void fake_world(void) {
    static const DWORD c3[] = {0x49b540, 0x4938b0, 0x49c880, 0x4997a0, 0x497470, 0x494d10, 0x496c80, 0x494730, 0x498c00, 0x49a4a0}, c4[] = {0x499df0, 0x49d640, 0x49f210, 0x495410},
        dt[] = {0x49b570, 0x4938e0, 0x49c8b0, 0x499e20, 0x4997d0, 0x4974b0, 0x49d6a0, 0x49f280, 0x494d40, 0x496cb0, 0x494760, 0x498c30, 0x495470, 0x49a4d0}, ad[] = {0x49bac0, 0x498830, 0x497990, 0x49e4e0, 0x49f740, 0x495c90, 0x49b160};
    for (int i = 0; i < 10; i++) fake(c3[i], f_ctor3); for (int i = 0; i < 4; i++) fake(c4[i], f_ctor4); for (int i = 0; i < 14; i++) fake(dt[i], f_dtor); for (int i = 0; i < 7; i++) fake(ad[i], f_adv);
    fake(0x4748a0, f_build); fake(0x474840, f_build); fake(0x57da10, f_pick); fake(0x57d980, f_pick); fake(0x506200, f_pick7); fake(0x506230, f_pick7);
    fake(0x57db90, f_mpick); fake(0x476190, f_lctor); fake(0x4761b0, f_ldtor); fake(0x5ee280, f_new);
    fvt[11] = 0x500000;
}
// ---- candidates: officers, plus objects below and above the officer array ----
static BYTE dlg[0x2000], cand[0x40], other_obj[8][0x200]; static DWORD cnodes[512][3], cv[512]; static int cn; static DWORD outv[2];
static void mk_cand(int n, int objects) {
    cn = n; for (int i = 0; i < n; i++) cv[i] = OFFI(20 + i * 3);
    if (objects) { cv[1] = CT_BASE; cv[2] = (DWORD)other_obj[0]; cv[4] = (DWORD)other_obj[1]; }
    mk_list(cand, (void *)cnodes, cv, n);
}
static int order_ok(int (*ok)(DWORD)) {   // rows shown = approved ones first, both halves in the original order
    DWORD want[512]; int k = 0; for (int h = 1; h >= 0; h--) for (int i = 0; i < cn; i++) if (ok(cv[i]) == h) want[k++] = cv[i];
    return fp_n == cn && !memcmp(want, fp_got, cn * 4);
}
static int good_ok(int (*ok)(DWORD)) { for (int i = 0; i < OFF_N; i++) { int w = 0; for (int k = 0; k < cn; k++) if (cv[k] == OFFI(i)) w = ok(cv[k]); if (fp_good[i] != w) return 0; } return 1; }
static DWORD x_exec, x_tgt, x_tgt2, x_any[64]; static int x_nany;
static int ok_exec(DWORD c) { return rule_mix(c, x_tgt, x_tgt2) == 1; }             // candidate = executor
static int ok_any1(DWORD c) { for (int i = 0; i < lb_n; i++) if (rule_mix(lb_v[i], c, x_tgt2) == 1) return 1; return 0; }   // candidate = first target, any idle officer
static int ok_any2(DWORD c) { for (int i = 0; i < lb_n; i++) if (rule_mix(lb_v[i], x_tgt, c) == 1) return 1; return 0; }
static int ok_pair(DWORD c) { for (int i = 0; i < lb_n; i++) for (int u = 0; u < cn; u++) if (cv[u] != c && rule_mix(lb_v[i], c, cv[u]) == 1) return 1; return 0; }
static int ok_none(DWORD c) { return 0; }
static void args6(DWORD esi) { for (int i = 0; i < 16; i++) h_in[i] = 0xa0000 + i; h_in[0] = (DWORD)outv; h_in[1] = (DWORD)cand; h_esi = esi; h_ebp = 0xebebebeb; outv[0] = 0; }
static void clean_after(void) { C(!marking && !marking_rg && !appr_n); }
static void set_idle(int n) { lb_n = n; for (int i = 0; i < n; i++) lb_v[i] = OFFI(700 + i); }

static int log_has(const char *s) { static char b[1 << 20]; fflush(lg); FILE *f = fopen("san9patch.log", "rb"); int n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0; return strstr(b, s) != NULL; }

// ---- basics ----
static void t_basics(void) {
    FILE *l = lg; lg = NULL; LOG("never written"); lg = l;
    EXCEPTION_RECORD r; CONTEXT c; EXCEPTION_POINTERS e = {&r, &c}; memset(&r, 0, sizeof r); memset(&c, 0, sizeof c);
    r.ExceptionCode = EXCEPTION_ACCESS_VIOLATION; probing = 0; C(probe_veh(&e) == EXCEPTION_CONTINUE_SEARCH);
    probing = 1; r.ExceptionCode = EXCEPTION_BREAKPOINT; C(probe_veh(&e) == EXCEPTION_CONTINUE_SEARCH && probing);
    r.ExceptionCode = EXCEPTION_ACCESS_VIOLATION; C(probe_veh(&e) == EXCEPTION_CONTINUE_EXECUTION && !probing && c.Eip == (DWORD)probe_bail);
}
// ---- installing the hooks: refused when the code is not what it should be, complete on the real code ----
static int fx_gold; static int TC f_pay(DWORD f, int v) { fx_gold = v; return 0; } static int TC f_trust(DWORD f, int v) { return 0; } static int TC f_fin(DWORD e) { return 0; }
static int fx_ans; static int TC f_two(DWORD e, DWORD o, const char *q) { return o == 0x67ad20 ? fx_ans : 99; }
static void t_fixes(void) {   // the game's own finish function of 驅逐賊匪: it takes what the window said
    static DWORD e[64]; int k = nfk; fake(0x43f4e0, f_pay); fake(0x4410d0, f_trust); fake(0x597cb0, f_fin); e[16] = 0x1234; e[18] = 1;
    for (int v = 0; v <= 720; v += 180) { e[17] = v; fx_gold = -1; ((get0_t)0x58f050)((DWORD)e); C(fx_gold == v); } unfake(k);
    fake(0x597ba0, f_two); static const int want[3] = {1, 0, -1}; for (int i = 0; i < 3; i++) { fx_ans = i == 2 ? -1 : i; h_in[0] = 0x67ad20; h_in[1] = (DWORD)"q"; C((int)run_site(0x5917ae, 2) == want[i]); } unfake(k);   // the two answers change places
    C(!strcmp(*(char **)0x67adf0, "\xac\x46\xaa\x76\xb8\xd1\xa8\x4d") && !strcmp(*(char **)0x67ae3c, "\xac\x46\xaa\x76\xb8\xd1\xa8\x4d") && *(DWORD *)0x67adec == 0x62cc40);
}
static void t_install(void) {
    static BYTE code[0x20d30a]; memcpy(code, (void *)0x401000, sizeof code); static BYTE ro[0x20000]; memcpy(ro, (void *)0x60f000, sizeof ro);
    BYTE *b; DWORD s;
#define BROKEN(addr, call) (b = (BYTE *)(addr), *b ^= 1, call, *b ^= 1)
    BROKEN(0x4f5ad0, patch_call(0x4f5ad0, pick_detour)); BROKEN(0x4f5ad1, patch_call(0x4f5ad0, pick_detour)); BROKEN(0x61a058, set_vslot(0x61a058, 0x4cef10, mkrec_detour));
    BROKEN(0x58f081, hook_fixes()); memcpy((void *)0x5917ae, code + 0x1907ae, 5); memcpy((void *)0x412ac2, code + 0x11ac2, 5); C(*(DWORD *)0x615eec == (DWORD)form_text); *(DWORD *)0x615eec = 0x44b830; memcpy((void *)0x412fce, code + 0x11fce, 5); C(*(DWORD *)0x67adf0 != 0x62cc34); *(DWORD *)0x67adf0 = *(DWORD *)0x67ae3c = 0x62cc34; BROKEN(0x484fa0, hook_messages()); BROKEN(0x484fa1, hook_messages()); BROKEN(0x612664, hook_messages());
    BROKEN(0x57e101, patch_call_to(0x57e101, 0x578300, row_item)); BROKEN(0x57e350, patch_call_to(0x57e350, 0x5c6170, row_cell)); BROKEN(0x58cf0d, patch_call_to(0x58cf0d, 0x4338d0, rite_ask)); BROKEN(0x58d4a7, patch_call_to(0x58d4a7, 0x4338d0, rite_ask)); BROKEN(0x58d897, patch_call_to(0x58d897, 0x597ba0, train_ask));
    C(!memcmp(code, (void *)0x401000, sizeof code) && !memcmp(ro, (void *)0x60f000, sizeof ro));
    C(log_has("patch_call 4f5ad0: unexpected bytes") && log_has("vslot 61a058 unexpected") && log_has("hook_messages: unexpected bytes") && log_has("patch_call 57e101: unexpected bytes") && log_has("patch_call 58d897: unexpected bytes"));
    // 相性 column: nothing is touched when the tab is not the known one
    { static const DWORD tab[3] = {0x67c4b0, 0x67c85c, 0x67c5c8}, was[3][2] = {{0x67c250, 8}, {0x67c250, 8}, {0x67c2c8, 9}}; DWORD *t; BYTE keep[3][8]; for (int i = 0; i < 3; i++) { memcpy(keep[i], (void *)tab[i], 8); memcpy((void *)tab[i], was[i], 8); }
      for (int i = 0; i < 3; i++) for (int j = 0; j < 2; j++) { t = (DWORD *)tab[i] + j; *t ^= 1; hook_aisho(); *t ^= 1; } BROKEN(0x67c251, hook_aisho()); BROKEN(0x67c2d0, hook_aisho());
      C(!memcmp(code, (void *)0x401000, sizeof code) && !memcmp(ro, (void *)0x60f000, sizeof ro) && !memcmp((void *)tab[0], was[0], 8) && !memcmp((void *)tab[1], was[1], 8) && !memcmp((void *)tab[2], was[2], 8) && log_has("hook_aisho: unexpected tab"));
      strcpy(t_files, "no_hdr.on"); hook_recruit_marks(); C(*(DWORD *)tab[0] == 0x67c250 && *(DWORD *)tab[2] == 0x67c2c8 && *(DWORD *)0x616144 == 0x454940); t_files[0] = 0; memcpy((void *)0x401000, code, sizeof code); memcpy((void *)0x60f000, ro, sizeof ro);
      hook_aisho(); for (int i = 0; i < 2; i++) C(*(DWORD *)tab[i] == (DWORD)ability_cols && *(DWORD *)(tab[i] + 4) == 9); C(*(DWORD *)tab[2] == (DWORD)march_cols && *(DWORD *)(tab[2] + 4) == 11);
      static const DWORD vt[3] = {0x616120, 0x616428, 0x6165b8}; for (int i = 0; i < 3; i++) C(*(DWORD *)(vt[i] + 0x18) == (DWORD)col_num && *(DWORD *)(vt[i] + 0x24) == (DWORD)col_text && *(DWORD *)(vt[i] + 0x28) == (DWORD)col_info);
      memcpy((void *)0x401000, code, sizeof code); memcpy((void *)0x60f000, ro, sizeof ro); for (int i = 0; i < 3; i++) memcpy((void *)tab[i], keep[i], 8); }
    // 隱藏 tab: a copy of the tab row with one more tab; switched off by its own file, left alone when the row is not the known one
    { DWORD *row = (DWORD *)0x67c868, was[2] = {0x67c4b0, 13}, o[2] = {0x67c250, 8}, m[2] = {0x67c2c8, 9};
      for (int c = 0; c < 6; c++) { memcpy((void *)0x67c4b0, o, 8); memcpy((void *)0x67c85c, o, 8); memcpy((void *)0x67c5c8, m, 8); memcpy(row, was, 8); if (c < 2) row[c] ^= 1; if (c == 3) *(BYTE *)0x5839e3 ^= 1; if (c == 4) *(BYTE *)0x5841dc ^= 1; if (c == 2) strcpy(t_files, "no_hidden.on");
        DWORD in[2] = {row[0], row[1]}; hook_aisho(); t_files[0] = 0; const DWORD *t = (const DWORD *)row[0];
        if (c < 5) C(row[0] == in[0] && row[1] == in[1] && *(BYTE *)0x5839f2 == 7); else C(*(int *)0x5839e4 == 7 * 62 && *(BYTE *)0x5839f2 == 8 && *(BYTE *)0x580df2 == 8 && *(BYTE *)0x5847d2 == 8 && *(BYTE *)0x5841dc == 8 && row[1] == 14 && !memcmp(t, (void *)0x67c4b0, 13 * 12) && t[39] == (DWORD)hid_cols && t[40] == sizeof hid_cols && strlen((char *)t[41]) == 4);
        memcpy((void *)0x401000, code, sizeof code); memcpy((void *)0x60f000, ro, sizeof ro); }
      C(log_has("hook_aisho: unexpected tab row")); memcpy((void *)0x67c4b0, o, 8); memcpy((void *)0x67c85c, o, 8); memcpy((void *)0x67c5c8, m, 8); memcpy(row, was, 8); }
    // each feature can be switched off
    strcpy(t_files, "no_speed.on no_1080.on"); t_nthr = 0; hook_speed(); hook_res(); C(t_nthr == 0 && !memcmp(ro, (void *)0x60f000, sizeof ro));
    hook_recruit_marks(); C(*(DWORD *)0x616144 == (DWORD)col_text); memcpy((void *)0x401000, code, sizeof code); memcpy((void *)0x60f000, ro, sizeof ro);
    t_files[0] = 0;
    // DllMain starts the installer, the installer waits for the window
    t_nthr = 0; C(patch_DllMain((HINSTANCE)0x10000, DLL_PROCESS_DETACH, NULL) && t_nthr == 0);
    strcpy(t_files, "no_1080.on"); C(patch_DllMain((HINSTANCE)0x10000, DLL_PROCESS_ATTACH, NULL) && t_nthr == 1 && t_thr[0] == init); t_files[0] = 0;
    t_noproc = "SetProcessDPIAware"; patch_DllMain((HINSTANCE)0x10000, DLL_PROCESS_ATTACH, NULL); t_noproc = "\1"; patch_DllMain((HINSTANCE)0x10000, DLL_PROCESS_ATTACH, NULL);
    lg = freopen("san9patch.log", "w", lg);
    // the window never comes: give up after a minute (the hooks are switched off here, then the code is put back)
    strcpy(t_files, "no_speed.on no_1080.on"); t_find_skip = 600; t_slept = 0; init(NULL); C(t_slept == 62000 && !t_find_skip); t_files[0] = 0; memcpy((void *)0x401000, code, sizeof code); memcpy((void *)0x60f000, ro, sizeof ro); lg = freopen("san9patch.log", "w", lg);
    { DWORD o[2] = {0x67c250, 8}; memcpy((void *)0x67c4b0, o, 8); memcpy((void *)0x67c85c, o, 8); o[0] = 0x67c2c8; o[1] = 9; memcpy((void *)0x67c5c8, o, 8); o[0] = 0x67c4b0; o[1] = 13; memcpy((void *)0x67c868, o, 8); }   // the installs above left the longer tab
    { DWORD *m = (DWORD *)0x65f3f0; C(m[0] != 0x65ef70 && m[1] == 11);
      for (int pass = 0; pass < 2; pass++) { const DWORD *w = (const DWORD *)0x65ef70, *q = (const DWORD *)m[0]; int at = -1, k = 0; for (int i = 0; i < 11; i++) if (((const DWORD *)q[i * 2 + 1])[2] == EV_CMD) at = i; else { C(q[i * 2 + 1] == w[k * 2 + 1] && q[i * 2] == w[k * 2]); k++; }
        C(k == 10 && at > 0 && (pass ? at == 10 : ((const DWORD *)q[at * 2 - 1])[2] == 0x2b13)); if (pass) break;   // every old line is still there, in order
        DWORD *cmd = NULL; for (int i = 0; i < 10; i++) if (((DWORD *)w[i * 2 + 1])[2] == 0x2b13) cmd = (DWORD *)w[i * 2 + 1] + 2; *cmd = 0; m[0] = 0x65ef70; m[1] = 10; memcpy((void *)0x401000, code, sizeof code); memcpy((void *)0x60f000, ro, sizeof ro); hook_events(); *cmd = 0x2b13; }
      memcpy((void *)0x401000, code, sizeof code); memcpy((void *)0x60f000, ro, sizeof ro);
      m[0] = 0x65ef70; m[1] = 10; }   // and the longer 情報 menu
    *(DWORD *)0x67adf0 = *(DWORD *)0x67ae3c = 0x62cc34;
    t_nthr = 0; t_slept = 0; t_find_skip = 3; init(NULL);
    t_fixes();
    C(t_slept == 2300); C(t_nthr == 3 && t_thr[0] == spd_thread && t_thr[1] == present_thread && t_thr[2] == res_thread);
    C(!log_has("unexpected") && !log_has("mismatch") && !log_has("not found"));
    void *x = NULL; iat_hook("KERNEL32.dll", "NoSuchFunction", 0, &x); iat_hook("nosuch.dll", "x", 0, &x); C(!x && log_has("iat NoSuchFunction not found") && log_has("iat x not found"));
    { IMAGE_IMPORT_DESCRIPTOR *k = (void *)(0x400000 + *(DWORD *)(0x400000 + *(DWORD *)0x40003c + 0x80)); while (_stricmp((char *)(0x400000 + k->Name), "KERNEL32.dll")) k++; DWORD *l0 = (DWORD *)(0x400000 + k->OriginalFirstThunk), v = *l0, op; VirtualProtect(l0, 4, PAGE_READWRITE, &op); *l0 = 0x80000005; iat_hook("KERNEL32.dll", "NoSuchFunction", 0, &x); *l0 = v; }
    int nord = 0; IMAGE_IMPORT_DESCRIPTOR *d = (void *)(0x400000 + *(DWORD *)(0x400000 + *(DWORD *)0x40003c + 0x80));   // imports by number are skipped
    for (; d->Name; d++) if (*(DWORD *)(0x400000 + d->OriginalFirstThunk) & 0x80000000) { iat_hook((char *)(0x400000 + d->Name), "NoSuchFunction", 0, &x); nord++; }
    fprintf(out, "  info: %d imported DLLs start with a numbered import\n", nord);
    // what may differ from the original code: only the hooked places
    int nd = 0; for (DWORD i = 0; i < sizeof code; i++) if (code[i] != *(BYTE *)(0x401000 + i)) nd++; C(nd > 100 && nd < 5 * 60); s = 0; for (DWORD i = 0; i < 0x1c000; i += 4) if (*(DWORD *)(ro + i) != *(DWORD *)(0x60f000 + i)) s++; C(s == 36);
    fprintf(out, "  info: %d code bytes and %lu table entries changed\n", nd, s);
}
// ---- 登庸 ----
static int ok_rec(DWORD c) { return ok_any1(c); }
static int rec_order_ok(void) {
    DWORD want[512]; int k = 0; for (int key = 0; key < 6; key++) for (int i = 0; i < cn; i++) if ((ok_rec(cv[i]) ? 0 : 3) + rec_rank_want(cv[i]) == key) want[k++] = cv[i];
    return fp_n == cn && !memcmp(want, fp_got, cn * 4);
}
static int pol(DWORD o) { return *(int *)(o + 0x60); }
static void t_recruit(void) {
    memset(dlg, 0, sizeof dlg); mk_cand(40, 1); set_idle(12); x_tgt2 = 0; rule = rule_mix; DWORD D = (DWORD)dlg, *ex = (DWORD *)(dlg + 0x12d4), *tg = (DWORD *)(dlg + 0x12d8);
    // target picker
    ex[0] = 0; fp_r = 0; fp_set = 0; args6(D); C(run_site(0x4f5ad0, 0) == 0 && rec_order_ok() && good_ok(ok_rec) && fp_marking); C(lb_list == D + 0x6b4 && lb_type == 0x1e); clean_after();
    C(fp_arg[0] == (DWORD)outv && fp_arg[1] == (DWORD)cand && fp_arg[2] == 0xa0002 && fp_arg[3] == 0xa0003 && fp_arg[4] == 0xa0004 && fp_arg[5] == 0xa0005);
    // after a target was picked the best approved officer takes over, in the dialog and in the handler's own copy
    DWORD t = 0, best = 0; for (int i = 0; i < cn && !t; i++) { int m = 0; for (int e = 0; e < lb_n; e++) m += rule_mix(lb_v[e], cv[i], 0) == 1; if (m >= 2) t = cv[i]; }
    for (int e = 0; e < lb_n; e++) if (rule_mix(lb_v[e], t, 0) == 1 && (!best || pol(lb_v[e]) > pol(best))) best = lb_v[e]; C(t && best);
    DWORD old = lb_v[0] == best ? lb_v[1] : lb_v[0]; fp_r = 1; fp_set = t;
#define PICKT(e0, sv) (mk_list(cand, (void *)cnodes, cv, cn), args6(D), ex[0] = e0, h_in[12] = sv, run_site(0x4f5ad0, 0))
    rec_n = 0; C(PICKT(old, old) == 1 && ex[0] == best && rec_tgt == t);
    { DWORD k0 = lb_v[0], k1 = lb_v[1]; rule = rule_all; int top = 0; for (int e = 0; e < lb_n; e++) if (pol(lb_v[e]) > pol(lb_v[top])) top = e; C(best_exec(D, t) == lb_v[top]);   // best first, best last, nobody
      DWORD b0 = lb_v[top]; lb_v[top] = lb_v[0]; lb_v[0] = b0; C(best_exec(D, t) == b0); lb_v[0] = lb_v[lb_n - 1]; lb_v[lb_n - 1] = b0; C(best_exec(D, t) == b0); rule = rule_none; C(best_exec(D, t) == 0); rule = rule_mix; set_idle(12); (void)k0; (void)k1; }
    C(PICKT(best, best) == 1 && ex[0] == best); C(PICKT(old, 0x1234) == 1 && ex[0] == old); rec_n = 2; C(PICKT(old, old) == 1 && ex[0] == old); rec_n = 0;
    rule = rule_none; C(PICKT(old, old) == 1 && ex[0] == old); rule = rule_mix;
    { static DWORD big[600][3], bv[600]; for (int i = 0; i < 600; i++) bv[i] = OFFI(i); mk_list(cand, big, bv, 600); static DWORD o6[600]; C(lst_items((DWORD)cand, o6, 512) == 512); sort_front((DWORD)cand, bv + 500, 100); C(big[0][2] == OFFI(500) && big[12][2] == OFFI(0) && big[512][2] == OFFI(512) && big[599][2] == OFFI(599));
      mk_list(cand, big, bv, 600); sort_recruit((DWORD)cand, bv, 0); C(big[599][2] == OFFI(599)); mk_list(cand, big, bv, 600); sort_politics((DWORD)cand); C(big[599][2] == OFFI(599)); mk_cand(40, 1); }
    // executor picker: the player ticks several
    fp_set = 0; mk_cand(40, 1); for (int i = 0; i < 2; i++) *(int *)(other_obj[i] + 0x60) = 50 + i; tg[0] = x_tgt = t; int n0 = n_lctor, n1 = n_ldtor;
    rec_tgt = 0; mp_take = 3; args6(D); C(run_site(0x4f5b4e, 0) == 1 && mp_max == cn && fp_marking && n_lctor == n0 + 1 && n_ldtor == n1 + 1); clean_after();
    C(good_ok(ok_exec));
    { int ok = fp_n == cn, lh = 0, lp = 999; for (int i = 0; i < fp_n; i++) { int h = !ok_exec(fp_got[i]), p = pol(fp_got[i]); if (h < lh || (h == lh && p > lp)) ok = 0; lh = h; lp = p; } C(ok); }
    C(outv[0] == fp_got[0] && rec_n == 3 && rec_pair_e[0] == fp_got[0] && rec_pair_e[2] == fp_got[2] && rec_tgt == t);
    C(fp_arg[2] == 0xa0002 && fp_arg[3] == 0xa0003 && fp_arg[4] == 1 && fp_arg[5] == 0);
    mp_take = 0; rec_n = 0; args6(D); C(run_site(0x4f5b4e, 0) == 0 && !outv[0] && !rec_n); mp_take = -1; args6(D); C(run_site(0x4f5b4e, 0) == 0 && !outv[0]);
    tg[0] = 0; rec_tgt = 0; mp_take = 1; args6(D); C(run_site(0x4f5b4e, 0) == 1 && rec_tgt == 0 && rec_n == 1); rec_n = 0;   // no target yet: nobody is marked
    for (int i = 0; i < OFF_N; i++) if (fp_good[i]) { C(!"marks without a target"); break; }
}
// ---- 探索 ----
static DWORD rp_dlg, rp_a1; static int rp_r;
static int TC f_rpick(DWORD d, DWORD a1, DWORD a2) { rp_dlg = d; rp_a1 = a1; see(a2); return rp_r; }
static int ok_region(DWORD c) { return region_idx(c) >= 0 && ok_any1(c); }
static void t_explore(void) {
    DWORD D = (DWORD)dlg, *rg = (DWORD *)(dlg + 0xed8); memset(dlg, 0, sizeof dlg); mk_cand(30, 1); rule = rule_mix; x_tgt2 = 0; x_tgt = rg[0] = region_at(5); mp_take = 2;
    args6(D); C(run_site(0x4f4ea4, 0) == 1 && order_ok(ok_exec) && good_ok(ok_exec) && fp_marking && sel_n == 2 && outv[0] == fp_got[0] && sel_exec[1] == fp_got[1]); clean_after();
    mp_take = 0; sel_n = 0; args6(D); C(run_site(0x4f4ea4, 0) == 0 && !sel_n && !outv[0]);
    rg[0] = 0; mk_cand(30, 1); mp_take = 1; args6(D); C(run_site(0x4f4ea4, 0) == 1 && order_ok(ok_none) && good_ok(ok_none));
    int k = nfk; fake(0x4f4980, f_rpick); set_idle(2); cn = 0; for (int i = 0; i < RG_N + CT_N; i += 2) cv[cn++] = region_at(i); cv[3] += 4; cv[cn++] = 0x1000; mk_list(cand, (void *)cnodes, cv, cn);
    for (rp_r = 0; rp_r < 2; rp_r++) { mk_list(cand, (void *)cnodes, cv, cn); args6(D); h_ecx = D; h_in[0] = 0x5151; C(run_site(0x4f4e11, 2) == rp_r && rp_dlg == D && rp_a1 == 0x5151 && order_ok(ok_region) && fp_rg && !fp_marking); clean_after(); }
    int bad = 0, n = 0; for (int i = 0; i < RG_N + CT_N; i++) { if (rgood[i] != ok_any1(region_at(i))) bad++; n += rgood[i]; } C(!bad && n > 0 && n < RG_N + CT_N);
    rule = rule_all; h_ecx = D; args6(D); run_site(0x4f4e11, 2); for (n = 0; n < RG_N + CT_N && rgood[n]; n++); C(n == RG_N + CT_N); unfake(k);
    C(region_idx(RG_BASE + RG_N * RG_SIZE) == -1 || region_idx(RG_BASE + RG_N * RG_SIZE) >= RG_N); C(region_idx(CT_BASE + CT_N * CT_SIZE) == -1 && region_idx(CT_BASE + 1) == -1 && region_idx(RG_BASE + 1) == -1 && region_idx(0) == -1 && region_idx(CT_BASE + 49 * CT_SIZE) == RG_N + 49);
    C(!row_hot(OFFI(0) + 1) && !row_hot(OFFI(OFF_N))); marking = 1; C(!row_hot(OFFI(0) + 1) && !row_hot(OFFI(OFF_N)) && !row_hot(8)); marking = 0; appr_n = 1; appr[0] = 4; C(!row_hot(8)); appr_n = 0;
}
// ---- 計謀 / 外交: executor pickers ----
static const struct { DWORD site; int kind; } SP[] = {{0x4d751b, 3}, {0x4f6a7b, 4}, {0x4ea44b, 5}, {0x4e972b, 6}, {0x4e464b, 7}, {0x4f856b, 8}, {0x4fb77b, 9}, {0x4d912b, 10}, {0x4e36cb, 11}, {0x4d8e2e, 12}, {0x4e810b, 13}};
static void t_scheme_exec(void) {
    DWORD D = (DWORD)dlg; rule = rule_mix;
    for (int i = 0; i < 11; i++) {
        const Sch *s = &SCH[SP[i].kind]; int two = s->tgt2off != 0; memset(dlg, 0, sizeof dlg); mk_cand(30, 1); mp_take = 2; sel_n = 0;
        x_tgt = *(DWORD *)(dlg + s->tgtoff) = 0x140000 + i * 64; x_tgt2 = 0; if (two) { *(DWORD *)(dlg + s->tgt2off) = 0x150040; x_tgt2 = s->tgt2addr ? (DWORD)giftbuf : 0x150040; }
        args6(D); int r = run_site(SP[i].site, 0); CHECK(r == 1 && order_ok(ok_exec) && good_ok(ok_exec) && fp_marking && sel_n == 2 && outv[0] == fp_got[0], "kind %d executor picker", SP[i].kind); clean_after();
        C(pk_tg == x_tgt && pk_tg2 == x_tgt2); if (s->tgt2addr) C(*(DWORD *)giftbuf == 0x150040);
        mp_take = 0; args6(D); C(run_site(SP[i].site, 0) == 0 && !outv[0]);
        *(DWORD *)(dlg + s->tgtoff) = 0; mk_cand(30, 0); mp_take = 1; args6(D); C(run_site(SP[i].site, 0) == 1 && order_ok(ok_none) && good_ok(ok_none));
        if (two && !s->tgt2addr) { *(DWORD *)(dlg + s->tgtoff) = x_tgt; *(DWORD *)(dlg + s->tgt2off) = 0; args6(D); C(run_site(SP[i].site, 0) == 1 && order_ok(ok_none)); }
    }
}
// ---- target pickers ----
static const struct { DWORD site; int kind, slot, form; } TP[] = {{0x4d7e7f, 3, 1, 7}, {0x4f73cf, 4, 1, 7}, {0x4f9094, 8, 2, 7}, {0x4d9b9c, 10, 1, 7}, {0x4e40dc, 11, 1, 7}, {0x4d8d2f, 12, 1, 7}, {0x4e8adf, 13, 1, 7},
    {0x4ea33e, 5, 1, 6}, {0x4eac7f, 5, 2, 66}, {0x4e455b, 7, 1, 6}, {0x4f95ce, 8, 1, 6}, {0x4fb68e, 9, 1, 6}};
static int run_tp(int i) {
    args6((DWORD)dlg); if (TP[i].form == 7) { for (int k = 6; k > 0; k--) h_in[k] = h_in[k - 1]; h_in[0] = (DWORD)dlg; h_esi = 0x123; }
    if (TP[i].form == 66) { h_ebp = (DWORD)dlg; h_esi = 0x123; }
    int r = run_site(TP[i].site, 0); C(fp_arg[0] == (DWORD)outv && fp_arg[1] == (DWORD)cand && fp_arg[2] == 0xa0002 && fp_arg[5] == 0xa0005 && (TP[i].form != 7 || fp_arg[6] == (DWORD)dlg)); clean_after(); return r;
}
static int ok_every(DWORD c) { return 1; }
static void t_scheme_target(void) {
    rule = rule_mix; fp_set = 0;
    for (int i = 0; i < 12; i++) {
        const Sch *s = &SCH[TP[i].kind]; int k = TP[i].kind, two = s->tgt2off != 0; memset(dlg, 0, sizeof dlg); mk_cand(24, 1); set_idle(3); x_tgt2 = 0; fp_r = i & 1; lb_type = 0;
        if (two && TP[i].slot == 1) { *(DWORD *)(dlg + s->tgt2off) = 0x150040; x_tgt2 = s->tgt2addr ? (DWORD)giftbuf : 0x150040; }
        if (TP[i].slot == 2) x_tgt = *(DWORD *)(dlg + s->tgtoff) = 0x140040;
        int r = run_tp(i), (*ok)(DWORD) = TP[i].slot == 2 ? ok_any2 : ok_any1, n = 0; for (int c = 0; c < cn; c++) n += ok(cv[c]);
        CHECK(r == (i & 1) && order_ok(ok) && fp_appr == n && n > 0 && n < cn, "kind %d slot %d target picker (%d approved)", k, TP[i].slot, n);
        C(lb_list == (DWORD)dlg + IDLE_TAB[k].off && lb_type == (k == 12 ? 0x4d89e0 : (DWORD)IDLE_TAB[k].ltype));
        if (two && !s->tgt2addr) {   // the other target is not chosen yet
            *(DWORD *)(dlg + s->tgt2off) = *(DWORD *)(dlg + s->tgtoff) = 0; mk_cand(24, 1); set_idle(1); run_tp(i);
            CHECK(k == 5 && TP[i].slot == 1 ? order_ok(ok_pair) && fp_appr > 0 : order_ok(ok_none) && !fp_appr, "kind %d slot %d without the other target", k, TP[i].slot);
        }
    }
    // 流言 without a second target: every force works with some other one / only one force in the list
    memset(dlg, 0, sizeof dlg); rule = rule_all; mk_cand(6, 0); set_idle(1); C(run_tp(7) == fp_r && order_ok(ok_every) && fp_appr == 6); mk_cand(1, 0); run_tp(7); C(fp_appr == 0); rule = rule_mix;
    // 離間: target officer first; rows the current executor can do come before rows only others can do
    DWORD D = (DWORD)dlg; memset(dlg, 0, sizeof dlg); set_idle(4); x_tgt2 = 0;
    for (int withexec = 0; withexec < 2; withexec++) {
        mk_cand(40, 1); DWORD e = withexec ? lb_v[1] : 0; *(DWORD *)(dlg + 0x1408) = e; fp_r = withexec; args6(D); int r = run_site(0x4e96ad, 0); DWORD want[64]; int k = 0;
        for (int tier = 0; tier < 3; tier++) for (int i = 0; i < cn; i++) { int t = !ok_any1(cv[i]) ? 2 : e && rule_mix(e, cv[i], 0) == 1 ? 0 : 1; if (t == tier) want[k++] = cv[i]; }
        C(r == withexec && fp_n == cn && !memcmp(want, fp_got, cn * 4) && good_ok(ok_any1) && fp_marking && lb_type == 0x1d); clean_after();
    }
    C(idle_kind((DWORD)dlg, 3, x_any, 64) == 4); idle_provider = idle_fake; tt_nidle = 2; C(idle_kind((DWORD)dlg, 3, x_any, 64) == 2); idle_provider = idle_default;
}
// ---- 交還 ----
static DWORD hold_force; static DWORD TC f_owner(DWORD at) { return *(DWORD *)(at + 4); }
static int ok_ret_exec(DWORD c) { return rule_mix(c, x_tgt, x_tgt2) == 1; }
static int ok_ret_cap(DWORD c) { DWORD at = *(DWORD *)(c + 0xf4), f = at ? *(DWORD *)(at + 4) : 0; if (!f) return 0; for (int i = 0; i < lb_n; i++) if (rule_mix(lb_v[i], f, c) == 1) return 1; return 0; }
static void t_return(void) {
    static DWORD ovt[16], place[3][4], keep[64]; ovt[12] = (DWORD)f_owner; for (int i = 0; i < 3; i++) { place[i][0] = (DWORD)ovt; place[i][1] = i ? 0x170000 + i * 64 : 0; }
    DWORD D = (DWORD)dlg; memset(dlg, 0, sizeof dlg); mk_cand(24, 0); cv[2] = (DWORD)other_obj[0]; cv[1] = (DWORD)other_obj[1]; mk_list(cand, (void *)cnodes, cv, cn); set_idle(3); fp_r = 1; fp_set = 0; rule = rule_mix;
    for (int i = 0; i < cn; i++) { keep[i] = *(DWORD *)(cv[i] + 0xf4); *(DWORD *)(cv[i] + 0xf4) = i % 5 == 0 ? 0 : (DWORD)place[i % 3]; }
    args6(D); C(run_site(0x4da86e, 0) == 1 && order_ok(ok_ret_cap) && good_ok(ok_ret_cap) && fp_marking && lb_list == D + 0x1298 && lb_type == 0x1e); clean_after();
    DWORD cap = OFFI(900), k0 = *(DWORD *)(cap + 0xf4); *(DWORD *)(cap + 0xf4) = (DWORD)place[1]; *(DWORD *)(dlg + 0x1300) = cap; x_tgt = place[1][1]; x_tgt2 = cap; mk_list(cand, (void *)cnodes, cv, cn);
    args6(D); C(run_site(0x4da97b, 0) == 1 && order_ok(ok_ret_exec) && good_ok(ok_ret_exec)); *(DWORD *)(cap + 0xf4) = k0;
    *(DWORD *)(dlg + 0x1300) = 0; mk_list(cand, (void *)cnodes, cv, cn); fp_r = 0; args6(D); C(run_site(0x4da97b, 0) == 0 && order_ok(ok_none));
    for (int i = 0; i < cn; i++) *(DWORD *)(cv[i] + 0xf4) = keep[i];
}
// ---- queues: one dialog, several commands ----
static BYTE menu[0x80], fcmd[0x80]; static int fc_pick, fc_null, fc_calls; static DWORD fc_self;
static DWORD TC f_factory(DWORD self) {
    fc_self = self; fc_calls++; sel_n = rec_n = fc_pick; for (int i = 0; i < fc_pick; i++) sel_exec[i] = rec_pair_e[i] = OFFI(50 + i);
    *(DWORD *)(fcmd + 0x40) = 0x1c1c1c; *(DWORD *)(fcmd + 0x44) = 0x2c2c2c; return fc_null ? 0 : (DWORD)fcmd;
}
static const struct { DWORD slot, factory, size; int kind; } VS[] = {{0x61a058, 0x4cef10, 0x50, 1}, {0x619ff8, 0x4ce910, 0x44, 2}, {0x619a70, 0x4c7340, 0x44, 3}, {0x61a0b8, 0x4cf520, 0x44, 4}, {0x619f08, 0x4cd3f0, 0x48, 5}, {0x619ed8, 0x4cd020, 0x44, 6},
    {0x619ad0, 0x4c79c0, 0x44, 10}, {0x619cb0, 0x4c9f60, 0x44, 11}, {0x619aa0, 0x4c7680, 0x44, 12}, {0x619d70, 0x4cb570, 0x44, 13}, {0x619ce0, 0x4ca2a0, 0x40, 7}, {0x61948c, 0x4b3ad0, 0x40, 7}, {0x61a118, 0x4cfe50, 0x40, 8}, {0x61985c, 0x4c2a80, 0x40, 8}, {0x61a178, 0x4d0b20, 0x40, 9}, {0x6198e8, 0x4c47c0, 0x40, 9}};
static DWORD create(int i) { h_ecx = (DWORD)menu; h_esi = 1; h_ebp = 2; return run_call(*(DWORD *)VS[i].slot, 0); }
static void t_queue(void) {
    for (int i = 0; i < 16; i++) {
        int k = nfk, kind = VS[i].kind, *cnt = (int *)(menu + 0x3c); fake(VS[i].factory, f_factory); memset(menu, 0, sizeof menu); q_n = q_i = q_kind = 0; nw_fail = 0; fc_calls = 0; rec_tgt = 0;
        *(DWORD *)0x1555624 = 0x70; *(DWORD *)0x155562c = 0x80; *(DWORD *)0x1555630 = 0x88; *(DWORD *)0x1555644 = 0x90; *(DWORD *)0x155564c = 0x99;
        fc_null = 1; fc_pick = 3; C(create(i) == 0 && *cnt == 0 && q_n == 0);                     // cancelled
        fc_null = 0; fc_pick = 1; C(create(i) == (DWORD)fcmd && *cnt == 0 && fc_self == (DWORD)menu);   // one officer: nothing queued
        fc_pick = 3; if (kind == 1) { C(create(i) == (DWORD)fcmd && *cnt == 0); rec_tgt = 0; }         // no known target
        DWORD want = kind == 1 ? 0x3c3c : kind == 7 ? 0x70 : kind == 8 ? 0x80 : kind == 9 ? 0x90 : 0x1c1c1c, want2 = kind == 5 ? 0x2c2c2c : kind == 8 ? 0x88 : kind == 9 ? (DWORD)giftbuf : 0;
        if (kind == 1) { unfake(k); extern DWORD TC f_factory_rec(DWORD); fake(VS[i].factory, f_factory_rec); }
        C(create(i) == (DWORD)fcmd && *cnt == 2 && q_n == 2 && q_kind == kind && !quiet_fn); if (kind == 9) C(*(DWORD *)giftbuf == 0x99);
        int calls = fc_calls; for (int j = 1; j < 3; j++) { DWORD c = create(i); C(c && c != (DWORD)fcmd && nw_size == VS[i].size && ct_menu == (DWORD)menu && ct_e == OFFI(50 + j) && ct_t == want && ct_t2 == want2 && quiet_fn == 0x500000); }
        C(fc_calls == calls && q_i == 2);
        q_i = 1; nw_fail = 1; DWORD c = create(i); C(kind <= 2 ? c == (DWORD)fcmd : c == 0); nw_fail = 0;                 // out of memory
        q_kind = kind + 1; q_i = 0; q_n = 1; fc_pick = 1; C(create(i) == (DWORD)fcmd);                                       // another command's queue is not touched
        q_n = q_i = q_kind = 0; quiet_fn = 0; unfake(k);
    }
    q_n = 0; start_queue((DWORD)menu, 3); C(q_kind == 0);
}
DWORD TC f_factory_rec(DWORD self) { DWORD c = f_factory(self); rec_tgt = 0x3c3c; return c; }
// ---- messages ----
static int say_n; static DWORD f_say(void) { say_n++; return 0x5a5a; }
static DWORD pg_self; static int TC f_page(DWORD self) { pg_self = self; return 77; }
static DWORD tk_self, tk_id; static int tk_left; static void TC f_tick(DWORD self, DWORD id) { tk_self = self; tk_id = id; tk_left = *(int *)(self + 0x164); }
static int TC f_quiet_step(DWORD self, DWORD a) { return 0; }
static DWORD st_self, st_a, st_w; static int st_on, st_left;   // a message window ticking inside the turn
static int TC f_step(DWORD self, DWORD a) { st_self = self; st_a = a; st_on = turn_on; *(int *)(st_w + 0x164) = 500; ((void (TC *)(DWORD, DWORD))*(DWORD *)0x612664)(st_w, 0x12c); st_left = tk_left; return 0x77; }
static void t_messages(void) {
    int k = nfk; fake(0x5f0380, f_say); static const BYTE rest[] = {0x83, 0xc0, 0x01, 0xc3, 0x90}; fake_bytes(0x484fa5, rest, 5); h_esi = 3; h_ebp = 4;   // the rest of the game's function: eax + 1, return
    quiet_fn = 0; say_n = 0; C(run_call(0x484fa0, 0) == 0x5a5b && say_n == 1);
    quiet_fn = (DWORD)h_back - 0x10; run_call(0x484fa0, 0); C(say_n == 1 && !quiet_fn); run_call(0x484fa0, 0); C(say_n == 2);
    quiet_fn = (DWORD)h_back; run_call(0x484fa0, 0); quiet_fn = (DWORD)h_back - 0x140; run_call(0x484fa0, 0); C(say_n == 4 && quiet_fn); quiet_fn = 0;
    static BYTE w[0x200]; static const DWORD ps[3] = {0x40214b, 0x41b3ca, 0x41b545}; fake(0x41b170, f_page); fake(0x41ad40, f_tick);
    for (int i = 0; i < 3; i++) { msg_obj = 0; t_now = 5000 + i; h_ecx = (DWORD)w; pg_self = 0; C(run_site(ps[i], 0) == 77 && pg_self == (DWORD)w && msg_obj == (DWORD)w && msg_t0 == t_now); }
    int *left = (int *)(w + 0x164); t_now = msg_t0 = 9000;
#define TICK(l) (*left = l, h_ecx = (DWORD)w, h_in[0] = 0x12c, run_call(*(DWORD *)0x612664, 1), tk_left)
    C(TICK(0x7fffffff) == 100000 && tk_self == (DWORD)w && tk_id == 0x12c); t_now += 1949; C(TICK(500) == 100000); t_now++; C(TICK(0x7fffffff) == 50); C(TICK(0) == 0 && TICK(-5) == -5);
    // during a turn the limit follows the speed, F9 / F10 in the middle of a message included; outside it stays 2 s at every speed
    static const int lim[8] = {2000, 1400, 1150, 1000, 800, 700, 600, 500}; fake(0x53d9e0, f_step); st_w = (DWORD)w;
    for (int i = 0; i < 8; i++) for (int e = 0; e < 2; e++) {
        spd_i = i; t_now = msg_t0 + lim[i] - 51 + e; h_ecx = 0xabc0; h_in[0] = 0xdef; C(run_site(0x524afc, 1) == 0x77 && st_self == 0xabc0 && st_a == 0xdef && st_on == 1 && !turn_on && st_left == (e ? 50 : 100000));
        t_now = msg_t0 + 1949 + e; C(TICK(500) == (e ? 50 : 100000)); }
    spd_i = 3;
    msg_obj = 0; C(TICK(1234) == 1234); *(DWORD *)w = 0x628000; C(TICK(3000) == 3000); anim_on = 1; spd_i = 5; C(TICK(3000) == 2650 && TICK(100) == 50 && TICK(0) == 0); anim_on = 0; spd_i = 3; unfake(k);
}
// ---- clocks, duel, close-up ----
static DWORD rt_now, gt_now; static DWORD WINAPI f_rt(void) { return rt_now; } static DWORD WINAPI f_gt(void) { return gt_now; }
static int dl_on, dl_want; static DWORD dl_arg; static void f_modal(DWORD a) { dl_arg = a; dl_on = anim_on; dl_want = spd_want(rt_now); rt_now += 1500; }
static int TC f_banner(DWORD self) { f_modal(self); return 0x33; }
static DWORD sx_ms; static int sx_a, ws_n, ws_v; static DWORD WINAPI f_sleepex(DWORD ms, BOOL a) { sx_ms = ms; sx_a = a; return 5; } static void f_wmastop(int n, int v) { ws_n = n; ws_v = v; }
static DWORD clock_from(DWORD ra) { int k = nfk; fake(ra, h_back); DWORD r = h_run(*(DWORD *)0x60f4d0, ra, 0, "clock"); unfake(k); return r; }
static void t_clocks(void) {
    void *a = real_tgt, *b = real_gtc; real_tgt = f_rt; real_gtc = f_gt; memset(&vc_t, 0, sizeof vc_t); memset(&vc_g, 0, sizeof vc_g); vc_t.sc = vc_g.sc = cur_scale = 1; prog_last = 0; spd_i = 3; h_esi = 5; h_ebp = 6;
    rt_now = 10000; C(clock_from(0x401000) == 10000 && cur_scale == 1); rt_now = 10100; C(clock_from(0x53d4fc) == 10100 && cur_scale == 4 && prog_last == 10100);
    rt_now = 10200; C(clock_from(0x401000) == 10500); rt_now = 10300; C(clock_from(0x53d690) == 10900 && prog_last == 10300); gt_now = 50; C(((DWORD (WINAPI *)(void))*(DWORD *)0x60f144)() == 50); gt_now = 60; C(sp_GetTickCount() == 90);
    rt_now = 11000; DWORD v = clock_from(0x401000); C(cur_scale == 1 && v == 13700); rt_now = 11100; C(clock_from(0x401000) == 13800);
    int k = nfk; fake(0x555190, f_modal); fake(0x553550, f_modal); static const DWORD ms[2] = {0x5424d8, 0x541a62};
    for (int i = 0; i < 2; i++) { h_in[0] = 0xd0e1 + i; dl_on = 0; run_site(ms[i], 0); C(dl_on == 1 && dl_want == 4 && dl_arg == 0xd0e1u + i && anim_on == 0); } C(log_has("duel x4: 1500 ms") && log_has("tactic x4: 1500 ms"));
    fake(0x420760, f_banner); static const DWORD bs[3] = {0x543b35, 0x5456c6, 0x523da4}; for (int i = 0; i < 3; i++) { h_ecx = 0xba00 + i; dl_on = 0; C(run_site(bs[i], 0) == 0x33 && dl_on == 1 && dl_want == 4 && dl_arg == 0xba00u + i && anim_on == 0); }
    // fades and fixed waits follow the speed, the message loops' 0 / 1 ms sleeps do not
    void *sx = real_sleepex, *ws = real_wmastop; real_sleepex = f_sleepex; real_wmastop = f_wmastop; DWORD (WINAPI *slp)(DWORD, BOOL) = (void *)*(DWORD *)0x60f118; void (*stp)(int, int) = (void *)*(DWORD *)0x60f548;
    static const int W[][5] = {{0, 250, 33, 30, 30}, {3, 62, 8, 7, 30}, {7, 15, 2, 1, 30}}; for (int i = 0; i < 3; i++) { spd_i = W[i][0]; C(slp(250, 0) == 5 && sx_ms == (DWORD)W[i][1]); slp(33, 0); C(sx_ms == (DWORD)W[i][2]); slp(1, 1); C(sx_ms == 1 && sx_a == 1); slp(0, 1); C(sx_ms == 0); slp(29, 0); C(sx_ms == 29); stp(30, -10000); C(ws_n == W[i][3] && ws_v == -10000); stp(0, -5); C(ws_n == 0 && ws_v == -5); stp(3, 0); C(ws_n == (i ? i == 1 ? 1 : 1 : 3)); }
    spd_i = 0; reload = 1; reload_t = t_now; slp(33, 0); C(sx_ms == 0); slp(1, 0); C(sx_ms == 1); stp(30, -7); C(ws_n == 1 && ws_v == -7); reload = 0; slp(33, 0); C(sx_ms == 33);
    spd_i = 3; real_sleepex = sx; real_wmastop = ws;
    unfake(k); real_tgt = a; real_gtc = b; prog_last = 0; cur_scale = 1;
}
static void spd_tick(int n) {   // what happens before each round of the keyboard thread
    gt_now += 1000; t_key[VK_F10] = t_key[VK_F9] = 0;
    if (n == 0) t_find_skip = 1;                       // no window yet
    if (n == 1) t_fg = NULL, t_key[VK_F10] = 1;        // another window is in front
    if (n == 2) t_fg = t_wnd, t_key[VK_F10] = 1, sh_dirty = 0;
    if (n == 3) { C(spd_i == 4 && lab_on && sh_dirty); t_key[VK_F10] = 1; }   // held: no repeat
    if (n == 4) C(spd_i == 4);
    if (n == 5) { t_key[VK_F9] = 1; } if (n == 6) { C(spd_i == 3); t_key[VK_F9] = 1; }
    if (n == 7) { C(spd_i == 3); spd_i = 7; t_key[VK_F10] = 1; } if (n == 8) { C(spd_i == 7); spd_i = 0; } if (n == 9) t_key[VK_F9] = 1;
    if (n == 10) { C(spd_i == 0); gt_now += 5000; } if (n == 11) { C(!lab_on); spd_i = 2; cur_scale = 3; } if (n == 12) { C(lab_on); wchar_t w[64]; GetWindowTextW(t_wnd, w, 64); C(wcsstr(w, L"\u5feb\u9032 \u00d73 >>") != NULL); cur_scale = 1; }
}
// ---- loading a save again ----
static int ld_r, ld_n; static DWORD ld_slot; static int f_load(DWORD s) { ld_slot = s; ld_n++; return ld_r; }
static int sl_on, sl_want; static DWORD sl_a[3]; static int TC f_slide(DWORD s, DWORD a, DWORD b) { sl_a[0] = s; sl_a[1] = a; sl_a[2] = b; sl_on = slide_on; sl_want = spd_want(rt_now); return 0x44; }
static int gr_n; static DWORD gr_a[3]; static int f_greet(DWORD a, DWORD b, DWORD c) { gr_a[0] = a; gr_a[1] = b; gr_a[2] = c; gr_n++; return 0x55; }
static int do_load(DWORD site, DWORD slot, int ok) { ld_r = ok; h_in[0] = slot; int r = run_site(site, 0); C(ld_slot == slot && r == ok); return reload; }
static int do_slide(void) { h_ecx = 0x5e1f; h_in[0] = 7; h_in[1] = 8; C(run_site(0x538127, 2) == 0x44 && sl_a[0] == 0x5e1f && sl_a[1] == 7 && sl_a[2] == 8 && !slide_on); C(sl_want == (sl_on ? 1000 : 1)); return sl_on; }
static int do_greet(void) { int n = gr_n; h_in[0] = 1; h_in[1] = 2; h_in[2] = 3; DWORD r = run_site(0x52027f, 0); C(gr_n == n ? r == 0 : r == 0x55 && gr_a[0] == 1 && gr_a[1] == 2 && gr_a[2] == 3); return gr_n - n; }
static void t_reload(void) {
    int k = nfk; fake(0x45e9c0, f_load); fake(0x537d30, f_slide); fake(0x484f90, f_greet); fake(0x53d9e0, f_quiet_step); memset(seen_slot, 0, sizeof seen_slot); prog_last = 0; anim_on = 0; reload = 0;
    static const DWORD site[2] = {0x56d65e, 0x519fe1};
    C(!do_load(site[0], 3, 1) && !do_slide() && do_greet() == 1);                        // first time: everything as in the original
    for (int i = 0; i < 4; i++) { C(do_load(site[i & 1], 3, 1) && do_slide() && do_slide() && do_greet() == 0 && !do_slide() && do_greet() == 1); }   // again: no slide, no greeting; the next greeting is shown
    C(!do_load(site[1], 4, 1) && do_greet() == 1 && do_load(site[1], 3, 1) && do_load(site[1], 4, 1));      // other slots count on their own
    C(!do_load(site[1], 3, 0) && !do_load(site[1], 5, 0) && !do_load(site[1], 5, 1));    // failed loads do not count
    C(!do_load(site[1], 64, 1) && !do_load(site[1], 64, 1) && !do_load(site[1], 63, 1) && do_load(site[1], 63, 1));
    h_ecx = 1; h_in[0] = 2; run_site(0x524afc, 1); C(do_greet() == 0);                    // the map also ticks between the load and the greeting
    do_load(site[1], 63, 1); t_now += 4999; C(do_slide()); t_now++; C(!do_slide() && do_greet() == 1);   // much later: an ordinary greeting
    C(ld_n == 16 && log_has("load slot 3: ") && log_has(" us, again")); unfake(k); memset(seen_slot, 0, sizeof seen_slot);
}
static void t_keys(void) { void *b = real_gtc; real_gtc = f_gt; gt_now = 100000; spd_i = 3; lab_on = 0; lab_until = gt_now; RUN_LOOP(14, spd_tick, spd_thread(NULL)); spd_i = 0; spd_title(t_wnd); wchar_t w[64]; GetWindowTextW(t_wnd, w, 64); C(!wcscmp(w, L"\u4e09\u570b\u5fd7IXPK")); spd_i = 3; lab_on = 0; real_gtc = b; }
// ---- officer texts ----
static char st_buf[64]; static int st_null; static char *TC f_style(DWORD off) { strcpy(st_buf, "ab"); return st_null ? NULL : st_buf; }
static char cs_text[64]; static DWORD cs_out; static void TC f_csasg(DWORD o, const char *s) { cs_out = o; strcpy(cs_text, s); }
static int TC f_colnum(DWORD o, DWORD c) { return 1000 + c; } static int TC f_coltext(DWORD o, DWORD out, DWORD c) { return 2000 + c; } static int TC f_coltitle(DWORD o, DWORD c, DWORD out) { return 3000 + c; }
static void t_texts(void) {
    int k = nfk; fake(0x44f1f0, f_style); static const DWORD ss[3] = {0x59ded2, 0x5ac910, 0x5ac93d}; char want[32]; sprintf(want, "ab\xa1\x40\xac\xdb\xa9\xca%d", *(int *)(OFFI(33) + 0x6c)); h_esi = 7; h_ebp = 8;
    for (int i = 0; i < 3; i++) { h_ecx = OFFI(33); C(run_site(ss[i], 0) == (DWORD)st_buf && !strcmp(st_buf, want)); }
    static const DWORD no[3] = {OFF_BASE - 296, OFF_BASE + 1700 * 296, OFF_BASE + 5}; for (int i = 0; i < 3; i++) { h_ecx = no[i]; C(run_site(ss[0], 0) == (DWORD)st_buf && !strcmp(st_buf, "ab")); }
    st_null = 1; h_ecx = OFFI(1); C(run_site(ss[0], 0) == 0); st_null = 0;
    // 相性 column: own answers for its id, everything else goes to the game (the info function is the real one)
    fake(0x5c5fb0, f_csasg); fake(0x453bd0, f_colnum); fake(0x454940, f_coltext); fake(0x4492b0, f_coltitle);
    int v = *(int *)(OFFI(33) + 0x6c); sprintf(want, "%d", v); cs_text[0] = 0; C(col_num(OFFI(33), COL_AISHO) == v && col_text(OFFI(33), 0xc5, COL_AISHO) == (int)strlen(want) && !strcmp(cs_text, want) && cs_out == 0xc5);
    C(col_num(OFFI(33), 27) == 1027 && col_text(OFFI(33), 0xc5, 185) == 2185);
    // 精通: the proficiency of each line is gold when its own bit is set, the game's text otherwise; learned tactics and the neighbours are left alone
    { DWORD *fl = (DWORD *)(OFFI(33) + 0xe8), keep = *fl; WORD *p = (WORD *)(OFFI(33) + 0xa4), kp[9]; memcpy(kp, p, sizeof kp);
      for (int i = 0; i < 9; i++) { p[i] = 100 + i; int c = 98 + 2 * i; sprintf(want, "\x1b[6b%d\x1b[b", 100 + i);
        *fl = 8u << i; cs_text[0] = 0; C(col_text(OFFI(33), 0xc5, c) == (int)strlen(want) && !strcmp(cs_text, want) && cs_out == 0xc5);
        *fl = ~(8u << i); C(col_text(OFFI(33), 0xc5, c) == 2000 + c); }
      *fl = ~0u; C(col_text(OFFI(33), 0xc5, 96) == 2096 && col_text(OFFI(33), 0xc5, 99) == 2099 && col_text(OFFI(33), 0xc5, 116) == 2116); *fl = keep; memcpy(p, kp, sizeof kp); }
    DWORD in[2][3]; col_info(OFFI(33), 27, in[0]); col_info(OFFI(33), COL_AISHO, in[1]); C(in[0][0] == 27 && in[1][0] == COL_AISHO && in[0][1] == in[1][1] && (WORD)in[1][2] == 0x103 && in[0][2] == in[1][2]);
    cs_text[0] = 0; C(col_title(OFFI(33), COL_AISHO, 0xc6) == 4 && !strcmp(cs_text, "\xac\xdb\xa9\xca") && cs_out == 0xc6 && col_title(OFFI(33), 28, 0xc6) == 3028); unfake(k);
}
static DWORD hd_f; static int hd_l; static DWORD TC f_force(DWORD g) { return g == 0x12426c8 ? hd_f : 0; } static int TC f_near(DWORD o, DWORD f) { return f == 0x77 ? 123 : 0; } static int TC f_loyal(DWORD o) { return hd_l; }
static int hd_age; static int TC f_old(DWORD o) { return hd_age; }
static void t_hidden(void) {
    int k = nfk; fake(0x5c5fb0, f_csasg); fake(0x46f440, f_force); fake(0x450380, f_near); fake(0x450500, f_loyal); fake(0x44f4d0, f_old); DWORD o = OFFI(33); static BYTE keep[296]; memcpy(keep, (void *)o, 296); int *p = (int *)o;
    static const struct { int jo, ya, type, loy, line, p; } W[] = {{0, 13, 3, 90, 95, 5}, {0, 13, 1, 95, 95, 0}, {15, 3, 2, 45, 45, 0}, {15, 3, 3, 44, 45, 1}, {15, 0, 3, 10, 39, 29}, {0, 15, 0, 1, -1, -1}, {0, 15, 4, 1, -1, -1}, {0, 15, 5, 1, -1, -1}};
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) { char w[32]; p[28] = W[i].jo; p[29] = W[i].ya; p[33] = W[i].type; hd_l = W[i].loy; p[31] = i & 7;
        C(col_num(o, 206) == W[i].jo && col_num(o, 207) == W[i].ya && col_num(o, 209) == W[i].line && col_num(o, 210) == W[i].p && col_num(o, 211) == 35 + 6 * (int)(i & 7));
        if (W[i].p < 0) strcpy(w, "--"); else sprintf(w, W[i].p ? "\x1b[2b%d%%\x1b[b" : "%d%%", W[i].p); C(col_text(o, 0xc5, 210) == (int)strlen(w) && !strcmp(cs_text, w)); }
    p[28] = 40; p[29] = 0; p[33] = 3; hd_l = 0; C(col_num(o, 209) == 0 && col_num(o, 210) == 0);   // the line stops at 0
    hd_f = 0; C(col_num(o, 208) == -1 && col_text(o, 0xc5, 208) == 2); hd_f = 0x77; C(col_num(o, 208) == 123 && col_text(o, 0xc5, 208) == 3 && !strcmp(cs_text, "123")); memcpy((void *)o, keep, 296);
    { int L = col_num(o, 211); char w[24]; for (hd_age = L - 1; hd_age <= L + 1; hd_age++) { sprintf(w, hd_age > L ? "\x1b[2b%d\x1b[b" : "%d", L); col_text(o, 0xc5, 211); C(!strcmp(cs_text, w)); } }
    DWORD in[3]; for (int c = 206; c < 213; c++) { col_info(o, c, in); C((int)in[0] == c && (WORD)in[2] == 0x103 && col_title(o, c, 0xc6) == 4 && strlen(cs_text) == 4); } unfake(k);
}
static DWORD mp_a[7]; static int mp_w; static int f_marchp(DWORD a, DWORD b, DWORD c, DWORD d, DWORD e, DWORD f, DWORD g) { DWORD v[7] = {a, b, c, d, e, f, g}; memcpy(mp_a, v, sizeof v); mp_w = lk_wedge; return 77; }
static int lk_g[6][6], lk_b[6][6]; static int lk_ix(DWORD o) { return (o - OFFI(40)) / 296; } static int TC f_gap(DWORD a, DWORD b) { return lk_g[lk_ix(a)][lk_ix(b)]; } static int f_bond(DWORD a, DWORD b) { return lk_b[lk_ix(a)][lk_ix(b)]; }
static void t_link(void) {
    int k = nfk; fake(0x5c5fb0, f_csasg); fake(0x44f670, f_gap); fake(0x5084a0, f_bond); static DWORD v[2 * (LK_MAX + 9)], l[3] = {0, (DWORD)v, 6}; cur_list = (DWORD)l;
    for (int i = 0; i < 6; i++) { v[2 * i] = OFFI(40 + i); for (int j = 0; j < 6; j++) { lk_g[i][j] = 50; lk_b[i][j] = 0; } }
    lk_g[0][1] = lk_g[1][0] = 0; lk_g[0][2] = lk_g[2][0] = 3; lk_b[3][0] = 30; lk_b[0][4] = 10; lk_g[0][5] = lk_g[5][0] = 0; lk_b[0][5] = 45; lk_b[5][0] = 55;
    static const char *const one[6] = {"--", "50%", "35%", "\x1b[6b55%\x1b[b", "35%", "\x1b[6b100%\x1b[b"}; v[1] = 2;   // officer 0 is checked
    for (int i = 0; i < 6; i++) { C(col_text(OFFI(40 + i), 0xc5, 212) == (int)strlen(one[i]) && !strcmp(cs_text, one[i])); C(col_num(OFFI(40 + i), 212) == (i ? atoi(one[i][0] == 27 ? one[i] + 4 : one[i]) : -1)); }
    // 錐行: the basic chance times 1.5, the bonus of a pair as it is; only while the marching window has its list open
    lk_wedge = 1; static const char *const wed[6] = {"--", "75%", "52%", "\x1b[6b67%\x1b[b", "47%", "\x1b[6b100%\x1b[b"}; for (int i = 0; i < 6; i++) { col_text(OFFI(40 + i), 0xc5, 212); C(!strcmp(cs_text, wed[i])); } lk_wedge = 0;
    { int k2 = nfk; fake(0x57db90, f_marchp); static DWORD form[2], dst[9]; for (int i = -1; i < 4; i++) { form[1] = 0x130000 + i; dst[8] = i < 0 ? 0 : (DWORD)form; for (int j = 0; j < 7; j++) h_in[j] = 0x500 + j; h_in[0] = (DWORD)dst;
        C(run_site(0x4f2cb4, 0) == 77 && mp_w == (i == 2) && !lk_wedge && !memcmp(mp_a, h_in, 28)); } unfake(k2); }
    v[3] = 2 | 1; col_text(OFFI(42), 0xc5, 212); C(!strcmp(cs_text, "35%") && lk_n == 2); col_text(OFFI(40), 0xc5, 212); C(!strcmp(cs_text, "50%"));   // two checked: the better one counts, oneself does not
    v[1] = v[3] = 0; for (int i = 0; i < 6; i++) { col_text(OFFI(40 + i), 0xc5, 212); C(!lk_n && !strcmp(cs_text, "--") && col_num(OFFI(40 + i), 212) == -1); }   // nobody checked: no numbers
    v[3] = v[11] = 2; v[4] = 0; col_text(OFFI(40), 0xc5, 212); C(lk_n == 1 && !strcmp(cs_text, "50%"));   // the list ends at its first empty entry
    for (int i = 0; i < LK_MAX + 9; i++) v[2 * i] = OFFI(40), v[2 * i + 1] = 2; l[2] = LK_MAX + 9; col_text(OFFI(40), 0xc5, 212); C(lk_n == LK_MAX && !strcmp(cs_text, "--")); lk_n = 0; cur_list = 0; unfake(k);
}
static const char *hp_t; static const char *f_help(DWORD id, DWORD n) { return hp_t; }
static void t_help(void) {
    int k = nfk; fake(0x5744d0, f_help); static char big[600]; memset(big, 'a', 520); strcpy(big + 520, "\xa9\xf6\xb8\xb8\xc0\xf2\xbc\xc4\xb1\x4e"); static const DWORD at[2] = {0x412ac2, 0x412fce};
    for (int i = 0; i < 2; i++) { h_in[0] = 0x2382; h_in[1] = 0; hp_t = "x\xa9\xf6\xb8\xb8\xc0\xf2\xbc\xc4\xb1\x4ey"; C(!strcmp((char *)run_site(at[i], 0), "x\xa9\xf6\xb8\xb8\xc0\xf2\xbc\xc4\xb1\x4e\xa1\x5d\xab\x52\xb8\xb8\xbe\xf7\xb2\x76\x32\xad\xbf\xa1\x5ey")); hp_t = "none"; C((char *)run_site(at[i], 0) == hp_t); hp_t = big; C((char *)run_site(at[i], 0) == hp_t); h_in[0] = 0x2380; hp_t = "x\xa9\xf6\xb8\xb8\xc0\xf2\xbc\xc4\xb1\x4ey"; C((char *)run_site(at[i], 0) == hp_t); }
    fake(0x44b830, f_coltext); fake(0x5c5fb0, f_csasg); static DWORD fm[2] = {0, 0x130001}; cs_text[0] = 0; C(*(BYTE *)0x67c8df == 17 && form_text((DWORD)fm, 0xc7, 17) == 41 && strlen(cs_text) == 41 && cs_out == 0xc7 && form_text((DWORD)fm, 0xc7, 9) == 2009); fm[1]++; C(form_text((DWORD)fm, 0xc7, 17) == 39 && !strcmp(cs_text, FORM[1].line) && form_text((DWORD)fm, 0xc7, 9) == 2009); fm[1]++; C(form_text((DWORD)fm, 0xc7, 17) == 2017); fm[1] = 0x130000; C(form_text((DWORD)fm, 0xc7, 17) == 2017);
    h_in[0] = 0x237c; hp_t = "x\xa9\xf6\xa4\xde\xb0\x5f\xa7\x4c\xaa\x6b\xb3\x73\xc2\xeay"; C(!strcmp((char *)run_site(at[0], 0), "x\xa9\xf6\xa4\xde\xb0\x5f\xa7\x4c\xaa\x6b\xb3\x73\xc2\xea\xa1\x5d\xb0\xf2\xa5\xbb\xbe\xf7\xb2\x76\x31\x2e\x35\xad\xbf\xa1\x5ey")); hp_t = "x\xa9\xf6\xb8\xb8\xc0\xf2\xbc\xc4\xb1\x4ey"; C((char *)run_site(at[0], 0) == hp_t);
    unfake(k);
}
// ---- list rows ----
static DWORD ia_r, ia_l; static int ia_i; static DWORD TC f_item(DWORD l, int i) { ia_l = l; ia_i = i; return ia_r; }
static DWORD ap_out; static const char *ap_text; static void TC f_append(DWORD o, const char **c) { ap_out = o; ap_text = *c; }
static void t_rows(void) {
    int k = nfk; fake(0x578300, f_item); fake(0x5c6170, f_append); fake(0x5c5fb0, f_csasg); h_esi = 9; h_ebp = 10; hot_clear();
    ia_r = 0x4444; h_ecx = 0x777; h_in[0] = 3; C(run_site(0x57e101, 1) == 0x4444 && ia_l == 0x777 && ia_i == 3 && cur_row_item == 0x4444);
    static int str[4]; static const char *cell = "NAME "; DWORD o = (DWORD)(str + 2);      // the game's string: its length sits 8 bytes before the text
#define CELL(len) (str[0] = len, cs_text[0] = 0, ap_out = 0, h_ecx = (DWORD)&o, h_in[0] = (DWORD)&cell, run_site(0x57e350, 1))
    CELL(0); C(ap_out == (DWORD)&o && ap_text == cell && !cs_text[0]);                       // not approved
    appr[0] = 0x4444; appr_n = 1; CELL(0); C(!ap_out && !strcmp(cs_text, "\x1b[1bNAME \x1b[b") && cs_out == (DWORD)&o);   // approved: the name is blue
    CELL(5); C(ap_out == (DWORD)&o && !cs_text[0]);                                           // the other cells are left alone
    ia_r = 0x4448; h_ecx = 0x777; h_in[0] = 4; run_site(0x57e101, 1); CELL(0); C(ap_out == (DWORD)&o && !cs_text[0]); hot_clear(); unfake(k);
}
// ---- exploration events ----
static DWORD rt_has, rt_who; static int rt_site, rt_place, rt_abl, rt_opts; static BYTE rt_known[64], rt_used[64]; static char rt_q[1024];
static int TC f_site(DWORD e) { return rt_site; } static int TC f_place(DWORD p) { return rt_place; } static int TC f_knows(DWORD o, int t) { return rt_known[t]; } static int TC f_abl(DWORD o, int a) { return rt_abl + a; }
static int TC f_has(DWORD o, int t) { return rt_who == o && rt_has == (DWORD)t; } static int TC f_used(DWORD m, int f) { return m == 0x12426c8 && rt_used[f]; }
static int f_ask(const char *q) { strcpy(rt_q, q); return 77; } static int TC f_asktrain(DWORD e, DWORD opt, const char *q) { rt_opts = opt; strcpy(rt_q, q); return 78; }
static int has_text(const char *w) { return strstr(rt_q, w) != NULL; }
static void t_rites(void) {
    int k = nfk; fake(0x58cbc0, f_site); fake(0x58d170, f_site); fake(0x58d700, f_site); fake(0x44ebd0, f_knows); fake(0x44f910, f_abl); fake(0x44ec50, f_has); fake(0x46f280, f_used); fake(0x4338d0, f_ask); fake(0x597ba0, f_asktrain);
    DWORD pvt[4] = {0, 0, 0, (DWORD)f_place}, place = (DWORD)pvt, ev[32]; memset(ev, 0, sizeof ev); static char nm[41][0x8c]; memcpy(nm, (void *)0x150db10, sizeof nm); for (int i = 0; i < 41; i++) sprintf((char *)tac_name(i), "T%02d", i);
    DWORD me = 0, mate = 0, force = 0;
#define FORCE(o) ((DWORD)((get0_t)(*(DWORD **)(o))[12])(o))
    for (int i = 0; i < 849 && !mate; i++) if (*(DWORD *)(OFFI(i) + 0x84) <= 3 && (force = FORCE(OFFI(i)))) for (int j = 0; j < 850 && !mate; j++) if (j != i && *(DWORD *)(OFFI(j) + 0x84) <= 3 && FORCE(OFFI(j)) == force) { me = OFFI(i); mate = OFFI(j); }
    C(me && mate); ev[14] = me; ev[15] = (DWORD)&place; ev[16] = force; h_esi = (DWORD)ev; h_ebp = 5; h_ecx = 6; rt_place = 200; rt_abl = 50; memset(rt_known, 0, 64); memset(rt_used, 0, 64); rt_has = 99; rt_who = 0;
    int *tre = (int *)0x67ca50, *kd = (int *)0x67ca90;
#define ASK(vt, st, site) do { ev[0] = vt; rt_site = st; rt_q[0] = 0; h_in[0] = (DWORD)"Q?"; C(run_site(site, 0) == 77); } while (0)
    // every stone and every treasure rite: first tactic of its list; with the first ones known, the next one
    for (int tr = 0; tr < 2; tr++) for (int st = 0; st < (tr ? 16 : 12); st++) {
        int kind = tr ? 4 + kd[st] : st / 3; char w[96];
        for (int n = 0; n <= 5; n++) { memset(rt_known, 0, 64); for (int i = 0; i < n; i++) rt_known[rite_tac[kind][i]] = 1;
            ASK(tr ? 0x630c0c : 0x630bd4, st, tr ? 0x58d4a7 : 0x58cf0d); sprintf(w, "Q?\n\n%s %d@@\x1b[2b%d\x1b[b", ABL[rite_abl[kind]], 50 + rite_abl[kind], 52 + rite_abl[kind]); memcpy(strstr(w, "@@"), "\xa1\xf7", 2); C(!strncmp(rt_q, w, strlen(w)));
            if (n < 5) { sprintf(w, "\xb2\xdf\xb1\x6f \x1b[2bT%02d\x1b[b", rite_tac[kind][n]); C(has_text(w)); } else C(has_text("\xa4\xad\xba\xd8\xb3\xa3\xb7\x7c\xa4\x46"));
            sprintf(w, "\x1b[4bT%02d\x1b[b", rite_tac[kind][0]); C(has_text(w) == (n > 0) && has_text("\xba\xf1\xa6\xe2\xa4\x77\xb7\x7c") == (n > 0)); }
    }
    // next rite: a treasure in hand first, the officer's own before a colleague's; the same place before both; used ones and this one never
    memset(rt_known, 0, 64); char tn[96];
#define NEXT(j) (sprintf(tn, "\x1b[1b%s\x1b[b\xb1\xb4\xaf\xc1\x1b[1b%s\x1b[b", (char *)(0x12665e0 + tre[j] * 0x58 + 0x10), place_name(rite_place[j])), has_text(tn))
    rt_who = me; rt_has = tre[7]; ASK(0x630bd4, 0, 0x58cf0d); C(NEXT(7) && has_text("\xa6\xdb\xa4\x76\xab\xf9\xa6\xb3"));
    rt_who = mate; rt_has = tre[9]; ASK(0x630bd4, 0, 0x58cf0d); C(NEXT(9) && !has_text("\xa6\xdb\xa4\x76\xab\xf9\xa6\xb3") && has_text("\xab\xf9\xa6\xb3"));
    rt_used[0x21 + 9] = 1; ASK(0x630bd4, 0, 0x58cf0d); C(!NEXT(9) && has_text("\xa7\xda\xa4\xe8\xa5\xbc\xab\xf9\xa6\xb3")); rt_used[0x21 + 9] = 0;
    ASK(0x630c0c, 9, 0x58d4a7); C(!NEXT(9)); rt_place = rite_place[12]; ASK(0x630bd4, 0, 0x58cf0d); C(NEXT(12)); rt_place = 200;
    // the tactic learnt now is not promised a second time
    for (int st = 0; st < 12; st++) { ASK(0x630bd4, st, 0x58cf0d); char *e = strstr(rt_q, "+2\xa1\x42"); char w[8]; sprintf(w, "T%02d", rite_tac[st / 3][0]); C(e && strncmp(e + 4, w, 3)); }
    // abilities stop at 100; a rite that gives nothing is not proposed; nothing left
    memset(rt_known, 1, 64); rt_abl = 99; ASK(0x630bd4, 6, 0x58cf0d); C(has_text("100\xa1\xf7\x1b[2b100\x1b[b")); rt_abl = 98; ASK(0x630bd4, 9, 0x58cf0d); C(has_text("98\xa1\xf7\x1b[2b100\x1b[b")); rt_abl = 99; ASK(0x630bd4, 9, 0x58cf0d); C(has_text("99\xa1\xf7\x1b[2b100\x1b[b"));
    rt_abl = 100; ASK(0x630bd4, 0, 0x58cf0d); C(has_text("\xa8\x53\xa6\xb3\xa8\xe4\xa5\x4c")); rt_abl = 50; ASK(0x630bd4, 0, 0x58cf0d); C(has_text("+2") && !has_text("+2\xa1\x42")); memset(rt_used, 1, 64); ASK(0x630bd4, 0, 0x58cf0d); C(has_text("\xa8\x53\xa6\xb3\xa8\xe4\xa5\x4c"));
    // training: proficiency + 統率 / 4, 1000 at most
    WORD *p = (WORD *)(me + 0xa4), kp[9]; memcpy(kp, p, 18); int led = *(int *)(me + 0x68); *(int *)(me + 0x68) = 67;
    for (int i = 0; i < 9; i++) for (int full = 0; full < 2; full++) { p[i] = full ? 990 : 246; rt_site = i; h_ecx = (DWORD)ev; h_in[0] = 0x67ad84; h_in[1] = (DWORD)"Q?"; char w[96]; C(run_site(0x58d897, 2) == 78 && rt_opts == 0x67ad84);
        sprintf(w, "Q?\n\n%s\xbc\xf4\xbd\x6d %d\xa1\xf7\x1b[2b%d\x1b[b\xa1\x5d+%d\xa1\x5e", ((char **)0x67a95c)[i], p[i], full ? 1000 : 262, full ? 10 : 16); C(!strcmp(rt_q, w)); }
    memcpy(p, kp, 18); *(int *)(me + 0x68) = led; memcpy((void *)0x150db10, nm, sizeof nm); unfake(k);
}
// ---- pictures ----
static HDC mk_dib(int w, int h, int bpp, int rgb565, void **bits) {
    struct { BITMAPINFOHEADER h; DWORD m[3]; } bi; memset(&bi, 0, sizeof bi); bi.h.biSize = 40; bi.h.biWidth = w; bi.h.biHeight = h; bi.h.biPlanes = 1; bi.h.biBitCount = bpp; if (rgb565) { bi.h.biCompression = BI_BITFIELDS; bi.m[0] = 0xf800; bi.m[1] = 0x7e0; bi.m[2] = 0x1f; }
    HDC dc = CreateCompatibleDC(NULL); SelectObject(dc, CreateDIBSection(dc, (BITMAPINFO *)&bi, DIB_RGB_COLORS, bits, NULL, 0)); return dc;
}
static void fill(HDC dc, int l, int t, int r, int b, COLORREF c) { RECT q = {l, t, r, b}; HBRUSH br = CreateSolidBrush(c); FillRect(dc, &q, br); DeleteObject(br); GdiFlush(); }
static void size_wnd(int w, int h) { SetWindowPos(t_wnd, NULL, 0, 0, w, h, SWP_NOACTIVATE | SWP_NOZORDER); }
static BYTE *cap_px; static DWORD px_at(HDC dc, int x, int y) { GdiFlush(); return GetPixel(dc, x, y); }
static BOOL (WINAPI *bb_real)(HDC, int, int, int, int, HDC, int, int, DWORD);
static void t_present(void) {
    void *bits, *b2; HDC src = mk_dib(GW, -GH, 32, 0, &bits), mem = mk_dib(64, 64, 32, 0, &b2); fill(src, 0, 0, GW, GH, RGB(10, 200, 30)); size_wnd(GW, GH); HDC wd = GetDC(t_wnd);
    BOOL (WINAPI *blt)(HDC, int, int, int, int, HDC, int, int, DWORD) = (void *)*(DWORD *)0x60f068; int (WINAPI *sdi)(HDC, int, int, int, int, int, int, int, int, const void *, const BITMAPINFO *, UINT, DWORD) = (void *)*(DWORD *)0x60f070;
    C(blt == sp_BitBlt && sdi == sp_SDIB); BITMAPINFO bi; memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = GW; bi.bmiHeader.biHeight = -GH; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    // 1080 mode: presents go to the shadow frame
    memset(sh_px, 0, GW * GH * 4); sh_dirty = 0; C(blt(wd, 100, 50, 20, 10, src, 5, 5, SRCCOPY) && sh_dirty); GdiFlush(); C((sh_px[50 * GW + 100] & 0xffffff) == 0x0ac81e && (sh_px[59 * GW + 119] & 0xffffff) == 0x0ac81e && !sh_px[60 * GW + 100] && !sh_px[50 * GW + 99] && !sh_px[50 * GW + 120]);
    sh_dirty = 0; C(sdi(wd, 300, 0, 8, GH, 0, 0, 8, GH, bits, &bi, DIB_RGB_COLORS, SRCCOPY) && sh_dirty); GdiFlush(); C((sh_px[5 * GW + 303] & 0xffffff) == 0x0ac81e);
    // other device contexts are passed through
    blt(mem, 0, 0, 1, 1, src, 0, 0, SRCCOPY); sdi(mem, 0, 0, 1, 1, 0, 0, 1, 1, bits, &bi, DIB_RGB_COLORS, SRCCOPY);
    sh_dirty = 0; C(blt(mem, 0, 0, 10, 10, src, 0, 0, SRCCOPY) && px_at(mem, 5, 5) == RGB(10, 200, 30) && !sh_dirty); fill(mem, 0, 0, 64, 64, 0); C(sdi(mem, 0, 0, 10, 10, 0, 0, 10, 10, bits, &bi, DIB_RGB_COLORS, SRCCOPY) && !sh_dirty);
    // window mode, same size and stretched; the label is drawn on top
    sh_on = 0; lab_on = 1; spd_i = 3; cur_scale = 4; C(blt(wd, 0, 0, GW, GH, src, 0, 0, SRCCOPY)); cur_scale = 1; C(sdi(wd, 0, 0, GW, GH, 0, 0, GW, GH, bits, &bi, DIB_RGB_COLORS, SRCCOPY)); lab_on = 0;
    ReleaseDC(t_wnd, wd); size_wnd(512, 384); wd = GetDC(t_wnd); C(blt(wd, 0, 0, GW, GH, src, 0, 0, SRCCOPY) && fit_w == 512 && !fit_is_id()); C(sdi(wd, 0, 0, GW, GH, 0, 0, GW, GH, bits, &bi, DIB_RGB_COLORS, SRCCOPY)); ReleaseDC(t_wnd, wd);
    // label drawing, on a picture we can read
    size_wnd(GW, GH); fit_calc(t_wnd); C(fit_is_id()); HDC p = mk_dib(GW, -GH, 32, 0, &b2); static const int off[4][4] = {{OV_X + OV_W + 1, 0, 50, GH}, {0, 0, 50, GH}, {0, OV_Y + OV_H + 1, GW, 50}, {0, 0, GW, 20}};
    lab_on = 0; draw_label(p, 0, 0, GW, GH); lab_on = 1; for (int i = 0; i < 4; i++) draw_label(p, off[i][0], off[i][1], off[i][2], off[i][3]); GdiFlush(); C(!((DWORD *)b2)[(OV_Y + 1) * GW + OV_X + 1]);
    draw_label(p, 0, 0, GW, GH); GdiFlush(); C(px_at(p, OV_X + 1, OV_Y + 1) == RGB(20, 20, 30) && px_at(p, OV_X - 1, OV_Y + 1) == 0 && px_at(p, OV_X + OV_W + 1, OV_Y + 1) == 0);
    HFONT f = ov_font; ov_font = NULL; label_raw(p); C(ov_font != NULL); cur_scale = 4; label_raw(p); cur_scale = 1; lab_on = 0; label_raw(p); ov_font = f; sh_on = 1;
    // no window known yet / window without a client area
    game_wnd = NULL; C(ov_is_game(p) == 0 && game_wnd == t_wnd); game_wnd = NULL; HWND w = t_wnd; t_wnd = NULL; C(!ov_is_game(p)); t_wnd = game_wnd = w; fit_w = 333; size_wnd(0, 0); fit_calc(t_wnd); C(fit_w == 333); size_wnd(200, 0); fit_calc(t_wnd); C(fit_w == 333); fit_calc((HWND)0x7ff1); C(fit_w == 333); size_wnd(GW, GH); fit_calc(t_wnd);
    int save[4] = {fit_x, fit_y, fit_w, fit_h}; fit_h = 5; C(!fit_is_id()); fit_h = GH; fit_x = 1; C(!fit_is_id()); fit_x = 0; fit_y = 1; C(!fit_is_id()); fit_x = save[0]; fit_y = save[1]; fit_w = save[2]; fit_h = save[3]; C(fit_is_id());
    DeleteDC(src); DeleteDC(mem); DeleteDC(p);
}
static MSG pk_m; static BOOL pk_ok; static BOOL WINAPI f_peek(LPMSG m, HWND h, UINT a, UINT b, UINT c) { *m = pk_m; return pk_ok; } static POINT cp_p; static BOOL cp_ok; static BOOL WINAPI f_getcp(LPPOINT p) { *p = cp_p; return cp_ok; }
static void t_mouse(void) {
    void *a = real_peek, *b = real_getcp; real_peek = f_peek; real_getcp = f_getcp; size_wnd(512, 384); MSG m; MSG base = {t_wnd, WM_LBUTTONDOWN, 0, MAKELPARAM(100, 50)};
#define PK(ok) (pk_ok = ok, sp_peek(&m, 0, 0, 0, 0), m.lParam)
    pk_m = base; C(PK(1) == MAKELPARAM(200, 100)); C(PK(0) == MAKELPARAM(100, 50)); pk_m.message = WM_MOUSEWHEEL; C(PK(1) == base.lParam); pk_m.message = WM_KEYDOWN; C(PK(1) == base.lParam); pk_m.message = WM_MOUSELAST + 1; C(PK(1) == base.lParam); pk_m = base; pk_m.hwnd = (HWND)5; C(PK(1) == base.lParam); pk_m = base; game_wnd = NULL; C(PK(1) == base.lParam);
    POINT p; cp_p.x = 30; cp_p.y = 40; cp_ok = 1; sp_getcp(&p); C(p.x == 30); game_wnd = t_wnd; cp_ok = 0; sp_getcp(&p); C(p.x == 30); cp_ok = 1; sp_getcp(&p); C(p.x == 60 && p.y == 80); real_peek = a; real_getcp = b; size_wnd(GW, GH);
}
// reference for the CPU scaler: the straightforward version
static void ref_scale(const DWORD *src, DWORD *dst, int ow, int oh) {
    for (int oy = 0; oy < oh; oy++) for (int ox = 0; ox < ow; ox++) {
        DWORD p[4] = {src[tab_y0[oy] * GW + tab_x0[ox]], src[tab_y0[oy] * GW + tab_x1[ox]], src[tab_y1[oy] * GW + tab_x0[ox]], src[tab_y1[oy] * GW + tab_x1[ox]]}; DWORD o = 0;
        for (int s = 0; s < 24; s += 8) { int a = (p[0] >> s) & 255, b = (p[1] >> s) & 255, c = (p[2] >> s) & 255, e = (p[3] >> s) & 255, wx = tab_xw[ox], wy = tab_yw[oy], t = (a * (256 - wx) + b * wx) >> 8, u = (c * (256 - wx) + e * wx) >> 8; o |= (DWORD)((t * (256 - wy) + u * wy) >> 8) << s; }
        dst[oy * ow + ox] = o;
    }
}
static void t_scaler(void) {
    static DWORD s[GW * GH], d[1920 * 1080], r[1920 * 1080]; unsigned v = 1; for (int i = 0; i < GW * GH; i++) { v = v * 1103515245 + 12345; s[i] = (v >> 8) & 0xffffff; }
    static const int Z[][2] = {{1024, 768}, {1920, 1080}, {1536, 864}, {640, 400}}; for (int i = 0; i < 4; i++) { axis_tab(Z[i][0], GW, tab_x0, tab_x1, tab_xw); axis_tab(Z[i][1], GH, tab_y0, tab_y1, tab_yw); sharp_scale(s, d, Z[i][0], Z[i][1]); ref_scale(s, r, Z[i][0], Z[i][1]); CHECK(!memcmp(d, r, Z[i][0] * Z[i][1] * 4), "scaler %dx%d", Z[i][0], Z[i][1]); if (!i) C(!memcmp(d, s, sizeof s)); }
    double t = ms_now(); axis_tab(1920, GW, tab_x0, tab_x1, tab_xw); axis_tab(1080, GH, tab_y0, tab_y1, tab_yw); for (int i = 0; i < 5; i++) sharp_scale(s, d, 1920, 1080); fprintf(out, "PERF cpu scaler 1920x1080: %.2f ms\n", (ms_now() - t) / 5); tab_w = tab_h = 0;
}
// presenter threads
static int frames; static void paint_shadow(DWORD c) { for (int i = 0; i < GW * GH; i++) sh_px[i] = c; sh_dirty = 1; }
static void cpu_tick(int n) {
    if (n == 0) sh_dirty = 0; if (n == 1) { sh_dirty = 1; game_wnd = NULL; } if (n == 2) { game_wnd = t_wnd; cap_px = (BYTE *)sh_px; sh_px = NULL; } if (n == 3) { sh_px = (DWORD *)cap_px; size_wnd(0, 0); fit_w = 0; sh_dirty = 1; } if (n == 4) { fit_w = 5; fit_h = 0; sh_dirty = 1; }
    if (n == 5) { size_wnd(800, 600); lab_on = 0; paint_shadow(0x00336699); } if (n == 6) { C(!sh_dirty && tab_w == 800 && tab_h == 600); paint_shadow(0x00112233); } if (n == 7) { C(!sh_dirty); size_wnd(800, 500); sh_dirty = 1; } if (n == 8) { C(tab_h == 500); size_wnd(700, 500); sh_dirty = 1; } if (n == 9) { C(tab_w == 700); }
}
static DWORD tex_px(ID3D11Texture2D *t, int x, int y) {
    D3D11_TEXTURE2D_DESC td; ID3D11Texture2D_GetDesc(t, &td); td.Usage = D3D11_USAGE_STAGING; td.BindFlags = 0; td.CPUAccessFlags = D3D11_CPU_ACCESS_READ; ID3D11Texture2D *s = NULL; ID3D11Device_CreateTexture2D(g_dev, &td, NULL, &s); ID3D11DeviceContext_CopyResource(g_ctx, (ID3D11Resource *)s, (ID3D11Resource *)t);
    D3D11_MAPPED_SUBRESOURCE m; ID3D11DeviceContext_Map(g_ctx, (ID3D11Resource *)s, 0, D3D11_MAP_READ, 0, &m); DWORD v = *(DWORD *)((BYTE *)m.pData + y * m.RowPitch + x * 4); ID3D11DeviceContext_Unmap(g_ctx, (ID3D11Resource *)s, 0); ID3D11Texture2D_Release(s); return v & 0xffffff;
}
static void gpu_tick(int n) {
    if (n == 0) sh_dirty = 0; if (n == 1) { sh_dirty = 1; game_wnd = NULL; } if (n == 2) { game_wnd = t_wnd; size_wnd(800, 600); lab_on = 1; paint_shadow(0x00336699); }
    if (n == 3) { C(!sh_dirty && g_bw == 800 && g_eh == 600); DWORD c = tex_px(g_easu, 700, 500); CHECK(c == 0x996633, "colour after scaling %06lx", c); C(tex_px(g_easu, 90, 58) != 0x996633); lab_on = 0; paint_shadow(0x00112233); }
    if (n == 4) { C(tex_px(g_easu, 90, 58) == 0x332211); size_wnd(800, 500); sh_dirty = 1; } if (n == 5) { C(g_bh == 500 && g_eh == 500); size_wnd(640, 500); sh_dirty = 1; } if (n == 6) { C(g_ew == 640); frames = 1; }
}
static int cf_n, cf_msg; static HRESULT WINAPI f_compile(LPCVOID p, SIZE_T n, LPCSTR s, const D3D_SHADER_MACRO *d, ID3DInclude *i, LPCSTR e, LPCSTR t, UINT f, UINT g, ID3DBlob **b, ID3DBlob **err) {
    PFN_D3DCompile c = (PFN_D3DCompile)GetProcAddress(GetModuleHandleA("d3dcompiler_47.dll"), "D3DCompile"); if (cf_n-- == 0) { if (cf_msg == 1) return c("bad code", 8, s, d, i, e, t, f, g, b, err); return cf_msg ? S_OK : E_FAIL; } return c(p, n, s, d, i, e, t, f, g, b, err);
}
static HRESULT WINAPI f_nodev(IDXGIAdapter *a, D3D_DRIVER_TYPE t, HMODULE m, UINT f, const D3D_FEATURE_LEVEL *l, UINT n, UINT v, const DXGI_SWAP_CHAIN_DESC *d, IDXGISwapChain **s, ID3D11Device **dv, D3D_FEATURE_LEVEL *g, ID3D11DeviceContext **c) { return E_FAIL; }
static void t_presenter(void) {
    size_wnd(GW, GH); t_nolib = "d3d11"; C(!gpu_init(t_wnd)); RUN_LOOP(10, cpu_tick, present_thread(NULL)); RUN_LOOP(1, NULL, present_thread(NULL)); t_nolib = "d3dcompiler"; C(!gpu_init(t_wnd)); t_nolib = "\1"; t_noproc = "D3D11Create"; C(!gpu_init(t_wnd)); t_noproc = "D3DCompile"; C(!gpu_init(t_wnd)); t_noproc = "\1";
    t_subname = "D3D11Create"; t_subst = f_nodev; C(!gpu_init(t_wnd) && log_has("D3D11 device failed")); t_subname = "D3DCompile"; t_subst = f_compile;
    for (int i = 0; i < 5; i++) { HWND w = CreateWindowExA(0, "T9HOST", "x", WS_POPUP, 0, 0, 64, 64, 0, 0, 0, 0); cf_n = i % 3; cf_msg = i == 3 ? 1 : i == 4 ? 2 : 0; C(!gpu_init(w)); IDXGISwapChain_Release(g_sc); ID3D11DeviceContext_Release(g_ctx); ID3D11Device_Release(g_dev); DestroyWindow(w); } C(log_has("FSR shader VS failed") && log_has("FSR shader PS_EASU failed") && log_has("FSR shader PS_RCAS failed"));
    t_subname = "\1"; size_wnd(GW, GH); RUN_LOOP(7, gpu_tick, present_thread(NULL)); CHECK(frames == 1, "no Direct3D 11 device in this session: the GPU path was not tested"); lab_on = 0; size_wnd(GW, GH);
}
static void res_tick(int n) { if (n == 0) t_find_skip = 1; if (n == 1) size_wnd(300, 200); if (n == 2) { RECT c; GetClientRect(t_wnd, &c); C(c.right == t_sw && c.bottom == t_sh && t_fg == t_wnd); t_fg = NULL; } if (n == 3) { C(!t_fg); size_wnd(t_sw, 99); } }
static void t_window(void) { RUN_LOOP(5, res_tick, res_thread(NULL)); C(t_fg == t_wnd); size_wnd(GW, GH); }

// everything approved, with rows that are no officers: only officers get a mark
static int ok_all(DWORD c) { return 1; }
static void t_bounds(void) {
    rule = rule_all; memset(dlg, 0, sizeof dlg); set_idle(2); DWORD D = (DWORD)dlg; fp_r = 0; fp_set = 0; mp_take = 0; *(DWORD *)(dlg + 0x12d8) = *(DWORD *)(dlg + 0x12d4) = OFFI(3); *(DWORD *)(dlg + 0xed8) = region_at(1); *(DWORD *)(dlg + 0x6f8) = 0x140000;
    static const DWORD s[] = {0x4f5ad0, 0x4f4ea4, 0x4d751b, 0x4e96ad, 0x4f5b4e}; for (int i = 0; i < 5; i++) { mk_cand(12, 1); args6(D); run_site(s[i], 0); C(order_ok(ok_all) || i == 4 || i == 0); C(good_ok(ok_all)); }
    q_kind = 2; q_i = q_n = 3; C(next_queued((DWORD)menu, 2) == 0); q_kind = 3; { int k = nfk; fake(0x4c7340, f_factory); fc_null = 1; C(mksch_wrap(3, (DWORD)menu, 0x4c7340) == 0); unfake(k); } q_n = q_i = q_kind = 0;
}
// cost of opening a list, with the game's real adviser
static void t_bench(void) {
    DWORD c[512], pre[512], pre2[512], e[12]; int nc = 0, np2, ne = 0; for (int i = 0; i < 850 && nc < 288; i++) { DWORD o = OFFI(i); if (*(DWORD *)o == 0x616120 && *(int *)(o + 0x84) == 3) { if (ne < 12) e[ne++] = o; else c[nc++] = o; } }
    double t = ms_now(); for (int i = 0; i < nc; i++) for (int k = 0; k < ne; k++) verdict(e[k], c[i]); double v = (ms_now() - t) * 1000 / (nc * ne);
    tt_nidle = ne; memcpy(tt_idle, e, sizeof e); idle_provider = idle_fake; t = ms_now(); int np = mark_targets(0, 0x1e, 1, e[0], c, nc, pre, pre2, &np2); double m = ms_now() - t; idle_provider = idle_default;
    FILE *l = lg; lg = fopen("bench.log", "w"); t = ms_now(); for (int i = 0; i < 2000; i++) LOG("adv49bac0 this=%lx arg=%lu tgt=%lx ret=%d", 1, 2, 3, i); double g = (ms_now() - t) / 2; fclose(lg); lg = l;
    fprintf(out, "PERF one adviser verdict %.2f us, one log line %.2f us, marking %d targets x %d officers %.2f ms (%d approved)\n", v, g, nc, ne, m, np);
}
// ---- the event list ----
static int TC f_yes(DWORD e) { return 1; } static int TC f_no(DWORD e) { return 0; } static int TC f_yes2(DWORD e, int f) { return 1; } static int TC f_no2(DWORD e, int f) { return 0; }
static int ep_calls, ep_row, ep_stop, ep_n, ea_calls, ea_ret[4], ep_win_ok, es_cmd; static DWORD ep_first; static char ea_q[1536];
static int f_evpick(DWORD *got, DWORD l, DWORD msg, DWORD a, DWORD b, DWORD c) {
    static DWORD it[128]; ep_n = lst_items(l, it, 128); ep_first = it[0]; ep_win_ok = *(DWORD *)0x67c8c0 == 1 && *(DWORD *)0x67c8c8 == 4; ep_calls++;
    if (ep_stop) return 0; *got = it[ep_row]; return 1;
}
static int f_evask(const char *const *opt, int n, const char *q, int d) { strcpy(ea_q, q); return n == 3 ? ea_ret[ea_calls++ & 3] : 99; }
static void TC f_evcmd(DWORD self, DWORD cmd) { es_cmd = cmd; }
#define SCAN() do { BYTE *top = arena_top; int live = h_live; ev_scan(); CHECK(h_live == live, "a scan leaves %d blocks behind", h_live - live); if (h_live == live) arena_top = top; } while (0)   // the test heap never reuses memory
// the tactics named in a result text against the ones the game's own function asks for, in order (all known: it asks for every one)
static int kn_q[64], kn_n; static int TC f_knall(DWORD o, int t) { if (kn_n < 64) kn_q[kn_n++] = t; return 1; }
static int text_tacs(int id, int *q) { int n = 0; for (int i = 0; i < EV_N; i++) if (EV[i].id == id) for (const BYTE *t = (const BYTE *)EV[i].res; *t; t += *t >= 0x81 ? 2 : 1) if (*t == '{') q[n++] = atoi((const char *)t + 1); return n; }
static void t_results(void) {
    static const struct { int id, skip, sites, per; DWORD fn, site; } L[3] = {{0x22, 0, 4, 4, 0x590240, 0x5901c0}, {0x26, 0, 4, 4, 0x590c20, 0x590bb0}, {0x38, 2, 3, 5, 0x58e600, 0x58e5a0}};
    static DWORD e[64]; e[14] = OFFI(3); int q[64], k = nfk; fake(0x44ebd0, f_knall);
    for (int j = 0; j < 3; j++) { int n = text_tacs(L[j].id, q); C(n == L[j].skip + L[j].sites * L[j].per);
        for (int st = 0; st < L[j].sites; st++) { int k2 = nfk; fake(L[j].site, f_site); rt_site = st; kn_n = 0; C(((get0_t)L[j].fn)((DWORD)e) == NO_TAC); unfake(k2); int at = L[j].id == 0x38 ? (st == 0 ? 0 : st == 1 ? 1 : 2) : st;
            C(kn_n == L[j].per); for (int i = 0; i < L[j].per; i++) CHECK(q[L[j].skip + at * L[j].per + i] == kn_q[i], "event %x site %d: text says tactic %d, the game %d", L[j].id, st, q[L[j].skip + at * L[j].per + i], kn_q[i]); } }
    unfake(k); int longest = 0; for (int i = 0; i < EV_N; i++) { const char *t = ev_result(i); int n = strlen(t); if (n > longest) longest = n; int br = 0; for (const BYTE *c = (const BYTE *)t; *c; c += *c >= 0x81 ? 2 : 1) br += *c == '{' || *c == '}'; C(strstr(t, EV[i].name) && !br); if (EV[i].id == 0x28) C(strstr(t, tac_name(26)) && strstr(t, tac_name(22))); }
    C(longest < (int)sizeof ev_buf); fprintf(out, "  info: longest result text %d bytes\n", longest);
}
static void t_events(void) {
    DWORD d0 = *(DWORD *)0x60f2f0, d1 = *(DWORD *)0x60f318; static BYTE st[EV_N]; char b[64]; DWORD info[4];
    for (int i = 0; i < EV_N; i++) { ev_row[i].vt = ev_vt; ev_row[i].i = i; }
    // the snapshot as it is: over = the game's flag, nothing changed in the world, the dice are put back
    static BYTE off[850 * 296]; memcpy(off, (void *)OFFI(0), sizeof off); ev_scan(); SCAN(); memcpy(st, ev_st, sizeof st);
    C(!memcmp(off, (void *)OFFI(0), sizeof off) && *(DWORD *)0x60f2f0 == d0 && *(DWORD *)0x60f318 == d1);
    int can = 0; for (int i = 0; i < EV_N; i++) {
        C((ev_st[i] == 2) == (EV[i].done != 255 && ev_flag(EV[i].done))); C(ev_st[i] == 1 || (!ev_nf[i] && !ev_np[i])); C(!EV[i].x || (ev_st[i] == 1) == (ev_np[i] > 0)); can += ev_st[i] == 1;
        for (int k = 0; k < ev_nf[i]; k++) C(ev_ok(ev_fo[i][k]) && *lord_name(ev_fo[i][k]) && (!EV[i].x || ((get0_t)0x4412f0)(ev_fo[i][k])));   // only players explore
    }
    fprintf(out, "  info: %d of %d events can happen in the snapshot\n", can, EV_N); SCAN(); C(!memcmp(st, ev_st, sizeof st));
    // every condition true: every event finds its places, the cells and the texts stay inside their buffers
    int k = nfk; for (int i = 0; i < EV_N; i++) fake(EV[i].cond, f_yes); fake(0x46f280, f_no2); SCAN(); unfake(k); int longest = 0;
    for (int i = 0; i < EV_N; i++) { C(ev_st[i] == 1); if (EV[i].x) C(ev_np[i] > 0 && ev_nf[i] == 1); int n = strlen(ev_detail(i)); if (n > longest) longest = n; C(strstr(ev_buf, EV[i].name) != NULL);
        for (int c = 201; c <= 204; c++) { ev_cell(i, c, b); C(strlen(b) < 40); } evr_num(&ev_row[i], 203); }
    C(longest < (int)sizeof ev_buf);
    // no condition true
    for (int i = 0; i < EV_N; i++) fake(EV[i].cond, f_no); fake(0x46f280, f_no2); SCAN(); unfake(k); for (int i = 0; i < EV_N; i++) { C(!ev_st[i]); ev_cell(i, 203, b); C(!*b); ev_cell(i, 204, b); C(!*b); ev_detail(i); }
    // all flags set
    fake(0x46f280, f_yes2); SCAN(); unfake(k); for (int i = 0; i < EV_N; i++) if (EV[i].done != 255) { C(ev_st[i] == 2 && !ev_np[i]); ev_detail(i); }
    // forces: no doubles, eight at most, a bad one has no name; the dice
    ev_nf[0] = 0; ev_add_force(0, 0); C(!ev_nf[0]); for (int i = 1; i < 12; i++) { ev_add_force(0, i); ev_add_force(0, i); } C(ev_nf[0] == 8); ev_nf[0] = 2; ev_fo[0][0] = ev_fo[0][1] = FO_BASE; ev_cell(0, 203, b); C(*b); ev_st[0] = 1; ev_detail(0); { int none = 0; for (int i = 0; i < 50; i++) none += !*lord_name(FO_BASE + i * FO_SIZE); C(none > 0); }
    ev_zero = 0; C(ev_dice(5, 0, 1) == 1 && ev_dice(1, 0, 1) == 0 && ev_pct(1, 0, 1) == 1 && ev_pct(0, 0, 1) == 0); ev_zero = 1; C(ev_dice(5, 0, 1) == 0 && ev_pct(60, 0, 1) == 0); ev_zero = 0;
    // the row object: same argument counts as the game's (a wrong one shifts the stack), columns
    EvRow *r = &ev_row[3]; SCAN(); for (int c = 201; c <= 204; c++) for (int i = 0; i < EV_N; i++) evr_num(&ev_row[i], c); ev_cell(3, 1, b); C(!strcmp(b, EV[3].name)); C(evr_num(r, 1) == EV_N - 3 && evr_yes(r) == 1 && !evr_none(r) && !evr_none1(r, 5) && evr_rtti(r)); evr_info(r, 1, info); C(info[0] == 1 && info[2] == 18); evr_info(r, 204, info); C(info[2] == 0x20e);
    { DWORD s[8]; ((get0_t)0x5c5cb0)((DWORD)s); C(evr_text(r, (DWORD)s, 1) == (int)strlen(EV[3].name) && evr_title((DWORD)r, 1, (DWORD)s) == 4 && evr_title((DWORD)r, 203, (DWORD)s) == 4); evr_title(OFFI(3), 1, (DWORD)s); ((get0_t)0x5c5e10)((DWORD)s); }
    // the window: what can happen first, back to the list or close, the borrowed window record is put back, the other commands go on to the game
    BYTE win[32]; memcpy(win, (void *)0x67c8b8, 32); fake(0x57da40, f_evpick); fake(0x4338f0, f_evask); fake(0x5216a0, f_evcmd);
    ep_calls = ea_calls = ep_stop = 0; ep_row = 2; ea_ret[0] = 0; ea_ret[1] = 0; ea_ret[2] = 1; ea_ret[3] = 2; ev_cmd(0, EV_CMD); C(ep_calls == 2 && ea_calls == 4 && ep_n == EV_N && ep_win_ok && strstr(ea_q, EV[((EvRow *)ep_first)->i].name) == NULL); C(!can || ev_st[((EvRow *)ep_first)->i] == 1);
    ep_stop = 1; ep_calls = 0; ev_cmd(0, EV_CMD); C(ep_calls == 1 && ea_calls == 4 && !memcmp(win, (void *)0x67c8b8, 32)); es_cmd = 0; ev_cmd(7, 0x2b13); C(es_cmd == 0x2b13 && ep_calls == 1); unfake(k);
    // switched off, or not the known menu: nothing is touched
    DWORD *m = (DWORD *)0x65f3f0, km[2] = {m[0], m[1]}; m[0] = 0x65ef70; m[1] = 10; strcpy(t_files, "no_event.on"); hook_events(); t_files[0] = 0; C(m[0] == 0x65ef70 && m[1] == 10); m[1] = 9; hook_events(); C(m[0] == 0x65ef70 && m[1] == 9); m[1] = 10; m[0] ^= 4; hook_events(); C(m[1] == 10); m[0] = km[0]; m[1] = km[1];
}
static void t_full(void) {
    WNDCLASSA wc; memset(&wc, 0, sizeof wc); wc.lpfnWndProc = DefWindowProcA; wc.lpszClassName = "T9HOST"; RegisterClassA(&wc);
    t_wnd = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, "T9HOST", "host", WS_POPUP, 0, 0, GW, GH, 0, 0, 0, 0); C(t_wnd != NULL);
    if (!lg) lg = fopen("san9patch.log", "w");
    t_bench(); t_basics(); t_install(); int k = nfk; fake_world();
    t_recruit(); t_explore(); t_scheme_exec(); t_scheme_target(); t_return(); t_queue(); t_bounds(); t_messages(); t_clocks(); t_reload(); t_keys(); t_texts(); t_hidden(); t_link(); t_help(); t_rows(); t_rites(); unfake(k); t_events(); t_results();
    t_present(); t_mouse(); t_scaler(); t_presenter(); t_window();
}
