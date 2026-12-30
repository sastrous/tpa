// Everything around the fighting: loading seal, main menu, prologue, waking, pause, saving and Dyah Kirana's memory.
// Included by main.cpp after drawForest.
#include "texts.h"

static const int NTEXT = sizeof TEXTS / sizeof TEXTS[0];
static Tex TXT[NTEXT], ART[8], ART_MENU, SHADE, SIDE;
static const char *ART_NAME[8] = {"p1352", "p1368", "p1370", "p1375", "p1376", "sleep", "memory", "sea"};

static int textId(const char *name) {
    for (int i = 0; i < NTEXT; i++)
        if (!strcmp(TEXTS[i].name, name)) return i;
    SDL_Log("no text %s", name);
    exit(1);
}
// centred on cx with its top at y; "shown" is how much has been typed out so far
static void text(const char *name, float cx, float y, float a = 1, float shown = 1) {
    int i = textId(name);
    const Tex &tx = TXT[i];
    const TextInfo &m = TEXTS[i];
    SDL_SetTextureAlphaMod(tx.t, (Uint8)(clampf(a, 0, 1) * 255));
    float x = std::floor(cx - tx.w / 2.f);
    if (shown >= 1) { put(tx, x, y); return; }
    float total = 0;
    for (int l = 0; l < m.lines; l++) total += m.w[l];
    float left = total * clampf(shown, 0, 1);
    for (int l = 0; l < m.lines && left > 0; l++) {
        int from = std::max(0, (tx.w - m.w[l]) / 2 - 8), take = (int)std::min(left, (float)m.w[l]) + 8;
        int top = l ? 8 + l * m.lh : 0, bottom = l == m.lines - 1 ? tx.h : 8 + (l + 1) * m.lh;
        SDL_Rect s{from, top, std::min(take, tx.w - from), bottom - top};
        SDL_FRect d{x + s.x, y + s.y, (float)s.w, (float)s.h};
        SDL_RenderCopyF(R, tx.t, &s, &d);
        left -= m.w[l];
    }
}
static int textWidth(const char *name) { return TXT[textId(name)].w; }

// a soft light given in screen pixels
static void lightPxl(float x, float y, float rx, float ry, Color c, float a, SDL_BlendMode mode = SDL_BLENDMODE_ADD) {
    glow(x / S, y / S, rx / S, ry / S, c, a, mode);
}
static void shadeRect(int x, int y, int w, int h, Uint8 r, Uint8 g, Uint8 b, float a) {
    SDL_SetRenderDrawColor(R, r, g, b, (Uint8)(clampf(a, 0, 1) * 255));
    SDL_Rect q{x, y, w, h};
    SDL_RenderFillRect(R, &q);
}
static float frac(float v) { return v - std::floor(v); }

/* ---------- loading: seven knots light up as the files arrive ---------- */
static void drawSeal(float p) {
    SDL_SetRenderDrawColor(R, 5, 6, 10, 255);
    SDL_RenderClear(R);
    const float cx = SW / 2.f, cy = 230;
    const float node[7][2] = {{0, -100}, {86, -50}, {86, 50}, {0, 100}, {-86, 50}, {-86, -50}, {0, 0}};
    const int edge[][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 0}, {0, 3}, {5, 2}, {1, 4}};
    SDL_SetRenderDrawColor(R, 143, 108, 62, 255);
    for (auto &e : edge) SDL_RenderDrawLineF(R, cx + node[e[0]][0], cy + node[e[0]][1], cx + node[e[1]][0], cy + node[e[1]][1]);
    SDL_FPoint ring[49];
    for (int i = 0; i <= 48; i++) ring[i] = {cx + std::cos(i * .1308997f) * 128, cy + std::sin(i * .1308997f) * 128};
    SDL_RenderDrawLinesF(R, ring, 49);
    int lit = (int)(p * 7 + .5f);
    for (int i = 0; i < 7; i++) {
        if (i < lit) lightPxl(cx + node[i][0], cy + node[i][1], 34, 34, TEAL, .8f);
        diamond(cx + node[i][0], cy + node[i][1], 12, i < lit ? Color{150, 226, 214} : Color{46, 40, 52});
    }
    text("k_loading", SW / 2.f, 400);
    SDL_RenderPresent(R);
}

/* ---------- screens ---------- */
enum Screen { SC_MENU, SC_STORY, SC_WAKE, SC_PLAY, SC_PANEL };
enum Panel { PN_PAUSE, PN_HOW, PN_SET };
struct Btn { bool up = false, down = false, ok = false, back = false, start = false, tri = false, square = false; };
static const float DARKNESS[3] = {.96f, .91f, .78f};

static struct Game {
    Screen sc = SC_MENU, back = SC_MENU;
    Panel panel = PN_PAUSE;
    int sel = 0, card = 0, wi = 0, dark = 1;
    bool memoryStory = false, memSeen = false, hasSave = false, quit = false;
    float cardT = 0, wt = 0, banner = 0, clock = 0;
    const char *bannerText = "area";
    long savedAs = -1;
} G;

/* ---------- saving ---------- */
static std::string saveDir;
static bool writeFile(const char *name, const char *data) {
    if (saveDir.empty()) return false;
    SDL_RWops *f = SDL_RWFromFile((saveDir + name).c_str(), "wb");
    if (!f) return false;
    size_t n = strlen(data);
    bool ok = SDL_RWwrite(f, data, 1, n) == n;
    return SDL_RWclose(f) == 0 && ok;
}
static std::string readFile(const char *name) {
    char buf[128] = {0};
    SDL_RWops *f = saveDir.empty() ? nullptr : SDL_RWFromFile((saveDir + name).c_str(), "rb");
    if (f) { SDL_RWread(f, buf, 1, sizeof buf - 1); SDL_RWclose(f); }
    return buf;
}
// changes whenever something worth keeping has happened
static long progress() {
    long beaten = (long)std::count_if(foes.begin(), foes.end(), [](const Foe &q) { return q.st == DEAD; });
    return beaten + 10 * BS.knots + 100 * BS.done + 1000 * (P.x > 2900) + 10000 * G.memSeen;
}
static void save() {
    if (P.die > 0) return;
    char s[96];
    snprintf(s, sizeof s, "TPA1 %d %d %d %d\n", (int)P.x, BS.knots, (int)BS.done, (int)G.memSeen);
    if (writeFile("save.txt", s)) { G.hasSave = true; G.savedAs = progress(); }
}
static bool readSave(int &x, int &knots, int &done, int &mem) {
    return sscanf(readFile("save.txt").c_str(), "TPA1 %d %d %d %d", &x, &knots, &done, &mem) == 4;
}
static void initSave() {
    char *p = SDL_GetPrefPath("", "tanah-para-arwah");   // ux0:/data/tanah-para-arwah/ on the Vita
    if (p) { saveDir = p; SDL_free(p); }
    int d = atoi(readFile("dark.txt").c_str()), a, b, c, e;
    if (d >= 1 && d <= 3) G.dark = d - 1;
    DARK = DARKNESS[G.dark];
    G.hasSave = readSave(a, b, c, e);
}

/* ---------- moving between screens ---------- */
static void freshWorld(float &cam) {
    P = Hero(); BS = Boss(); dust.clear(); reviveAll();
    for (bool &h : hinted) h = false;
    G.memSeen = false; G.banner = 0; msgT = 0; forced = nullptr; litK = 1;
    cam = clampf(P.x - VW / 2, 0, FOW - VW);
}
static void enterPlay() {
    G.sc = SC_PLAY; forced = nullptr; litK = 1;
    G.bannerText = "area"; G.banner = 3.5f;
}
static void continueGame(float &cam) {
    int x, knots, done, mem;
    if (!readSave(x, knots, done, mem)) return;
    freshWorld(cam);
    P.x = clampf((float)x, 60, FOW - 60);
    BS.knots = done ? 0 : std::max(1, std::min(3, knots));
    if (done) { BS.done = true; BS.st = B_FREE; }
    G.memSeen = mem != 0;
    cam = clampf(P.x - VW / 2, 0, FOW - VW);
    G.savedAs = progress();
    enterPlay();
}
static void startStory(bool memory) { G.sc = SC_STORY; G.memoryStory = memory; G.card = 0; G.cardT = 0; msgT = 0; }
static void startWake(float &cam) {
    freshWorld(cam);
    G.sc = SC_WAKE; G.wi = 0; G.wt = 0; forced = &F_WAKE[0]; litK = .45f;
}
static void beginPlay() { enterPlay(); say(7, 6); save(); }
static void endStory(float &cam) {
    if (!G.memoryStory) { startWake(cam); return; }
    G.memSeen = true; enterPlay(); G.bannerText = "cleared"; G.banner = 6; save();
}
static void toMenu() { G.sc = SC_MENU; G.sel = 0; forced = nullptr; litK = 1; msgT = 0; }
static void openPanel(Panel p) {
    if (G.sc != SC_PANEL) G.back = G.sc;
    G.sc = SC_PANEL; G.panel = p; G.sel = p == PN_SET ? G.dark : 0;
}

static std::vector<const char *> items() {
    if (G.sc == SC_MENU) {
        if (G.hasSave) return {"mi_cont", "mi_new", "mi_how", "mi_set"};
        return {"mi_new", "mi_how", "mi_set"};
    }
    if (G.panel == PN_PAUSE) return {"mi_cont", "mi_how", "mi_set", "mi_main"};
    if (G.panel == PN_HOW) return {"mi_back"};
    return {"mi_dark0", "mi_dark1", "mi_dark2", "mi_back"};
}
static void leavePanel() {
    if (G.back == SC_PLAY && G.panel != PN_PAUSE) { G.panel = PN_PAUSE; G.sel = 0; return; }
    if (G.back == SC_PLAY) G.sc = SC_PLAY;
    else toMenu();
}
static void choose(const char *id, float &cam) {
    if (!strcmp(id, "mi_cont")) { if (G.sc == SC_MENU) continueGame(cam); else G.sc = SC_PLAY; }
    else if (!strcmp(id, "mi_new")) { freshWorld(cam); startStory(false); }
    else if (!strcmp(id, "mi_how")) openPanel(PN_HOW);
    else if (!strcmp(id, "mi_set")) openPanel(PN_SET);
    else if (!strcmp(id, "mi_main")) { save(); toMenu(); }
    else if (!strcmp(id, "mi_back")) leavePanel();
    else {   // a darkness setting
        G.dark = id[7] - '0'; DARK = DARKNESS[G.dark];
        char s[8]; snprintf(s, sizeof s, "%d", G.dark + 1); writeFile("dark.txt", s);
    }
}
static bool nearMemory() { return BS.done && P.on && P.die <= 0 && std::fabs(P.x - MEMX) < 170; }

// one 60th of a second of whatever is on screen
static void step(const Pad &k, const Btn &b, float &cam, float &t) {
    const float sec = 1.f / 60;
    G.clock += sec;
    if (G.sc == SC_MENU || G.sc == SC_PANEL) {
        std::vector<const char *> list = items();
        int n = (int)list.size();
        if (b.up) G.sel = (G.sel + n - 1) % n;
        if (b.down) G.sel = (G.sel + 1) % n;
        G.sel = std::min(G.sel, n - 1);
        if (b.ok) choose(list[G.sel], cam);
        else if (G.sc == SC_PANEL && b.back) leavePanel();
        else if (G.sc == SC_PANEL && b.start && G.back == SC_PLAY) G.sc = SC_PLAY;
    } else if (G.sc == SC_STORY) {
        t += sec; G.cardT += sec;
        int count = G.memoryStory ? 4 : 6, len = G.memoryStory ? LEN_MEM[G.card] : LEN_CARD[G.card];
        if (b.start) endStory(cam);
        else if (b.ok) {
            if (G.cardT * 42 < len) G.cardT = 99;
            else if (G.card + 1 < count) { G.card++; G.cardT = 0; }
            else endStory(cam);
        }
    } else if (G.sc == SC_WAKE) {
        t += sec; G.wt += sec;
        if (G.wi < 3) forced = &F_WAKE[G.wi == 0 ? (G.wt < 3 ? 0 : 1) : G.wi == 1 ? 1 : G.wt < 2.2f ? 2 : 3];
        litK += ((G.wi ? 1.1f : .85f) - litK) * std::min(1.f, sec * .7f);
        bool next = false;
        if (b.start) { beginPlay(); return; }
        if (G.wi < 3) {
            if (b.ok) { if (G.wt * 40 < LEN_WAKE[G.wi]) G.wt = 99; else next = true; }
            if (G.wt > LEN_WAKE[G.wi] / 40.f + 4.5f && G.wt < 99) next = true;
            if (G.wt >= 99 && G.wt > 104) next = true;
            if (next) { G.wi++; G.wt = 0; if (G.wi == 3) forced = nullptr; }
        } else if (b.ok || G.wt > 3.2f) beginPlay();
    } else {
        if (b.start) { save(); openPanel(PN_PAUSE); return; }
        if (b.tri && nearMemory()) { save(); startStory(true); return; }
        t += sec;
        bool wasRising = P.rise > 0;
        update(k, cam, t);
        G.banner = std::max(0.f, G.banner - sec);
        if ((!wasRising && P.rise > 0) || (progress() != G.savedAs && P.die <= 0)) save();
    }
}

/* ---------- what is drawn over the game ---------- */
static void drawHud(float cam) {
    for (int i = 0; i < 5; i++) put(i < P.hp ? HP1 : HP0, 16 + i * 27.f, 14);
    const char *goal = !BS.done ? "goal0" : !G.memSeen ? "goal1" : "goal2";
    text(goal, 4 + textWidth(goal) / 2.f, 42, .85f);
    if (G.banner > 0) text(G.bannerText, SW / 2.f, 92, std::min(1.f, G.banner * 1.5f));
    if (nearMemory()) text("k_examine", (MEMX - cam) * S, 270, 1);
    if (msgT > 0 && msgId >= 0) {
        SDL_SetTextureAlphaMod(MSG[msgId].t, (Uint8)(clampf(msgT * 2, 0, 1) * 255));
        put(MSG[msgId], (SW - MSG[msgId].w) / 2.f, SH - 70.f);
    }
}

static void embers(float m, float a) {
    for (int i = 0; i < 40; i++) {
        float u = frac(i * .6180339f), v = frac(i * .7548776f), s = .5f + frac(i * .3819f);
        float f = frac(v + m * .045f * s), al = std::sin(3.14159f * f) * a;
        float x = u * SW + std::sin(m * s + u * 40) * 26 + f * 40, y = SH * (1.05f - f * 1.15f);
        float r = .6f + s * s * 1.5f, fl = .65f + .35f * std::sin(m * 6 * s + u * 90);
        lightPxl(x, y, r * 7, r * 7, OCHRE, al * fl * .6f);
        lightPxl(x, y, r * 2, r * 3, Color{255, 180, 100}, al * fl);
    }
}
static float flick(float m, int i) { return 1 + std::sin(m * 9 + i * 2) * .12f + std::sin(m * 15.3f + i) * .08f; }

// where a painting sits on screen: a point of the original art (u, v) is drawn at (x + u*s, y + v*s)
struct Place {
    float x, y, s;
    void lit(float u, float v, float r, Color c, float a) const { if (a > 0) lightPxl(x + u * s, y + v * s, r * s, r * s, c, a); }
    void dark(float u, float v, float r, float a) const { if (a > 0) lightPxl(x + u * s, y + v * s, r * s, r * s, BLACK, a, SDL_BLENDMODE_BLEND); }
};

static void paintLights(int art, const Place &T, float m, float c) {
    auto turn = [c](int i) { return clampf((c - .6f - i * .42f) * 1.5f, 0, 1); };
    auto fire = [&](float u, float v, float r, float a, int i) { T.lit(u, v, r * flick(m, i), OCHRE, a * flick(m, i)); };
    if (art == 0) {
        T.lit(1401, 117, 170, IVORY, .22f + std::sin(m * .8f) * .04f);
        const float f[4][2] = {{316, 567}, {748, 668}, {1046, 760}, {1185, 750}};
        for (int i = 0; i < 4; i++) fire(f[i][0], f[i][1], 62, .5f, i);
        SDL_SetTextureAlphaMod(FOG.t, 56);
        put(FOG, T.x + (-200 - std::fmod(m * 14, 260.f)) * T.s, T.y + 250 * T.s, 2200 * T.s, 300 * T.s);
        for (int i = 0; i < 26; i++)
            T.lit(120 + (i * 311 % 1400) + std::sin(m * .5f + i) * 40, 420 + (i * 97 % 430) + std::cos(m * .7f + i * 2) * 24, 12, OCHRE, .35f + .35f * std::sin(m * 2 + i * 1.7f));
    } else if (art == 1) {
        T.lit(848, 300, 270, TEAL, .3f + std::sin(m * 1.6f) * .12f);
        for (int i = 0; i < 34; i++) {
            float f = frac(m * .09f + i * .618f);
            T.lit(690 + (i * 173 % 340) + std::sin(m + i) * 18, 520 - f * 360, 9, TEAL, std::sin(3.14159f * f) * .8f);
        }
    } else if (art == 2) {
        fire(150, 480, 330, .34f, 1);
        for (int i = 0; i < 30; i++) {
            float f = frac(m * (.2f + (i % 4) * .05f) + i * .618f);
            T.lit(70 + (i * 71 % 290) + std::sin(m * 2 + i) * 20 * f, 540 - f * 330, 8, OCHRE, (1 - f) * .9f);
        }
    } else if (art == 3) {   // the seven knots wake one after another, each sending light into the temple
        const float f[3][2] = {{840, 480}, {206, 608}, {1238, 643}};
        for (int i = 0; i < 3; i++) fire(f[i][0], f[i][1], 80, .42f, i);
        const float knot[7][2] = {{299, 305}, {458, 218}, {637, 150}, {837, 95}, {1035, 150}, {1215, 218}, {1376, 305}};
        for (int i = 0; i < 7; i++) {
            float a = turn(i), x = knot[i][0], y = knot[i][1];
            T.dark(x, y, 105, (1 - a) * .92f);
            if (a <= 0) continue;
            T.lit(x, y, 125, TEAL, a * (.3f + std::sin(m * 2 + i) * .12f));
            float q = frac(m * .3f + i * .19f), u = 1 - q, cx = (x + 838) / 2, cy = (y + 262) / 2 + 90;
            T.lit(u * u * x + 2 * u * q * cx + q * q * 838, u * u * (y + 70) + 2 * u * q * cy + q * q * 262, 20, TEAL, a * std::sin(3.14159f * q));
        }
        T.lit(838, 262, 120, TEAL, .35f * turn(7));
    } else if (art == 4) {
        float bolt = std::pow(std::max(0.f, std::sin(m * 1.9f) * std::sin(m * 5.3f)), 6.f);
        T.lit(850, 130, 620, VIOLET, .22f + bolt * .6f);
        const float f[5][2] = {{300, 520}, {1340, 690}, {180, 720}, {1500, 420}, {640, 790}};
        for (int i = 0; i < 5; i++) fire(f[i][0], f[i][1], 120, .3f, i);
    } else if (art == 5) {
        const float knot[7][2] = {{1074, 72}, {1248, 141}, {1289, 316}, {1204, 500}, {933, 520}, {871, 354}, {913, 184}};
        for (int i = 0; i < 7; i++) {
            float a = turn(i);
            T.dark(knot[i][0], knot[i][1], 80, (1 - a) * .9f);
            T.lit(knot[i][0], knot[i][1], 100, TEAL, a * (.34f + std::sin(m * 1.7f + i) * .14f));
        }
        T.lit(1070, 330, 330, TEAL, .12f + std::sin(m * .9f) * .06f);
        T.lit(870, 660, 190, TEAL, .2f + std::sin(m * 1.3f) * .08f);
        for (int i = 0; i < 30; i++) {   // leaves keep falling while the years pass outside
            float f = frac(m * (.05f + (i % 5) * .012f) + i * .618f);
            diamond(T.x + (360 + (i * 173 % 1100) + std::sin(m * .7f + i) * 34) * T.s, T.y + f * 780 * T.s, 2.5f + (i % 3), Color{110, 120, 78});
        }
    } else if (art == 6) {
        T.lit(732, 118, 150, TEAL, .3f + std::sin(m * 1.6f) * .12f);
        T.lit(965, 230, 190, TEAL, .16f + std::sin(m * 1.1f) * .07f);
        T.lit(1357, 180, 44, TEAL, .45f + std::sin(m * 2.3f) * .18f);
        T.lit(1546, 142, 44, TEAL, .45f + std::sin(m * 2.3f + 2) * .18f);
        for (int i = 0; i < 24; i++) {
            float f = frac(m * .1f + i * .618f);
            T.lit(975 + (i * 97 % 150 - 75) * (1 - f * .4f) + std::sin(m + i) * 10, 420 - f * 330, 7, TEAL, std::sin(3.14159f * f) * .8f);
        }
    } else {
        T.lit(1213, 108, 120, TEAL, .26f + std::sin(m * 1.4f) * .1f);
        SDL_SetRenderDrawBlendMode(R, SDL_BLENDMODE_ADD);
        for (int i = 0; i < 3; i++) {
            float f = frac(m * .28f + i / 3.f), r = (50 + f * 95) * T.s;
            SDL_SetRenderDrawColor(R, 150, 226, 214, (Uint8)((1 - f) * 90));
            SDL_FPoint p[41];
            for (int j = 0; j <= 40; j++) p[j] = {T.x + 1213 * T.s + std::cos(j * .15708f) * r, T.y + 108 * T.s + std::sin(j * .15708f) * r};
            SDL_RenderDrawLinesF(R, p, 41);
        }
        SDL_SetRenderDrawBlendMode(R, SDL_BLENDMODE_BLEND);
        for (int i = 0; i < 16; i++) T.lit(1080 + (i * 61 % 270), 300 + (i * 37 % 110), 6, TEAL, std::max(0.f, std::sin(m * 1.7f + i * 2.1f)) * .6f);
    }
}

static void drawStory() {
    const float m = G.clock, c = G.cardT;
    const int art = G.memoryStory ? ART_OF_MEMORY[G.card] : G.card;
    SDL_SetRenderDrawColor(R, 6, 8, 15, 255);
    SDL_RenderClear(R);
    lightPxl(SW / 2.f, SH * .34f, 700, 500, art == 4 ? Color{51, 20, 32} : Color{20, 27, 46}, 1);
    const float lift[6] = {0, .125f, .095f, .035f, .1f, .035f};
    float zoom = 1.015f + std::min(c, 24.f) * .0028f, ih = art == 6 ? 470.f : art == 7 ? 467.f : 941.f;
    Place T;
    if (art >= 6) { T.s = std::min(SW / 1672.f, SH * .66f / ih) * zoom; T.x = (SW - 1672 * T.s) / 2; T.y = SH * .38f - ih * T.s / 2; }
    else { T.s = std::max(SW / 1672.f, SH / 941.f) * zoom; T.x = (SW - 1672 * T.s) / 2; T.y = (SH - 941 * T.s) / 2 - lift[art] * SH; }
    if (art == 4) { T.x += std::sin(m * 31) * 1.6f; T.y += std::sin(m * 27) * 1.2f; }
    SDL_SetTextureAlphaMod(ART[art].t, (Uint8)(clampf(c / 1.1f, 0, 1) * 255));
    put(ART[art], T.x, T.y, 1672 * T.s, ih * T.s);
    paintLights(art, T, m, c);
    put(SHADE, 0, SH * .54f, SW, SH * .46f + 1);
    embers(m, art == 4 ? 1.f : .35f);

    char when[24], body[24];
    snprintf(when, sizeof when, G.memoryStory ? "mwhen%d" : "when%d", G.card);
    snprintf(body, sizeof body, G.memoryStory ? "mem%d" : "card%d", G.card);
    int len = G.memoryStory ? LEN_MEM[G.card] : LEN_CARD[G.card], lines = TEXTS[textId(body)].lines;
    float y = SH - 36.f - TXT[textId(body)].h;
    if (lines < 3) y -= 10;
    text(when, SW / 2.f, y - 40, clampf(c * 1.5f, 0, 1));
    text(body, SW / 2.f, y, 1, c * 42 / len);
    int count = G.memoryStory ? 4 : 6;
    for (int i = 0; i < count; i++) diamond(SW / 2.f + (i - (count - 1) / 2.f) * 22, SH - 16, 5, i <= G.card ? Color{206, 164, 96} : Color{62, 54, 46});
    text("k_story", SW - 6 - textWidth("k_story") / 2.f, 6, .7f);
}

static void drawMenu() {
    const float m = G.clock;
    SDL_SetRenderDrawColor(R, 6, 7, 12, 255);
    SDL_RenderClear(R);
    Place T;
    T.s = std::max(SW / 1672.f, SH / 941.f) * 1.035f;
    T.x = (SW - 1672 * T.s) / 2 + std::sin(m * .07f) * SW * .008f;
    T.y = (SH - 941 * T.s) / 2;
    put(ART_MENU, T.x, T.y, 1672 * T.s, 941 * T.s);
    const float fires[4][2] = {{318, 548}, {800, 590}, {1412, 536}, {1632, 568}};
    for (int i = 0; i < 4; i++) T.lit(fires[i][0], fires[i][1], 85 * flick(m, i), OCHRE, .36f * flick(m, i));
    SDL_SetTextureAlphaMod(FOG.t, 76);
    put(FOG, T.x + (-300 + std::fmod(m * 11, 300.f)) * T.s, T.y + 520 * T.s, 2300 * T.s, 260 * T.s);
    put(SIDE, 0, 0, 600, SH);
    float hx = SW * .8f, hy = T.y + 704 * T.s;   // Jayaningrat waits on the ledge
    lightPxl(hx, hy - 55, 90, 90, OCHRE, .24f);
    lightPxl(hx, hy, 42, 9, BLACK, .9f, SDL_BLENDMODE_BLEND);
    frame(F_IDLE[(int)(m * 3.5f) % 4], hx, hy, 0, -1, 255);
    embers(m, 1);
}

static void drawItems(float cx, float y, float dy) {
    std::vector<const char *> list = items();
    for (int i = 0; i < (int)list.size(); i++) {
        bool on = i == G.sel;
        float iy = y + i * dy, half = textWidth(list[i]) / 2.f;
        if (on) {
            lightPxl(cx, iy + 25, half + 70, 24, Color{120, 84, 40}, .55f);
            diamond(cx - half - 8, iy + 25, 7, Color{206, 164, 96});
            diamond(cx + half + 8, iy + 25, 7, Color{206, 164, 96});
        }
        text(list[i], cx, iy, on ? 1.f : .55f);
        if (G.sc == SC_PANEL && G.panel == PN_SET && i < 3 && i == G.dark) shadeRect((int)(cx - half + 14), (int)iy + 43, (int)(half * 2 - 28), 2, 206, 164, 96, 1);
    }
}

static void drawScene(float cam, float t, int flip) {
    if (G.sc == SC_STORY) { drawStory(); return; }
    Screen under = G.sc == SC_PANEL ? G.back : G.sc;
    if (under == SC_MENU) {
        drawMenu();
        if (G.sc == SC_MENU) {
            text("title", 250, 6);
            drawItems(250, G.hasSave ? 292.f : 306.f, 46);
            text("k_menu", 250, SH - 50.f, .8f);
            return;
        }
    } else drawForest(cam, t, flip);

    if (G.sc == SC_PLAY) drawHud(cam);
    else if (G.sc == SC_WAKE) {
        if (G.wi == 0 && G.wt < 1.6f) shadeRect(0, 0, SW, SH, 0, 0, 0, 1 - G.wt / 1.6f);
        shadeRect(0, 0, SW, 46, 0, 0, 0, 1);
        shadeRect(0, SH - 92, SW, 92, 0, 0, 0, 1);
        if (G.wi < 3) {
            char name[24];
            snprintf(name, sizeof name, "wake%d", G.wi);
            text(name, SW / 2.f, SH - 92.f, 1, G.wt * 40 / LEN_WAKE[G.wi]);
        } else {
            float a = clampf(G.wt * 1.4f, 0, 1);
            shadeRect(0, 46, SW, SH - 138, 0, 0, 0, a * .45f);
            text("chapter_a", SW / 2.f, 130, a);
            text("chapter_b", SW / 2.f, 178, a);
        }
        text("k_story", SW - 6 - textWidth("k_story") / 2.f, 6, .7f);
    } else {   // a panel over the menu or the paused game
        shadeRect(0, 0, SW, SH, 2, 3, 8, .7f);
        shadeRect(200, 34, 560, 476, 9, 11, 20, .94f);
        SDL_SetRenderDrawColor(R, 143, 108, 62, 255);
        SDL_Rect outer{200, 34, 560, 476}, inner{206, 40, 548, 464};
        SDL_RenderDrawRect(R, &outer);
        SDL_RenderDrawRect(R, &inner);
        diamond(SW / 2.f, 34, 8, Color{206, 164, 96});
        text(G.panel == PN_PAUSE ? "h_pause" : G.panel == PN_HOW ? "h_how" : "h_set", SW / 2.f, 50);
        if (G.panel == PN_PAUSE) drawItems(SW / 2.f, 170, 60);
        else if (G.panel == PN_HOW) {
            text("keys_a", SW / 2.f - 6 - textWidth("keys_a") / 2.f, 140);
            text("keys_b", SW / 2.f + 6 + textWidth("keys_b") / 2.f, 140);
            drawItems(SW / 2.f, 430, 50);
        } else {
            text("darklabel", SW / 2.f, 140);
            drawItems(SW / 2.f, 204, 58);
        }
        text("k_panel", SW / 2.f, 510.f - 2, .7f);
    }
}
