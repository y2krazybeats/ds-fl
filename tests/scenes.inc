static long T;
static int s_snapN;
static void wait_f(long n) { T += n; }
static void tp(int x, int y)
{
    tap(T, 0, x, y);
    T += 8;
}
static void key(u32 k)
{
    press(T, k);
    T += 6;
}
static void drg(int x0, int y0, int x1, int y1, int frames)
{
    for (int i = 0; i <= frames; i++) ev(T + i, KEY_TOUCH, x0 + (x1 - x0) * i / frames, y0 + (y1 - y0) * i / frames);
    T += frames + 4;
}
static void path(const int *pts, int n, int framesPerLeg)
{
    for (int k = 0; k + 1 < n; k++) {
        int x0 = pts[2 * k], y0 = pts[2 * k + 1], x1 = pts[2 * k + 2], y1 = pts[2 * k + 3];
        for (int i = 0; i < framesPerLeg; i++)
            ev(T + i, KEY_TOUCH, x0 + (x1 - x0) * i / framesPerLeg, y0 + (y1 - y0) * i / framesPerLeg);
        T += framesPerLeg;
    }
    ev(T, KEY_TOUCH, pts[2 * n - 2], pts[2 * n - 1]);
    T += 4;
}
static void hold_at(int x, int y, int frames)
{
    for (int i = 0; i < frames; i++) ev(T + i, KEY_TOUCH, x, y);
    T += frames + 2;
}
static void snap(const char *name)
{
    char *n = malloc(48);
    snprintf(n, 48, "%02d_%s", s_snapN++, name);
    shot(T, n);
    FILE *f = fopen("/tmp/sim/snaps.txt", s_snapN == 1 ? "w" : "a");
    if (f) {
        fprintf(f, "%s %ld\n", n, T);
        fclose(f);
    }
}
static void vstart(void) { s_vidFrom = T; }

#define DK(i) (36 * (i) + 18), 182

static void scene_swing(void)
{
    tp(DK(1));
    wait_f(10);
    vstart();
    snap("rack");
    key(KEY_START);
    wait_f(90);
    drg(165, 7, 240, 7, 40);
    snap("swing_75");
    wait_f(120);
    hold_at(75, 81, 32);
    snap("hat_menu");
    wait_f(6);
    tp(80, 60 + 1 + 6 * 14 + 7);
    snap("hat_straight");
    wait_f(150);
    drg(168, 7, 60, 7, 30);
    snap("swing_off");
    wait_f(60);
    key(KEY_START);
    wait_f(20);
}

static void scene_auto(void)
{
    key(KEY_SELECT);
    tp(DK(4));
    wait_f(6);
    tp(2 + 1 * 28 + 10, 60);
    wait_f(10);
    vstart();
    snap("mixer");
    tp(236, 182);
    wait_f(20);
    snap("tweak");
    tp(234, 27);
    wait_f(40);
    snap("rec_on");
    {
        static const int p[] = { 25, 140, 25, 85, 25, 135, 25, 70, 25, 125, 25, 140 };
        path(p, 6, 45);
    }
    snap("recorded");
    tp(234, 27);
    wait_f(60);
    snap("knob_moves");
    wait_f(120);
    tp(236, 182);
    tp(DK(0));
    wait_f(30);
    snap("lane");
    wait_f(150);
    {
        static const int p[] = { 155, 165, 170, 140, 185, 165, 200, 140, 215, 165, 230, 140, 245, 165 };
        path(p, 7, 8);
    }
    snap("drawn");
    wait_f(240);
    key(KEY_START);
    wait_f(10);
}

static void scene_chop(void)
{
    tp(DK(1));
    wait_f(10);
    hold_at(75, 131, 32);
    snap("menu");
    tp(80, 68);
    wait_f(10);
    snap("plugin");
    tp(30, 46);
    wait_f(20);
    tp(184, 7);
    wait_f(10);
    snap("samples");
    tp(60, 20);
    wait_f(20);
    tp(60, 20);
    wait_f(30);
    snap("loaded");
    vstart();
    tp(DK(1));
    wait_f(10);
    hold_at(75, 131, 32);
    tp(80, 138);
    wait_f(30);
    snap("chop_view");
    tp(144, 25);
    wait_f(30);
    snap("hits");
    for (int i = 0; i < 6; i++) {
        tp(20 + i * 38, 80);
        wait_f(14);
    }
    tp(80, 131);
    tp(160, 80);
    wait_f(20);
    snap("added");
    tp(30, 131);
    wait_f(10);
    tp(60, 159);
    wait_f(30);
    snap("piano");
    key(KEY_START);
    wait_f(260);
    snap("piano_playing");
    key(KEY_START);
    wait_f(10);
}

static void scene_rec(void)
{
    tp(DK(1));
    wait_f(10);
    vstart();
    tp(80, 155);
    wait_f(10);
    snap("add_menu");
    tp(100, 166);
    wait_f(30);
    snap("rec_screen");
    tp(128, 96);
    wait_f(60);
    snap("count_in");
    wait_f(120);
    snap("recording");
    wait_f(240);
    tp(128, 96);
    wait_f(20);
    snap("edit");
    drg(9, 60, 30, 60, 20);
    wait_f(10);
    tp(90, 122);
    wait_f(20);
    snap("normalized");
    tp(30, 122);
    wait_f(60);
    tp(212, 122);
    wait_f(30);
    snap("saved");
    for (int st = 2; st < 16; st += 4) tp(105 + st * 9 + 4, RY(6, 5));
    key(KEY_START);
    wait_f(240);
    snap("playing");
    key(KEY_START);
    wait_f(10);
}

static void scene_export(void)
{
    sim_live_export = 1;
    key(KEY_SELECT);
    tp(DK(0));
    wait_f(10);
    vstart();
    snap("playlist");
    key(KEY_L | KEY_X);
    wait_f(30);
    snap("export_menu");
    tp(128, 68);
    snap("exporting");
    wait_f(60);
    snap("exporting2");
    wait_f(200);
    snap("done");
}

static void steps(int nch, int row, const char *pat)
{
    for (int st = 0; st < 16; st++)
        if (pat[st] == 'x') {
            tap(T, 0, 105 + st * 9 + 4, RY(nch, row));
            T += 5;
        } else if (pat[st] == 'r') {
            tap(T, KEY_R, 105 + st * 9 + 4, RY(nch, row));
            T += 5;
        }
}

static void scene_cook(void)
{
    sim_live_export = 1;
    tp(8, 8);
    tp(44, 7);
    tp(136, 159);
    wait_f(6);
    tp(100, 34 + 2 * 14 + 7);
    tp(200, 159);
    wait_f(40);
    vstart();
    snap("empty");
    wait_f(30);
    steps(5, 0, "x.....x...x.....");
    steps(5, 1, "....x.......x...");
    snap("kick_clap");
    key(KEY_START);
    wait_f(60);
    steps(5, 2, "x.x.x.x.x.x.x.r.");
    wait_f(40);
    steps(5, 4, "...x......x..x..");
    wait_f(120);
    snap("drums");
    drg(165, 7, 186, 7, 24);
    wait_f(150);
    tp(80, 155);
    wait_f(20);
    snap("add");
    tp(100, 88 + 1 + 2 * 14 + 7);
    wait_f(50);
    snap("synth");
    tp(247, 28);
    wait_f(20);
    tp(75, RY(6, 5));
    tp(75, RY(6, 5));
    wait_f(30);
    snap("piano");
    {
        static const int nx[6] = { 0, 3, 6, 8, 10, 13 }, ny[6] = { 6, 4, 6, 3, 2, 4 };
        for (int i = 0; i < 6; i++) {
            tp(24 + 14 * nx[i] + 3, 26 + 8 * ny[i] + 3);
            wait_f(10);
        }
    }
    wait_f(200);
    snap("melody");
    tp(DK(0));
    wait_f(20);
    for (int b = 0; b < 4; b++) {
        tp(42 + 19 * b + 5, 27 + 5);
        wait_f(6);
    }
    key(KEY_SELECT);
    wait_f(10);
    key(KEY_START);
    wait_f(4);
    key(KEY_START);
    snap("song");
    wait_f(200);
    tp(DK(4));
    wait_f(10);
    tp(2 + 1 * 28 + 10, 60);
    tp(236, 182);
    wait_f(20);
    tp(234, 27);
    {
        static const int p[] = { 25, 140, 25, 90, 25, 140, 25, 80, 25, 140 };
        path(p, 5, 40);
    }
    tp(234, 27);
    tp(236, 182);
    snap("automated");
    tp(DK(0));
    wait_f(400);
    key(KEY_START);
    wait_f(20);
    key(KEY_L | KEY_X);
    wait_f(40);
    tp(128, 68);
    wait_f(60);
    snap("shared");
    wait_f(90);
}

static void scene_dbg(void)
{
    tp(8, 8);
    tp(44, 7);
    tp(136, 159);
    wait_f(6);
    snap("newlist");
    tp(100, 34 + 2 * 14 + 7);
    snap("picked");
    tp(200, 159);
    wait_f(30);
    snap("empty");
    vstart();
    steps(5, 0, "x.....x...x.....");
    snap("t1");
    T += 6;
    snap("t2");
}

static void scene_fz_chop(void)
{
    tp(DK(1));
    wait_f(10);
    hold_at(75, 131, 32);
    tp(80, 68);
    wait_f(10);
    tp(30, 46);
    wait_f(20);
    tp(184, 7);
    wait_f(10);
    tp(60, 20);
    wait_f(20);
    tp(60, 20);
    wait_f(30);
    tp(DK(1));
    wait_f(10);
    hold_at(75, 131, 32);
    tp(80, 138);
    wait_f(30);
}

static void scene_fz_rec(void)
{
    tp(DK(1));
    wait_f(10);
    tp(80, 155);
    wait_f(10);
    tp(100, 166);
    wait_f(30);
}

static void scene_fz_lane(void)
{
    key(KEY_SELECT);
    tp(DK(4));
    tp(2 + 1 * 28 + 10, 60);
    tp(236, 182);
    tp(234, 27);
    {
        static const int p[] = { 25, 140, 25, 85, 25, 135 };
        path(p, 3, 45);
    }
    tp(234, 27);
    tp(236, 182);
    tp(DK(0));
    wait_f(20);
}

static void scene_lid(void)
{
    tp(DK(1));
    wait_f(10);
    vstart();
    key(KEY_START);
    wait_f(120);
    snap("playing");
    press(T, KEY_LID);
    T += 4;
    snap("lid_open_again");
    wait_f(120);
    snap("still_quiet");
    key(KEY_START);
    wait_f(150);
    snap("playing_again");
    key(KEY_START);
    wait_f(10);
}

static void scene_kits(void)
{
    tp(DK(5));
    wait_f(45);
    vstart();
    snap("kits");
    key(KEY_A);
    wait_f(45);
    snap("loose_pack");
    tp(160, 17 + 10 * 14 + 7);
    wait_f(30);
    snap("loaded");
    tp(DK(1));
    wait_f(45);
    snap("rack");
    key(KEY_START);
    wait_f(200);
    key(KEY_START);
    wait_f(45);
}

static void scene_cutcopy(void)
{
    tp(DK(0));
    wait_f(45);
    vstart();
    snap("playlist");
    tp(113, 8);
    tp(40 + 19 + 2, 37);
    wait_f(45);
    snap("cut");
    tp(68, 8);
    tp(40 + 19 + 9, 37);
    wait_f(45);
    snap("picked_up");
    tp(40 + 19 * 4 + 9, 55);
    wait_f(45);
    snap("pasted");
    tp(40 + 19 * 7 + 9, 73);
    wait_f(45);
    snap("pasted_again");
}

static void open_menu_tab(int tab)
{
    key(KEY_L | KEY_SELECT);
    wait_f(6);
    tp(18 + tab * 54 + 20, 7);
    wait_f(6);
}

static void scene_c_dupundo(void)
{
    tp(DK(1));
    wait_f(45);
    vstart();
    tp(40, 7);
    wait_f(40);
    snap("pattern_menu");
    tp(80, 55);
    wait_f(45);
    snap("duplicated");
    key(KEY_L | KEY_B);
    wait_f(45);
    snap("undone");
    key(KEY_R | KEY_B);
    wait_f(45);
    snap("redone");
    key(KEY_START);
    wait_f(120);
    snap("playing_copy");
    key(KEY_START);
}

static void scene_c_loud(void)
{
    sim_live_export = 1;
    open_menu_tab(2);
    tp(173, 19 + 6 * 17 + 8);
    wait_f(6);
    snap("loud_on");
    key(KEY_B);
    wait_f(6);
    key(KEY_SELECT);
    tp(DK(0));
    key(KEY_L | KEY_X);
    wait_f(30);
    tp(128, 68);
    wait_f(260);
    snap("exported");
}

static void scene_c_themes(void)
{
    tp(DK(1));
    key(KEY_START);
    wait_f(60);
    vstart();
    static const int tx[5] = { 27, 77, 125, 177, 227 };
    for (int i = 0; i < 5; i++) {
        open_menu_tab(1);
        tp(tx[i], 41);
        wait_f(6);
        key(KEY_B);
        wait_f(40);
        static const char *nm[5] = { "theme0_playing", "theme1_playing", "theme2_playing", "theme3_playing", "theme4_playing" };
        snap(nm[i]);
    }
    open_menu_tab(1);
    tp(tx[0], 41);
    key(KEY_B);
    key(KEY_START);
}

static void scene_c_autolid(void)
{
    key(KEY_SELECT);
    tp(DK(4));
    wait_f(6);
    tp(2 + 1 * 28 + 10, 60);
    wait_f(10);
    tp(236, 182);
    wait_f(20);
    tp(234, 27);
    wait_f(40);
    {
        static const int p[] = { 25, 140, 25, 85, 25, 135 };
        path(p, 3, 30);
    }
    press(T, KEY_TOUCH | KEY_LID);
    T += 4;
    snap("after_lid");
    wait_f(30);
    tp(236, 182);
    tp(DK(0));
    wait_f(20);
    snap("lane_after_lid");
}

static void scene_c_reclid(void)
{
    tp(DK(1));
    wait_f(10);
    tp(80, 155);
    wait_f(10);
    tp(100, 166);
    wait_f(30);
    tp(128, 96);
    wait_f(200);
    snap("recording");
    press(T, KEY_LID);
    T += 4;
    wait_f(10);
    snap("after_lid");
    tp(212, 122);
    wait_f(30);
    snap("saved");
}

static void scene_c_fresh(void)
{
    wait_f(30);
    snap("first_screen");
    tp(DK(5));
    wait_f(10);
    snap("browser_empty_sd");
    tp(DK(1));
    key(KEY_START);
    wait_f(120);
    snap("playing");
    key(KEY_START);
}

static void close_dd(void) { tp(3, 170); }

static void scene_menus(void)
{
    tp(DK(1));
    wait_f(10);
    vstart();
    wait_f(40);
    snap("rack");
    key(KEY_START);
    wait_f(100);
    hold_at(75, 31, 32);
    wait_f(50);
    snap("channel_menu");
    close_dd();
    wait_f(20);
    tp(80, 156);
    wait_f(60);
    snap("add_menu");
    close_dd();
    wait_f(20);
    tp(50, 7);
    wait_f(60);
    snap("pattern_menu");
    tp(50, 7);
    wait_f(20);
    tp(DK(2));
    wait_f(40);
    static const int nx[4] = { 0, 3, 6, 9 }, ny[4] = { 4, 2, 5, 3 };
    for (int i = 0; i < 4; i++) {
        tp(24 + 14 * nx[i] + 3, 26 + 8 * ny[i] + 3);
        wait_f(14);
    }
    wait_f(40);
    snap("piano");
    tp(DK(0));
    wait_f(70);
    snap("playlist");
    tp(DK(4));
    wait_f(50);
    tp(2 + 1 * 28 + 10, 60);
    wait_f(50);
    snap("mixer");
    tp(SWAP, 182);
    wait_f(70);
    snap("mixer_tweak");
    tp(SWAP, 182);
    wait_f(10);
    tp(DK(3));
    wait_f(60);
    snap("pads");
    tp(1 * 38 + 20, 7);
    wait_f(30);
    tp(30, 154);
    wait_f(30);
    tp(96, 154);
    wait_f(30);
    snap("chords");
    tp(2 * 38 + 20, 7);
    wait_f(10);
    {
        static const int p[] = { 200, 60, 120, 110, 60, 80, 128, 140 };
        path(p, 4, 20);
    }
    snap("xy");
    wait_f(20);
    tp(DK(5));
    wait_f(60);
    snap("browser");
    key(KEY_A);
    wait_f(50);
    snap("kit_folder");
    tp(160, 17 + 10 * 14 + 7);
    wait_f(60);
    snap("kit_loaded");
    tp(DK(1));
    wait_f(60);
    key(KEY_L | KEY_SELECT);
    wait_f(60);
    snap("file");
    tp(18 + 1 * 54 + 20, 7);
    wait_f(60);
    snap("look");
    tp(18 + 2 * 54 + 20, 7);
    wait_f(60);
    snap("settings");
    tp(18 + 3 * 54 + 20, 7);
    wait_f(70);
    snap("help");
    key(KEY_B);
    wait_f(30);
    key(KEY_START);
    wait_f(20);
}

static void scene_syrumwifi(void)
{
    tp(DK(1));
    wait_f(10);
    vstart();
    wait_f(30);
    tp(80, 156);
    wait_f(40);
    tp(100, 155);
    wait_f(60);
    snap("syrum");
    for (int i = 0; i < 5; i++) {
        key(KEY_R);
        wait_f(45);
    }
    key(KEY_R);
    wait_f(20);
    for (int k = 0; k < 3; k++) {
        hold_at(60 + k * 40, 170, 40);
        wait_f(10);
    }
    snap("syrum_keys");
    key(KEY_Y);
    wait_f(30);
    for (int st = 0; st < 16; st += 4) tp(105 + st * 9 + 4, 144);
    key(KEY_START);
    wait_f(150);
    snap("syrum_in_beat");
    key(KEY_START);
    key(KEY_L | KEY_SELECT);
    wait_f(20);
    tp(100, 24);
    wait_f(150);
    snap("wifi_qr");
    tp(128, 162);
    wait_f(30);
}

static void scene_syrrec(void)
{
    tp(DK(1));
    wait_f(10);
    vstart();
    tp(80, 156);
    wait_f(30);
    tp(100, 155);
    wait_f(40);
    key(KEY_Y);
    wait_f(20);
    for (int st = 0; st < 16; st += 2) tp(105 + st * 9 + 4, 134);
    hold_at(75, 134, 32);
    wait_f(10);
    tp(80, 71);
    wait_f(30);
    snap("plugin_window");
    tp(205, 46);
    wait_f(40);
    snap("editor");
    tp(117, 15);
    wait_f(20);
    snap("filter_page");
    press(T, KEY_R);
    press(T + 1, KEY_R | KEY_START);
    T += 4;
    wait_f(60);
    snap("rec_on");
    {
        static const int p[] = { 32, 75, 32, 30, 32, 110, 32, 60 };
        path(p, 4, 30);
    }
    wait_f(20);
    snap("cut_recorded");
    tp(202, 15);
    wait_f(20);
    {
        static const int p[] = { 75, 75, 75, 35, 75, 100 };
        path(p, 3, 30);
    }
    wait_f(30);
    snap("fx_recorded");
    wait_f(200);
    key(KEY_Y);
    wait_f(20);
    key(KEY_START);
    wait_f(10);
    tp(DK(0));
    wait_f(30);
    snap("lanes");
    key(KEY_START);
    wait_f(240);
    snap("playback");
    key(KEY_START);
}

static void scene_bigbeat(void)
{
    sim_live_export = 1;
    tp(8, 8);
    tp(44, 7);
    tp(136, 159);
    wait_f(6);
    tp(100, 34 + 2 * 14 + 7);
    tp(200, 159);
    wait_f(40);
    vstart();
    snap("empty");
    tp(DK(5));
    wait_f(30);
    key(KEY_A);
    wait_f(40);
    snap("kit_folder");
    tp(128, 17 + 10 * 14 + 7);
    wait_f(40);
    tp(DK(1));
    wait_f(30);
    snap("kit_in_rack");
    steps(8, 0, "x.....x...x.....");
    steps(8, 1, "....x.......x...");
    key(KEY_START);
    wait_f(30);
    steps(8, 2, "x.x.x.x.x.r.x.xr");
    steps(8, 4, "...x......x..x..");
    steps(8, 5, "x.....x...x.....");
    steps(8, 6, "......x.......x.");
    wait_f(60);
    snap("drums");
    drg(168, 7, 196, 7, 30);
    wait_f(90);
    snap("swing");
    drg(75, 150, 75, 110, 20);
    wait_f(20);
    snap("scrolled");
    tp(80, 161);
    wait_f(30);
    snap("add_menu");
    tp(100, 151);
    wait_f(60);
    snap("syrum");
    key(KEY_Y);
    wait_f(30);
    tp(DK(2));
    wait_f(30);
    {
        static const int cx[4] = { 0, 4, 8, 12 }, cy[4][3] = { { 5, 7, 9 }, { 6, 8, 10 }, { 4, 6, 8 }, { 7, 9, 11 } };
        for (int i = 0; i < 4; i++)
            for (int k = 0; k < 3; k++) {
                tp(24 + 14 * cx[i] + 3, 26 + 8 * cy[i][k] + 3);
                wait_f(6);
            }
    }
    wait_f(120);
    snap("chords");
    tp(DK(1));
    wait_f(30);
    snap("rack9");
    tp(75, 142);
    wait_f(10);
    tp(DK(5));
    wait_f(20);
    tp(184, 7);
    wait_f(20);
    snap("samples");
    tp(60, 20);
    wait_f(30);
    tp(60, 20);
    wait_f(40);
    snap("loop_loaded");
    tp(DK(1));
    wait_f(20);
    hold_at(75, 142, 32);
    wait_f(10);
    snap("loop_menu");
    tp(80, 137);
    wait_f(40);
    tp(144, 25);
    wait_f(40);
    snap("chop_hits");
    tp(60, 159);
    wait_f(40);
    snap("sliced");
    tp(DK(0));
    wait_f(20);
    tp(42 + 5, 27 + 18 + 5);
    wait_f(6);
    tp(42 + 19 * 4 + 5, 27 + 18 + 5);
    wait_f(20);
    snap("loop_placed");
    tp(DK(1));
    wait_f(10);
    tp(50, 7);
    wait_f(20);
    snap("pat_menu");
    tp(60, 21);
    wait_f(20);
    tp(DK(0));
    wait_f(20);
    for (int b = 0; b < 4; b++) {
        tp(42 + 19 * b + 5, 32);
        wait_f(6);
    }
    tp(DK(1));
    wait_f(10);
    tp(50, 7);
    wait_f(20);
    tp(80, 63);
    wait_f(30);
    snap("beat2");
    steps(8, 2, "............rrrr");
    steps(8, 4, "x.....x...x.....");
    steps(8, 1, ".x.x.x.x.x.x.x.x");
    wait_f(30);
    snap("beat2_edited");
    tp(DK(0));
    wait_f(20);
    for (int b = 4; b < 8; b++) {
        tp(42 + 19 * b + 5, 32);
        wait_f(6);
    }
    wait_f(20);
    snap("arranged");
    tp(113, 8);
    tp(42 + 19 * 6 + 2, 50);
    wait_f(30);
    snap("cut");
    tp(68, 8);
    tp(42 + 19 * 7 + 5, 50);
    wait_f(20);
    tp(42 + 19 * 8 + 5, 50);
    wait_f(30);
    snap("cut_copied");
    tp(DK(1));
    wait_f(10);
    drg(75, 150, 75, 100, 20);
    wait_f(20);
    snap("rack_bottom");
    tp(80, 161);
    wait_f(30);
    tp(100, 165);
    wait_f(30);
    snap("mic");
    tp(128, 96);
    wait_f(360);
    tp(128, 96);
    wait_f(30);
    tp(90, 122);
    wait_f(20);
    snap("take");
    tp(212, 122);
    wait_f(40);
    snap("take_saved");
    tp(105 + 0 * 9 + 4, 161);
    tp(105 + 8 * 9 + 4, 161);
    wait_f(20);
    hold_at(75, 142, 32);
    wait_f(10);
    tp(80, 67);
    wait_f(30);
    tp(205, 46);
    wait_f(40);
    tp(117, 15);
    wait_f(20);
    press(T, KEY_R);
    press(T + 1, KEY_R | KEY_START);
    T += 4;
    wait_f(30);
    snap("syrum_rec");
    {
        static const int p[] = { 32, 80, 32, 120, 32, 120, 32, 95, 32, 70, 32, 45, 32, 35 };
        path(p, 7, 90);
    }
    snap("cut_sweep");
    tp(202, 15);
    wait_f(20);
    tp(30, 29);
    wait_f(10);
    {
        static const int p[] = { 75, 80, 75, 55, 75, 40, 75, 70, 75, 95 };
        path(p, 5, 70);
    }
    snap("drive_sweep");
    wait_f(300);
    key(KEY_Y);
    wait_f(20);
    key(KEY_START);
    wait_f(10);
    tp(DK(0));
    wait_f(30);
    snap("lanes");
    drg(42 + 19 * 8 + 2, 130, 42 + 19 * 10 - 2, 104, 40);
    wait_f(20);
    snap("drawn");
    tp(DK(4));
    wait_f(20);
    tp(2 + 1 * 28 + 10, 60);
    wait_f(10);
    tp(236, 182);
    wait_f(20);
    tp(234, 27);
    wait_f(10);
    {
        static const int p[] = { 25, 140, 25, 120, 25, 140, 25, 100, 25, 140 };
        path(p, 5, 90);
    }
    tp(234, 27);
    key(KEY_START);
    tp(236, 182);
    wait_f(20);
    snap("mixer_rec");
    tp(DK(0));
    wait_f(20);
    snap("all_lanes");
    key(KEY_START);
    wait_f(900);
    snap("song_mid");
    press(T, KEY_LID);
    T += 4;
    wait_f(30);
    snap("lid");
    key(KEY_START);
    wait_f(900);
    snap("song_end");
    key(KEY_START);
    wait_f(10);
    key(KEY_L | KEY_X);
    wait_f(30);
    snap("export_menu");
    tp(128, 68);
    wait_f(400);
    snap("exported");
    key(KEY_B);
    wait_f(10);
    key(KEY_L | KEY_START);
    wait_f(60);
    snap("saved");
}

static void scene_c_moved(void)
{
    wait_f(30);
    open_menu_tab(0);
    wait_f(10);
    tp(60, 40);
    wait_f(4);
    tp(60, 40);
    wait_f(60);
    snap("moved_rack");
    key(KEY_START);
    wait_f(240);
    snap("moved_playing");
    key(KEY_START);
    wait_f(10);
}

static void scene_c_odd(void)
{
    scene_bigbeat();
    tp(DK(1));
    wait_f(20);
    snap("odd_rack");
    hold_at(75, 142, 32);
    wait_f(10);
    snap("odd_menu");
    tp(80, 137);
    wait_f(30);
    snap("odd_chop_syrum");
    key(KEY_B);
    wait_f(20);
    tp(DK(1));
    wait_f(10);
    hold_at(75, 142, 32);
    tp(80, 95);
    wait_f(30);
    snap("odd_dup_syrum");
    hold_at(75, 142, 32);
    tp(80, 109);
    wait_f(200);
    snap("odd_render");
    hold_at(75, 142, 32);
    wait_f(10);
    snap("odd_menu_after_render");
    tp(80, 109);
    wait_f(60);
    snap("odd_unrendered");
    tp(DK(1));
    hold_at(75, 142, 32);
    tp(80, 165);
    wait_f(30);
    snap("odd_deleted");
    tp(DK(0));
    wait_f(30);
    snap("odd_lanes_after_delete");
    key(KEY_START);
    wait_f(200);
    snap("odd_playing");
    key(KEY_START);
}

static void scene(const char *name)
{
    T = O + 10;
    if (!strcmp(name, "swing")) scene_swing();
    else if (!strcmp(name, "auto")) scene_auto();
    else if (!strcmp(name, "chop")) scene_chop();
    else if (!strcmp(name, "rec")) scene_rec();
    else if (!strcmp(name, "export")) scene_export();
    else if (!strcmp(name, "cook")) scene_cook();
    else if (!strcmp(name, "dbg")) scene_dbg();
    else if (!strcmp(name, "fz_chop")) scene_fz_chop();
    else if (!strcmp(name, "fz_rec")) scene_fz_rec();
    else if (!strcmp(name, "fz_lane")) scene_fz_lane();
    else if (!strcmp(name, "lid")) scene_lid();
    else if (!strcmp(name, "kits")) scene_kits();
    else if (!strcmp(name, "cutcopy")) scene_cutcopy();
    else if (!strcmp(name, "c_dupundo")) scene_c_dupundo();
    else if (!strcmp(name, "c_loud")) scene_c_loud();
    else if (!strcmp(name, "c_themes")) scene_c_themes();
    else if (!strcmp(name, "c_autolid")) scene_c_autolid();
    else if (!strcmp(name, "c_reclid")) scene_c_reclid();
    else if (!strcmp(name, "c_fresh")) scene_c_fresh();
    else if (!strcmp(name, "menus")) scene_menus();
    else if (!strcmp(name, "syrrec")) scene_syrrec();
    else if (!strcmp(name, "bigbeat")) scene_bigbeat();
    else if (!strcmp(name, "c_odd")) scene_c_odd();
    else if (!strcmp(name, "c_moved")) scene_c_moved();
    else if (!strcmp(name, "syrumwifi")) scene_syrumwifi();
    stopAt = T + 2;
    if (getenv("FUZZ")) {
        s_fz = strtoull(getenv("FUZZ"), NULL, 10) * 2654435761ULL + 7;
        s_fuzzFrom = T;
        stopAt = T + (getenv("FUZZ_FRAMES") ? atol(getenv("FUZZ_FRAMES")) : 8000);
        shot(stopAt - 1, "zz_end");
    }
    if (getenv("SHOT_AT")) {
        shot(atol(getenv("SHOT_AT")), "zz_at");
        shot(atol(getenv("SHOT_AT")) + 1, "zz_at1");
        shot(atol(getenv("SHOT_AT")) + 3, "zz_at3");
        shot(atol(getenv("SHOT_AT")) + 20, "zz_at20");
    }
}
