// ---- test cases (included by tests.c before run()) ----
static int n_pass, n_fail;
#ifndef SORT_RECRUIT
#define SORT_RECRUIT(l, p, n, p2, n2) (sort_front(l, p, n), sort_front(l, p2, n2))   // how the picker sorted before sort_recruit existed
#endif
#define CHECK(c, ...) do { if (c) n_pass++; else { n_fail++; fprintf(out, "FAIL line %d: ", __LINE__); fprintf(out, __VA_ARGS__); fputc(10, out); } } while (0)

// fake game list: head pointer at +4, count at +0xc; nodes {next, prev, data}
static void mk_list(BYTE *l, DWORD (*nodes)[3], DWORD *vals, int n) {
    memset(l, 0, 0x40);
    for (int i = 0; i < n; i++) { nodes[i][0] = i + 1 < n ? (DWORD)nodes[i + 1] : 0; nodes[i][1] = i ? (DWORD)nodes[i - 1] : 0; nodes[i][2] = vals[i]; }
    *(DWORD *)(l + 4) = n ? (DWORD)nodes[0] : 0; *(int *)(l + 0xc) = n;
}

static void t_sort_front(void) {
    static BYTE l[0x40]; static DWORD nodes[512][3], vals[512], pre[512], got[512], exp[512];
    unsigned seed = 12345;
    for (int trial = 0; trial < 500; trial++) {
        seed = seed * 1103515245 + 12345; int n = (seed >> 16) % 301;
        for (int i = 0; i < n; i++) vals[i] = 0x1000 + i * 8;
        int np = 0; for (int i = 0; i < n; i++) { seed = seed * 1103515245 + 12345; if ((seed >> 16) % 3 == 0) pre[np++] = vals[i]; }
        for (int i = 0; i + 1 < np; i += 2) { DWORD t = pre[i]; pre[i] = pre[i + 1]; pre[i + 1] = t; }   // the order inside pre must not matter
        mk_list(l, (void *)nodes, vals, n);
        sort_front((DWORD)l, pre, np);
        int k = lst_items((DWORD)l, got, 512), m = 0;
        for (int i = 0; i < n; i++) { int in = 0; for (int j = 0; j < np; j++) if (pre[j] == vals[i]) in = 1; if (in) exp[m++] = vals[i]; }
        for (int i = 0; i < n; i++) { int in = 0; for (int j = 0; j < np; j++) if (pre[j] == vals[i]) in = 1; if (!in) exp[m++] = vals[i]; }
        int same = (k == n); for (int i = 0; i < n && same; i++) if (got[i] != exp[i]) same = 0;
        CHECK(same, "sort_front trial %d n=%d np=%d", trial, n, np);
        if (!same) break;
    }
    // two-tier use (target pickers): a second sort moves its items ahead and keeps the earlier order inside each group
    { DWORD v[6] = {10, 20, 30, 40, 50, 60}, a[3] = {20, 40, 60}, b[1] = {60}; mk_list(l, (void *)nodes, v, 6); sort_front((DWORD)l, a, 3); sort_front((DWORD)l, b, 1);
      int k = lst_items((DWORD)l, got, 512); DWORD want[6] = {60, 20, 40, 10, 30, 50};
      int same = k == 6; for (int i = 0; i < 6; i++) if (got[i] != want[i]) same = 0; CHECK(same, "two-tier order"); }
}

// recruit targets: approved first, and inside each half 在野, 俘虜, 一般 with the game's own order kept (types come from the snapshot's officers)
static int rec_rank_want(DWORD o) { int t = *(int *)(o + 0x84); return t == 5 ? 0 : t == 4 ? 1 : 2; }
static void t_sort_recruit(void) {
    static BYTE l[0x40]; static DWORD nodes[512][3], v[512], pre[512], pre2[512], got[512], v0[512]; static int save[512]; int n = 0, cnt[3] = {0, 0, 0};
    for (int i = 0; i < 850 && n < 300; i++) { DWORD o = OFF_BASE + i * OFF_SIZE; int t = *(int *)(o + 0x84); if (*(DWORD *)o == 0x616120 && t >= 1 && t <= 5) { save[n] = t; v0[n] = o; *(int *)(o + 0x84) = n % 5 + 1; v[n++] = o; cnt[rec_rank_want(o)]++; } }   // the snapshot has no 在野 officer: hand out types 1..5, restored below
    fprintf(out, "  info: recruit sort on %d officers: free %d, captive %d, serving %d\n", n, cnt[0], cnt[1], cnt[2]);
    CHECK(n > 50 && cnt[0] && cnt[1] && cnt[2], "snapshot lacks one of the three statuses");
    unsigned seed = 777;
    for (int trial = 0; trial < 300; trial++) {
        for (int i = n - 1; i > 0; i--) { seed = seed * 1103515245 + 12345; int j = (seed >> 16) % (i + 1); DWORD t = v[i]; v[i] = v[j]; v[j] = t; }
        int np = 0, np2 = 0; for (int i = 0; i < n; i++) { seed = seed * 1103515245 + 12345; int r = (seed >> 16) % 4; if (r < 2) pre[np++] = v[i]; if (r < 1) pre2[np2++] = v[i]; }
        if (trial == 0) np = np2 = 0; if (trial == 1) { np = n; memcpy(pre, v, n * 4); }
        mk_list(l, (void *)nodes, v, n);
        SORT_RECRUIT((DWORD)l, pre, np, pre2, np2);
        int k = lst_items((DWORD)l, got, 512), ok = k == n, last = -1, lastpos = -1;
        for (int i = 0; i < k && ok; i++) {
            int in = 0, pos = -1; for (int j = 0; j < np; j++) if (pre[j] == got[i]) in = 1; for (int j = 0; j < n; j++) if (v[j] == got[i]) pos = j;
            int key = (in ? 0 : 3) + rec_rank_want(got[i]);
            if (key < last || (key == last && pos <= lastpos)) ok = 0;
            last = key; lastpos = pos;
        }
        CHECK(ok, "recruit order, trial %d n=%d np=%d", trial, n, np); if (!ok) break;
    }
    for (int i = 0; i < n; i++) *(int *)(v0[i] + 0x84) = save[i];
}

// recruit executors: approved first, 政治 high to low inside each half, equal values keep their order
static void t_sort_politics(void) {
    static BYTE l[0x40]; static DWORD nodes[512][3], v[512], pre[512], got[512]; int n = 0; unsigned seed = 99;
    for (int i = 0; i < 850 && n < 200; i++) { DWORD o = OFF_BASE + i * OFF_SIZE; if (*(DWORD *)o == 0x616120) v[n++] = o; }
    for (int trial = 0; trial < 200; trial++) {
        for (int i = n - 1; i > 0; i--) { seed = seed * 1103515245 + 12345; int j = (seed >> 16) % (i + 1); DWORD t = v[i]; v[i] = v[j]; v[j] = t; }
        int np = 0; for (int i = 0; i < n; i++) { seed = seed * 1103515245 + 12345; if ((seed >> 16) % 3 == 0) pre[np++] = v[i]; }
        mk_list(l, (void *)nodes, v, n); sort_politics((DWORD)l); sort_front((DWORD)l, pre, np);
        int k = lst_items((DWORD)l, got, 512), ok = k == n, lh = 0, lp = 1 << 30, lpos = -1;
        for (int i = 0; i < k && ok; i++) {
            int h = 1, pos = -1, p = *(int *)(got[i] + 0x60); for (int j = 0; j < np; j++) if (pre[j] == got[i]) h = 0; for (int j = 0; j < n; j++) if (v[j] == got[i]) pos = j;
            if (h < lh || (h == lh && (p > lp || (p == lp && pos <= lpos)))) ok = 0;
            lh = h; lp = p; lpos = pos;
        }
        CHECK(ok, "executor order, trial %d", trial); if (!ok) break;
    }
}

// a row is recoloured for the object it stands for, not for names that show up in its other columns
static void t_row_hot(void) {
    memset(rgood, 0, sizeof rgood); memset(good, 0, sizeof good); hot_clear();
    int city = RG_N + 28; rgood[city] = 1; good[7] = 1;
    marking_rg = 1; int n = 0; for (int i = 0; i < RG_N + CT_N; i++) if (row_hot(region_at(i)) != (i == city)) n++;
    CHECK(n == 0, "region rows: %d wrong", n);
    CHECK(!row_hot(OFF_BASE + 7 * OFF_SIZE), "officer row while a region list is open"); marking_rg = 0;
    marking = 1; n = 0; for (int i = 0; i < OFF_N; i++) if (row_hot(OFF_BASE + i * OFF_SIZE) != (i == 7)) n++;
    CHECK(n == 0, "officer rows: %d wrong", n); CHECK(!row_hot(region_at(city)), "region row while an officer list is open"); marking = 0;
    CHECK(!row_hot(region_at(city)) && !row_hot(OFF_BASE + 7 * OFF_SIZE) && !row_hot(0), "no picker open");
    appr[0] = 0x1234; appr_n = 1; CHECK(row_hot(0x1234) && !row_hot(0x1238), "facility / force rows"); hot_clear();
    rgood[city] = 0; good[7] = 0;
}

// approved rows: blue text on a normal row, blue bar with untouched text on the selected (gold) row; drawing twice changes nothing more
static void t_recolor(void) {
    for (int bpp = 16; bpp <= 32; bpp += 16) for (int gold = 0; gold < 2; gold++) {
        static BYTE bits[200 * 20 * 4], one[200 * 20 * 4]; int by = bpp / 8; memset(bits, 0, sizeof bits);
        for (int i = 0; i < 200 * 20; i++) { int text = i % 5 == 0; if (text) pix_put(bits + i * by, bpp, 1, 224, 224, 224); else if (gold) pix_put(bits + i * by, bpp, 1, 152, 120, 48); }
        for (int pass = 0; pass < 2; pass++) {
            int band = 0; for (int i = 0; i < 4000; i++) band += pix_band(bits + i * by, bpp, 1); band = band * 2 > 4000;
            CHECK(band == gold, "selected row detected bpp %d gold %d pass %d", bpp, gold, pass);
            for (int i = 0; i < 4000; i++) recolor_pix(bits + i * by, bpp, 1, band);
            if (!pass) memcpy(one, bits, sizeof one);
        }
        CHECK(!memcmp(one, bits, sizeof one), "second pass changes pixels, bpp %d gold %d", bpp, gold);
        int r, g, b; pix_get(bits, bpp, 1, &r, &g, &b); CHECK(gold ? r == g && g == b : b > r + 100, "text colour bpp %d gold %d: %d %d %d", bpp, gold, r, g, b);
        pix_get(bits + by, bpp, 1, &r, &g, &b); CHECK(gold ? b > r + 28 : !r && !g && !b, "background bpp %d gold %d: %d %d %d", bpp, gold, r, g, b);
    }
}
// queued commands: the execute function of every multi-officer command has exactly one speaking call, and only that one is silenced, once
static void t_quiet(void) {
    static const struct { int kind; DWORD fn, call; } E[] = {{1,0x49b780,0x49b800},{2,0x49a590,0x49a5ef},{3,0x493950,0x4939ba},{4,0x49c920,0x49c98a},{5,0x499e30,0x499e92},{6,0x499850,0x4998c8},{7,0x4974c0,0x497540},
        {8,0x49d6b0,0x49d72a},{9,0x49f520,0x49f59b},{10,0x494d50,0x494db9},{11,0x496cc0,0x496d29},{12,0x494770,0x4947d9},{13,0x498c40,0x498caa}};
    static BYTE cmd[0x100];
    for (int i = 0; i < 13; i++) {
        memset(cmd, 0, sizeof cmd); DWORD e = OFF_BASE + 10 * OFF_SIZE, t = OFF_BASE + 20 * OFF_SIZE; int k = E[i].kind;
        if (k <= 2) ((ctor_t)(k == 1 ? 0x49b540 : 0x49a4a0))(cmd, 0, e, t);
        else if (SCH[k].tgt2off) ((ctor4_t)SCH[k].cmd_ctor)(cmd, 0, e, t, (DWORD)giftbuf); else ((ctor_t)SCH[k].cmd_ctor)(cmd, 0, e, t);
        quiet_fn = 0; CHECK(!say_quiet(E[i].call + 5), "kind %d: the first officer must speak", k);
        quiet_next(cmd); CHECK(quiet_fn == E[i].fn, "kind %d execute function %lx", k, quiet_fn);
        CHECK(!say_quiet(0x434000), "kind %d: other messages stay", k);
        CHECK(say_quiet(E[i].call + 5) && !say_quiet(E[i].call + 5), "kind %d: silenced exactly once", k);
    }
    msg_t0 = 5000; CHECK(msg_left(5000) > 50 && msg_left(6900) > 50 && msg_left(6950) == 50 && msg_left(90000) == 50, "message time");
}
static void t_anim_speed(void) {
    int i0 = spd_i; DWORD p0 = prog_last; spd_i = 5; prog_last = 1000;
    CHECK(spd_want(1500) == 8 && spd_want(1700) == 1, "turn speed ends 700 ms after the map stops");
    anim_on = 1; CHECK(spd_want(60000) == 8, "duel / tactic keeps the speed"); prog_last = 0; CHECK(spd_want(60000) == 8, "also before any turn ran");
    anim_on = 0; CHECK(spd_want(60000) == 1, "normal speed afterwards");
    anim_on = 1; CHECK(anim_speed() == 8, "duel text speed"); anim_on = 0; CHECK(anim_speed() == 1, "text speed outside duels");
    for (int n = 1; n <= 16; n *= 2) { int left = 3000, k = 0; while (left > 0) { left = duel_left(left, n) - 50; k++; } CHECK(k == (60 + n - 1) / n, "x%d: %d ticks", n, k); }
    spd_i = i0; prog_last = p0;
    CHECK(*(BYTE *)0x5424d8 == 0xe8 && *(BYTE *)0x541a62 == 0xe8, "call sites");
}
static void t_label(void) {
    cur_scale = 1; lab_until = 0; CHECK(!lab_want(100000), "label hidden while idle");
    cur_scale = 4; CHECK(lab_want(100000), "label shown while fast"); cur_scale = 1;
    CHECK(lab_want(100900) && !lab_want(101001), "label goes away within a second"); lab_until = 0;
}

static void t_speed_clock(void) {
    Vclk c = {0, 0, 1}; cur_scale = 1;
    CHECK(vclk(&c, 1000) == 1000, "x1 identity");
    CHECK(vclk(&c, 1500) == 1500, "x1 identity 2");
    cur_scale = 4; DWORD a = vclk(&c, 2000); CHECK(a == 2000, "continuous at switch (%lu)", a);
    DWORD b = vclk(&c, 2100); CHECK(b - a == 400, "x4 slope (%lu)", b - a);
    cur_scale = 1; DWORD d = vclk(&c, 2200); CHECK(d == b + 400, "continuous switching back (%lu vs %lu)", d, b + 400);
    DWORD e = vclk(&c, 2300); CHECK(e - d == 100, "back to x1 slope");
    cur_scale = 16; DWORD f0 = vclk(&c, 0xfffffff0u); DWORD f1 = vclk(&c, 0x10u); CHECK(f1 - f0 == 16u * 0x20u, "tick wrap-around keeps slope (%lu)", f1 - f0);
    cur_scale = 1;
}

static void t_verdict_vs_game(void) {
    FILE *t = fopen("snap_truth.txt", "r"); if (!t) { CHECK(0, "no snap_truth.txt"); return; }
    int e, g, q, n = 0, bad = 0, ngood = 0;
    while (fscanf(t, "%d %d %d", &e, &g, &q) == 3) {
        int r = verdict(OFF_BASE + e * OFF_SIZE, OFF_BASE + g * OFF_SIZE), want = q == 1 ? 1 : q == 3 ? 0 : -1; n++;
        if (want == 1) ngood++;
        if (r != want) { bad++; if (bad <= 5) fprintf(out, "  verdict mismatch %d,%d game=%d host=%d\n", e, g, want, r); }
    }
    fclose(t);
    CHECK(n > 3000 && bad == 0, "patch verdict() vs in-game advisor: %d pairs, %d mismatches, %d good", n, bad, ngood);
}


// mark_targets() against the verdicts the real game produced (snap_truth.txt): idle officers = the executors in the file, targets = the other officers in it
static DWORD tt_idle[16]; static int tt_nidle;
static int idle_fake(DWORD dlg, int ltype, DWORD *ex, int max) { for (int i = 0; i < tt_nidle; i++) ex[i] = tt_idle[i]; return tt_nidle; }
static void t_mark_targets(void) {
    static int truth_q[2000][2000]; static int execs[16], nex, tg[2000], ntg; int e, g, q;
    FILE *t = fopen("snap_truth.txt", "r"); if (!t) { CHECK(0, "no snap_truth.txt"); return; }
    for (int i = 0; i < 2000; i++) for (int k = 0; k < 2000; k++) truth_q[i][k] = -9;
    while (fscanf(t, "%d %d %d", &e, &g, &q) == 3) {
        int a; for (a = 0; a < nex && execs[a] != e; a++); if (a == nex && nex < 16) execs[nex++] = e;
        int b; for (b = 0; b < ntg && tg[b] != g; b++); if (b == ntg && ntg < 2000) tg[ntg++] = g;
        truth_q[e][g] = q == 1 ? 1 : q == 3 ? 0 : -1;
    }
    fclose(t);
    tt_nidle = nex; for (int i = 0; i < nex; i++) tt_idle[i] = OFF_BASE + execs[i] * OFF_SIZE;
    DWORD c[512], pre[512], pre2[512]; int nc = 0, np2 = 0, cidx[512];
    for (int b = 0; b < ntg && nc < 512; b++) { int isx = 0; for (int a = 0; a < nex; a++) if (execs[a] == tg[b]) isx = 1; if (!isx) { c[nc] = OFF_BASE + tg[b] * OFF_SIZE; cidx[nc++] = tg[b]; } }
    idle_provider = idle_fake;
    int bi = 0, bestn = -1;   // "current executor" = the one the game says can recruit the most of these targets
    for (int a = 0; a < nex; a++) { int cnt = 0; for (int b = 0; b < nc; b++) cnt += truth_q[execs[a]][cidx[b]] == 1; if (cnt > bestn) { bestn = cnt; bi = a; } }
    int np = mark_targets(0, 0x1e, 1, tt_idle[bi], c, nc, pre, pre2, &np2);
    int want = 0, want2 = 0, mism = 0;
    for (int b = 0; b < nc; b++) {
        int any = 0; for (int a = 0; a < nex; a++) if (truth_q[execs[a]][cidx[b]] == 1) any = 1;
        int isg = good[cidx[b]];
        if (any != isg) mism++;
        want += any; want2 += truth_q[execs[bi]][cidx[b]] == 1;
    }
    CHECK(mism == 0, "good[] disagrees with the game's own verdicts for %d targets", mism);
    CHECK(np == want && np2 == want2, "approved %d (game says %d), ok for the current executor %d (game says %d)", np, want, np2, want2);
    int only_others = np - np2;
    fprintf(out, "  info: %d targets, %d idle executors, approved %d, ok for current executor %d, ok only for another officer %d\n", nc, nex, np, np2, only_others);
    CHECK(np > 0 && np2 <= np, "tiers sane");
    CHECK(only_others > 0, "no target that only another officer can recruit: the regression case is not exercised by this snapshot");
    // tier order after the two sorts used in pick_wrap: current-executor-ok first, then others-ok, then the rest
    { static BYTE l[0x40]; static DWORD nodes[512][3], got[512]; mk_list(l, (void *)nodes, c, nc); sort_front((DWORD)l, pre, np); sort_front((DWORD)l, pre2, np2);
      int k = lst_items((DWORD)l, got, 512), ok = k == nc, phase = 0;
      for (int i = 0; i < k && ok; i++) { int idx = (got[i] - OFF_BASE) / OFF_SIZE; int tier = truth_q[execs[bi]][idx] == 1 ? 0 : good[idx] ? 1 : 2; if (tier < phase) ok = 0; if (tier > phase) phase = tier; }
      CHECK(ok, "list order after the two-tier sort"); }
    idle_provider = idle_default;
}

// ---- diplomacy multi-pick must follow the final target; the header scan must not repeat ----
static DWORD rp_new_target, rp_exec0, rp_type; static DWORD rp_gift_new[4];
static BYTE rp_menu[0x80], rp_cmd[0x80];
// fake factories: the player multi-picked executors for the old target (pk_tg), then changed the target to rp_new_target and confirmed
static DWORD __attribute__((thiscall)) rp_factory9(DWORD self) {
    sel_n = 3; for (int k = 0; k < 3; k++) sel_exec[k] = OFF_BASE + (10 + k) * OFF_SIZE;
    ((ctor4_t)0x49f210)(rp_cmd, 0, sel_exec[0], rp_new_target, (DWORD)rp_gift_new);
    return (DWORD)rp_cmd;
}
static DWORD __attribute__((thiscall)) rp_factory7(DWORD self) {
    sel_n = 3; for (int k = 0; k < 3; k++) sel_exec[k] = OFF_BASE + (10 + k) * OFF_SIZE;
    ((ctor_t)0x497470)(rp_cmd, 0, sel_exec[0], rp_new_target);
    return (DWORD)rp_cmd;
}
static DWORD __attribute__((thiscall)) rp_factory8(DWORD self) {
    sel_n = 3; for (int k = 0; k < 3; k++) sel_exec[k] = OFF_BASE + (10 + k) * OFF_SIZE;
    ((ctor4_t)0x49d640)(rp_cmd, 0, sel_exec[0], rp_new_target, 0x33330000);
    return (DWORD)rp_cmd;
}
static double ms_now(void) { LARGE_INTEGER f, c; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return c.QuadPart * 1000.0 / f.QuadPart; }
static void t_diplomacy_target(void) {
    DWORD A = 0x11110000, B = 0x22220000;
    memset(rp_menu, 0, sizeof rp_menu); q_n = q_i = 0; q_kind = 0;
    pk_tg = A; memset(giftbuf, 0, sizeof giftbuf); ((DWORD *)giftbuf)[1] = 1000; pk_tg2 = (DWORD)giftbuf;
    rp_new_target = B; rp_gift_new[1] = 3800;
    mksch_wrap(9, (DWORD)rp_menu, (DWORD)rp_factory9);
    fprintf(out, "REPRO gift: first cmd target=%lx amount=%lu ; extra target=%lx amount=%lu (n=%d)\n", *(DWORD *)0x1555644, *(DWORD *)0x1555650, q_tgt[0], ((DWORD *)q_tgt2[0])[1], q_n);
    CHECK(q_tgt[0] == B, "gift: extra officers go to the OLD target %lx, first goes to %lx", q_tgt[0], B);
    CHECK(((DWORD *)q_tgt2[0])[1] == 3800, "gift: extra officers carry the OLD amount");
    q_n = q_i = 0; q_kind = 0; pk_tg = 0; pk_tg2 = 0;
    mksch_wrap(7, (DWORD)rp_menu, (DWORD)rp_factory7);
    fprintf(out, "REPRO surrender, executor picked before target: first=%lx extra=%lx\n", *(DWORD *)0x1555624, q_tgt[0]);
    CHECK(q_tgt[0] == B, "surrender: extra officers get target %lx", q_tgt[0]);
    q_n = q_i = 0; q_kind = 0;
    pk_tg = A; pk_tg2 = A; mksch_wrap(8, (DWORD)rp_menu, (DWORD)rp_factory8);
    CHECK(q_n == 2 && q_tgt[0] == B && q_tgt2[0] == 0x33330000, "request: extra officers get %lx / %lx", q_tgt[0], q_tgt2[0]);
    q_n = q_i = 0; q_kind = 0;
    // header scan
    MEMORY_BASIC_INFORMATION m; double tot = 0; for (BYTE *a = (BYTE *)0x1000000; a < (BYTE *)0x7ff00000 && VirtualQuery(a, &m, sizeof m); a = (BYTE *)m.BaseAddress + m.RegionSize) if (m.State == MEM_COMMIT && !(m.Protect & (PAGE_GUARD | PAGE_NOACCESS))) tot += m.RegionSize;
    for (int i = 0; i < 4; i++) { hdr_done = 0; double t = ms_now(); patch_header(); fprintf(out, "SCAN call %d: %.1f ms, patched=%d, committed %.0f MB\n", i + 1, ms_now() - t, hdr_done, tot / 1048576); }
}

static void run_tests(void) {
    t_diplomacy_target(); t_sort_front(); t_sort_recruit(); t_sort_politics(); t_row_hot(); t_recolor(); t_quiet(); t_anim_speed(); t_label(); t_speed_clock(); t_verdict_vs_game(); t_mark_targets();
    fprintf(out, "RESULT pass=%d fail=%d\n", n_pass, n_fail);
}
