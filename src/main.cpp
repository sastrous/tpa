// Tanah Para Arwah - PS Vita, stage 2: the forest, its creatures and its guardian.
// Only SDL2 is needed. Textures are pre-sized raw files, so nothing is decoded or rescaled at run time.
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#ifdef __vita__
#include <psp2/power.h>
#define ASSET_DIR "app0:assets/"
#else
#define ASSET_DIR "assets/"
#endif
#include "frames.h"
struct Color { Uint8 r, g, b; };
static const Color BLACK{0, 0, 0}, TEAL{110, 220, 205}, OCHRE{214, 170, 90}, VIOLET{170, 120, 235}, IVORY{232, 222, 190}, MIST{200, 250, 240}, DUSTC{190, 190, 165};

// The game thinks in the web version's units (1080 tall); everything is drawn at 960x544.
static const int SW = 960, SH = 544;
static const float S = 544.f / 1080.f, VW = 960.f / S, FOW = 4200.f, FLOOR = 880.f, BX = 3700.f, MEMX = 3250.f;

static SDL_Renderer *R;
struct Tex { SDL_Texture *t; int w, h; };
static size_t texBytes = 0;

static Tex load(const char *name) {
    char path[128];
    snprintf(path, sizeof path, ASSET_DIR "%s.tex", name);
    SDL_RWops *f = SDL_RWFromFile(path, "rb");
    if (!f) { SDL_Log("missing %s", path); exit(1); }
    char magic[4];
    if (SDL_RWread(f, magic, 1, 4) != 4 || memcmp(magic, "TPA1", 4)) { SDL_Log("bad %s", path); exit(1); }
    int w = SDL_ReadLE16(f), h = SDL_ReadLE16(f);
    std::vector<uint8_t> px((size_t)w * h * 4);
    if (SDL_RWread(f, px.data(), 1, px.size()) != px.size()) { SDL_Log("short %s", path); exit(1); }
    SDL_RWclose(f);
    SDL_Texture *t = SDL_CreateTexture(R, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w, h);
    if (!t) { SDL_Log("texture %s: %s", path, SDL_GetError()); exit(1); }
    SDL_UpdateTexture(t, nullptr, px.data(), w * 4);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    texBytes += px.size();
    return {t, w, h};
}

static Tex FAR_, MID, GROUND, FERNA, FERNB, GRASS, HERO, FOG, GLOW, LIGHT[2], T_MON, T_PATALA, T_BOSS, MSG[9], HP1, HP0;
static int msgId = -1;
static float msgT = 0;
static void say(int id, float sec) { msgId = id; msgT = sec; }

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
// draw a whole texture with its top left corner at screen (x, y); parts off screen cost nothing
static void put(const Tex &t, float x, float y, float w = -1, float h = -1) {
    SDL_FRect d{x, y, w < 0 ? (float)t.w : w, h < 0 ? (float)t.h : h};
    if (d.x >= SW || d.x + d.w <= 0) return;
    SDL_RenderCopyF(R, t.t, nullptr, &d);
}
// a soft round light in game units
static void glow(float x, float y, float rx, float ry, Color c, float a, SDL_BlendMode mode) {
    SDL_SetTextureBlendMode(GLOW.t, mode);
    SDL_SetTextureColorMod(GLOW.t, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(GLOW.t, (Uint8)(clampf(a, 0, 1) * 255));
    put(GLOW, (x - rx) * S, (y - ry) * S, rx * 2 * S, ry * 2 * S);
}

/* ---------- the night: a small light map worked out on the CPU, then stretched over the screen ---------- */
static const int LW = 240, LH = 136;
static float vignette[LW * LH], dark_[LW * LH], falloff[257];
static uint32_t lightPx[LW * LH];
static const float DARK = .91f;

static void initLight() {
    // same falloff as the web game's light sprite
    const float st[][2] = {{0, 1}, {.26f, .97f}, {.45f, .74f}, {.66f, .32f}, {.84f, .09f}, {1, 0}};
    for (int i = 0; i <= 256; i++) {
        float r = i / 256.f; int k = 0;
        while (k < 4 && r > st[k + 1][0]) k++;
        falloff[i] = st[k][1] + (st[k + 1][1] - st[k][1]) * (r - st[k][0]) / (st[k + 1][0] - st[k][0]);
    }
    const float cx = VW / 2, cy = 590, r0 = 340, r1 = std::max(VW * .7f, 820.f);
    for (int y = 0; y < LH; y++)
        for (int x = 0; x < LW; x++) {
            float gx = (x + .5f) * VW / LW, gy = (y + .5f) * 1080.f / LH;
            float d = std::sqrt((gx - cx) * (gx - cx) + (gy - cy) * (gy - cy));
            vignette[y * LW + x] = .5f * clampf((d - r0) / (r1 - r0), 0, 1);
        }
    for (int i = 0; i < 2; i++) {
        LIGHT[i] = {SDL_CreateTexture(R, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, LW, LH), LW, LH};
        SDL_SetTextureBlendMode(LIGHT[i].t, SDL_BLENDMODE_BLEND);
    }
}
// cut a soft hole in the darkness; game units, screen relative
static void hole(float x, float y, float rx, float ry, float a) {
    const float kx = LW / VW, ky = LH / 1080.f;
    float cx = x * kx, cy = y * ky, ax = rx * kx, ay = ry * ky;
    int x0 = std::max(0, (int)(cx - ax)), x1 = std::min(LW - 1, (int)(cx + ax) + 1);
    int y0 = std::max(0, (int)(cy - ay)), y1 = std::min(LH - 1, (int)(cy + ay) + 1);
    for (int j = y0; j <= y1; j++) {
        float dy = (j + .5f - cy) / ay;
        for (int i = x0; i <= x1; i++) {
            float dx = (i + .5f - cx) / ax, d2 = dx * dx + dy * dy;
            if (d2 < 1) dark_[j * LW + i] *= 1 - a * falloff[(int)(std::sqrt(d2) * 256)];
        }
    }
}
static void drawNight(int flip) {
    for (int i = 0; i < LW * LH; i++) {
        float a = 1 - (1 - dark_[i]) * (1 - vignette[i]);
        lightPx[i] = ((uint32_t)(a * 255) << 24) | (10u << 16) | (4u << 8) | 2u;
    }
    SDL_UpdateTexture(LIGHT[flip].t, nullptr, lightPx, LW * 4);
    put(LIGHT[flip], 0, 0, SW, SH);
}

/* ---------- hero ---------- */
struct Hero {
    float x = 1090, y = FLOOR, vx = 0, vy = 0, step = 0, atk = 0, cool = 0, land = 0, inv = 0, kb = 0, roll = 0, rollCd = 0, die = 0, rise = 0, hurtT = 0;
    int face = 1, hp = 5, swing = 0; bool on = true;
} P;
struct Dust { float x, y, r, a; };
static std::vector<Dust> dust;
// held directions, and button presses waiting for the next step
struct Pad { bool l = false, r = false, jump = false, attack = false, dodge = false; };
static const float ATK = .34f, ROLL = .42f;

#include "foes.h"

static void restart(float &cam) {
    P = Hero(); BS = Boss(); dust.clear(); reviveAll();
    for (bool &h : hinted) h = false;
    cam = clampf(P.x - VW / 2, 0, FOW - VW);
    say(7, 6);
}
static void respawn(float &cam) {
    float x = P.x > 2900 ? 2700.f : 220.f;
    int swing = P.swing;
    P = Hero(); P.x = x; P.inv = 2; P.rise = 1.2f; P.swing = swing;
    if (!BS.done) BS = Boss();
    reviveAll();
    cam = clampf(P.x - VW / 2 + 90, 0, FOW - VW);
}

static void update(const Pad &k, float &cam, float t) {
    const float sec = 1.f / 60;
    bool free_ = P.die <= 0 && P.rise <= 0;
    if (k.jump && P.on && free_ && P.roll <= 0) { P.vy = -17.4f; P.on = false; }
    if (k.attack && P.cool <= 0 && free_ && P.roll <= 0) { P.atk = ATK; P.cool = .42f; P.swing++; }
    int dir = free_ ? (k.r ? 1 : 0) - (k.l ? 1 : 0) : 0;
    if (k.dodge && P.on && P.rollCd <= 0 && free_) { if (dir) P.face = dir; P.roll = ROLL; P.rollCd = .75f; P.atk = 0; P.hurtT = 0; }
    if (P.kb <= 0 && P.roll <= 0) { P.vx += (dir * 6.4f - P.vx) * .28f; if (dir) P.face = dir; }
    if (P.roll > 0) P.vx = P.face * (P.roll > .1f ? 12.5f : 6.f);
    P.kb = std::max(0.f, P.kb - sec); P.inv = std::max(0.f, P.inv - sec);
    P.x = clampf(P.x + P.vx, 60, FOW - 60);
    P.vy = std::min(18.f, P.vy + .75f);
    float ny = P.y + P.vy;
    P.on = false;
    if (P.vy >= 0 && ny >= FLOOR) { ny = FLOOR; if (P.vy > 7) P.land = .16f; P.vy = 0; P.on = true; }
    P.y = ny;
    if (P.on) P.step += std::fabs(P.vx) * .045f;

    P.hurtT = std::max(0.f, P.hurtT - sec); P.roll = std::max(0.f, P.roll - sec); P.rollCd = std::max(0.f, P.rollCd - sec);
    if (P.die > 0) { P.die -= sec; if (P.die <= 0) respawn(cam); }
    else if (P.rise > 0) P.rise = std::max(0.f, P.rise - sec);
    P.atk = std::max(0.f, P.atk - sec); P.cool = std::max(0.f, P.cool - sec); P.land = std::max(0.f, P.land - sec);
    msgT = std::max(0.f, msgT - sec);

    if (P.on && std::fabs(P.vx) > 4 && rand() % 100 < 22 && dust.size() < 24) dust.push_back({P.x - P.face * 30, P.y - 4, 3.f + rand() % 4, 1});
    for (size_t i = dust.size(); i--;) {
        Dust &d = dust[i];
        d.a -= sec * 2.2f; d.r += sec * 14; d.y -= sec * 12;
        if (d.a <= 0) dust.erase(dust.begin() + i);
    }
    updateFoes(sec, t);
    float want = clampf(P.x - VW / 2 + P.face * 90, 0, FOW - VW);
    cam += (want - cam) * .06f;
}

// a frame anchored at (x, y) in screen pixels; off is measured forwards from the hero
static void frame(const Frame &f, float x, float y, float off, int face, Uint8 alpha) {
    SDL_Rect s{f.x, f.y, f.w, f.h};
    float sx = x + off * face * S;
    SDL_FRect d{face > 0 ? sx - f.ax : sx - (f.w - f.ax), y - f.ay, (float)f.w, (float)f.h};
    SDL_SetTextureAlphaMod(HERO.t, alpha);
    SDL_RenderCopyExF(R, HERO.t, &s, &d, 0, nullptr, face > 0 ? SDL_FLIP_NONE : SDL_FLIP_HORIZONTAL);
}
static void drawHero(float cam, float t) {
    const Frame *f;
    if (P.die > 0) { float e = 2.1f - P.die; f = e < .2f ? &F_HURT[0] : e < .4f ? &F_HURT[1] : &F_FALL[e < .65f ? 0 : e < .9f ? 1 : 2]; }
    else if (P.rise > 0) { float e = 1.2f - P.rise; f = &F_WAKE[e < .3f ? 0 : e < .6f ? 1 : e < .9f ? 2 : 3]; }
    else if (P.roll > 0) { float e = ROLL - P.roll; f = &F_DODGE[e < .08f ? 0 : e < .2f ? 1 : e < .32f ? 2 : 3]; }
    else if (P.hurtT > 0) f = &F_HURT[P.hurtT > .18f ? 0 : 1];
    else if (P.atk > 0) { float e = ATK - P.atk; f = &F_ATTACK[e < .08f ? 0 : e < .17f ? 1 : 2]; }
    else if (!P.on) f = &F_JUMP[std::fabs(P.vy) < 6 && P.vy < 4 ? 1 : 0];
    else if (std::fabs(P.vx) > 1.2f) f = &F_RUN[(int)(P.step * .7f) % 6];
    else if (P.land > 0) f = &F_JUMP[2];
    else f = &F_IDLE[(int)(t * 3.5f) % 4];
    float x = (P.x - cam) * S, y = P.y * S;
    if (P.on) glow(P.x - cam, P.y + 2, 80, 17, BLACK, .8f, SDL_BLENDMODE_BLEND);
    for (const Dust &d : dust) glow(d.x - cam, d.y, d.r * 1.5f, d.r * 1.5f, DUSTC, d.a * .4f, SDL_BLENDMODE_BLEND);
    bool blink = P.inv > 0 && P.die <= 0 && P.rise <= 0 && P.roll <= 0 && (int)(t * 14) % 2;
    frame(*f, x, y, 0, P.face, blink ? 89 : 255);
    float e = ATK - P.atk;
    if (P.atk > 0 && e > .08f) frame(F_SLASH[e < .16f ? 0 : e < .25f ? 1 : 2], x, y - 96 * S, 96, P.face, (Uint8)(clampf(P.atk / .14f, 0, 1) * 255));
}

/* ---------- the forest: far to near ---------- */
static const float WISPS[][2] = {{330, 590}, {1480, 520}, {2700, 590}, {3250, 470}, {3980, 560}};
struct Plant { const Tex *tex; float x, k, ph; };
static bool lightOn = true;

static void drawForest(float cam, float t, int flip) {
    const float farK = 2.7f, farP = .15f, farY = 130;
    // the moon sits a little right of the middle of the screen and drifts with the sky
    float farX = -clampf(957 - .58f * VW / farK, 0, std::max(0.f, 1916 - (VW + farP * (FOW - VW)) / farK)) * farK - cam * farP;
    float mx = farX + 957 * farK, my = farY + 75 * farK;

    SDL_SetRenderDrawColor(R, 16, 32, 52, 255);
    SDL_RenderClear(R);
    put(FAR_, farX * S, farY * S);
    put(MID, (-150 * 3.4f - cam * .5f) * S, 0);
    {   // one bank of mist between the trees and the path
        float span = 975, o = -std::fmod(cam * .7f + t * 14, span);
        SDL_SetTextureAlphaMod(FOG.t, 92);
        for (float x = o - span; x < VW + span; x += span) put(FOG, x * S, (660 + std::sin(t * .2f + x * .001f) * 8) * S, 1300 * S, 330 * S);
    }
    put(GROUND, -cam * S, std::round(418 * S));

    drawFoes(cam, t);
    drawHero(cam, t);

    for (int i = 0; i < 40; i++) {   // fireflies
        float ph = i * 2.39996f, sp = .5f + (i % 7) * .12f;
        float x = std::fmod(i * 613.f, FOW) * 1.f + std::sin(t * sp * .6f + ph) * 34 - cam;
        float y = 380 + std::fmod(i * 197.f, 430) + std::cos(t * sp * .4f + ph * 2) * 24;
        if (x < -20 || x > VW + 20) continue;
        glow(x, y, 12, 12, TEAL, .2f + .2f * std::sin(t * sp * 2 + ph), SDL_BLENDMODE_ADD);
    }
    const Plant plants[] = {{&FERNA, 60, .7f, 0},   {&GRASS, 760, .55f, 1.9f}, {&FERNB, 1460, .6f, 3.8f}, {&GRASS, 2180, .6f, 5.7f},
                            {&FERNA, 2900, .75f, 7.6f}, {&GRASS, 3600, .55f, 9.5f}, {&FERNB, 4150, .7f, 11.4f}};
    for (const Plant &p : plants) {   // foreground plants, textures were made for k = .75
        float w = p.tex->w * p.k / .75f, h = p.tex->h * p.k / .75f, x = (p.x * 1.2f - cam * 1.2f) * S;
        if (x + w < 0 || x - w > SW) continue;
        SDL_FRect d{x - w / 2, (1080 + 52) * S - h, w, h};
        SDL_FPoint root{w / 2, h};
        SDL_RenderCopyExF(R, p.tex->t, nullptr, &d, std::sin(t * .9f + p.ph) * 1.26, &root, SDL_FLIP_NONE);
    }

    if (lightOn) {
        for (int i = 0; i < LW * LH; i++) dark_[i] = DARK;
        float fl = 1 + std::sin(t * 7) * .012f + std::sin(t * 13) * .008f;
        hole(P.x - cam, P.y - 110, 540 * fl, 470 * fl, 1);
        hole(mx, my, 190, 190, .56f);
        for (auto &w : WISPS) hole(w[0] - cam, w[1], 80, 95, .6f);
        hole(BS.x - cam, 610, 260, 320, .34f);
        if (BS.done) hole(MEMX - cam, 720, 220, 260, .8f);
        drawNight(flip);
    }
    glow(mx, my, 170, 170, IVORY, .2f + std::sin(t * .5f) * .03f, SDL_BLENDMODE_ADD);
    for (int i = 0; i < 5; i++) {
        float x = WISPS[i][0] - cam, y = WISPS[i][1] + std::sin(t * 1.1f + i) * 8, a = .45f + std::sin(t * 2.2f + i * 2) * .15f;
        if (x < -80 || x > VW + 80) continue;
        glow(x, y, 70, 70, TEAL, a, SDL_BLENDMODE_ADD);
        glow(x, y, 18, 26, MIST, a, SDL_BLENDMODE_ADD);
    }
    if (BS.done) {   // Dyah Kirana's memory lights up where she left it (its story comes with stage 3)
        float x = MEMX - cam, y = 730 + std::sin(t * 1.6f) * 12;
        glow(x, y, 120, 150, TEAL, .34f + std::sin(t * 2.3f) * .1f, SDL_BLENDMODE_ADD);
        glow(x, y, 26, 26, IVORY, .85f, SDL_BLENDMODE_ADD);
        for (int i = 0; i < 14; i++) {
            float f = std::fmod(t * .22f + i * .618f, 1.f);
            glow(x + std::sin(i * 2.4f + t) * 46 * (1 - f * .5f), 840 - f * 230, 8, 8, TEAL, std::sin(3.14159f * f), SDL_BLENDMODE_ADD);
        }
    }
    drawFoeLights(cam);

    // falling and getting up again
    float veil = P.die > 0 ? clampf((.5f - P.die) / .45f, 0, 1) : P.rise > 0 ? clampf((P.rise - .7f) / .45f, 0, 1) : 0;
    if (veil > 0) { SDL_SetRenderDrawColor(R, 0, 0, 0, (Uint8)(veil * 255)); SDL_RenderFillRect(R, nullptr); }
    for (int i = 0; i < 5; i++) put(i < P.hp ? HP1 : HP0, 16 + i * 27.f, 14);
    if (msgT > 0 && msgId >= 0) {
        SDL_SetTextureAlphaMod(MSG[msgId].t, (Uint8)(clampf(msgT * 2, 0, 1) * 255));
        put(MSG[msgId], (SW - MSG[msgId].w) / 2.f, SH - 70.f);
    } else if (BS.done) put(MSG[8], (SW - MSG[8].w) / 2.f, SH - 70.f);
}

/* ---------- frame rate readout (SELECT shows or hides it) ---------- */
static void number(int x, int y, int v) {
    static const char *DIGIT[10] = {"111101101101111", "010110010010111", "111001111100111", "111001111001111", "101101111001001",
                                    "111100111001111", "111100111101111", "111001001001001", "111101111101111", "111101111001111"};
    char s[12];
    snprintf(s, sizeof s, "%d", v);
    for (int i = 0; s[i]; i++)
        for (int j = 0; j < 15; j++)
            if (DIGIT[s[i] - '0'][j] == '1') {
                SDL_Rect r{x + i * 16 + (j % 3) * 4, y + (j / 3) * 4, 4, 4};
                SDL_RenderFillRect(R, &r);
            }
}

int main(int argc, char *argv[]) {
    (void)argc; (void)argv;
#ifdef __vita__
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) { SDL_Log("%s", SDL_GetError()); return 1; }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    SDL_Window *win = SDL_CreateWindow("Tanah Para Arwah", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, SW, SH, SDL_WINDOW_SHOWN);
    R = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!R) R = SDL_CreateRenderer(win, -1, 0);
    if (!R) { SDL_Log("%s", SDL_GetError()); return 1; }
    SDL_GameController *pad = nullptr;
    for (int i = 0; i < SDL_NumJoysticks() && !pad; i++)
        if (SDL_IsGameController(i)) pad = SDL_GameControllerOpen(i);

    FAR_ = load("far"); MID = load("mid"); GROUND = load("ground");
    FERNA = load("fernA"); FERNB = load("fernB"); GRASS = load("grass");
    HERO = load("hero"); FOG = load("fog"); GLOW = load("glow");
    T_MON = load("monsters"); T_PATALA = load("patala"); T_BOSS = load("boss"); HP1 = load("hp1"); HP0 = load("hp0");
    for (int i = 0; i < 9; i++) { char n[16]; snprintf(n, sizeof n, "msg%d", i); MSG[i] = load(n); }
    SDL_SetRenderDrawBlendMode(R, SDL_BLENDMODE_BLEND);
    initLight();

    const char *shot = getenv("TPA_SHOT");   // PC testing: play a scripted walk and save pictures
    float cam = clampf(P.x - VW / 2, 0, FOW - VW), t = 0, acc = 0;
    bool run = true, showFps = true;
    int flip = 0, frames = 0, fps = 0, ticks = 0;
    Pad press;                                  // presses not yet used by a step
    const bool god = getenv("TPA_GOD");         // PC testing: cannot be hurt
    const bool passive = getenv("TPA_PASSIVE"); // PC testing: never fights back
    const char *start = getenv("TPA_START");    // PC testing: where to begin
    int seenKind = 0, shots = 0; bool wasDone = false; int doneAt = 0, deaths = 0;
    restart(cam);
    if (start) { P.x = atof(start); cam = clampf(P.x - VW / 2, 0, FOW - VW); }
    Uint64 freq = SDL_GetPerformanceFrequency(), last = SDL_GetPerformanceCounter(), mark = last;

    while (run) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) run = false;
            if (e.type == SDL_CONTROLLERBUTTONDOWN) {
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_BACK) showFps = !showFps;
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_Y) lightOn = !lightOn;   // triangle
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_A) press.jump = true;      // cross
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_X) press.attack = true;    // square
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_B) press.dodge = true;     // circle
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_START && BS.done) restart(cam);
            }
            if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                if (e.key.keysym.scancode == SDL_SCANCODE_SPACE) press.jump = true;
                if (e.key.keysym.scancode == SDL_SCANCODE_J) press.attack = true;
                if (e.key.keysym.scancode == SDL_SCANCODE_L) press.dodge = true;
                if (e.key.keysym.scancode == SDL_SCANCODE_RETURN && BS.done) restart(cam);
            }
            if (e.type == SDL_CONTROLLERDEVICEADDED && !pad) pad = SDL_GameControllerOpen(e.cdevice.which);
        }
        Pad k;
        const Uint8 *key = SDL_GetKeyboardState(nullptr);
        k.l = key[SDL_SCANCODE_A] || key[SDL_SCANCODE_LEFT];
        k.r = key[SDL_SCANCODE_D] || key[SDL_SCANCODE_RIGHT];
        if (pad) {
            int ax = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX);
            k.l |= SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT) || ax < -12000;
            k.r |= SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || ax > 12000;
        }

        Uint64 now = SDL_GetPerformanceCounter();
        float dt = std::min(.1f, (float)(now - last) / freq);
        last = now;
        if (std::fabs(dt - 1.f / 60) < .003f) dt = 1.f / 60;   // don't let timer noise cause judder
        if (shot) dt = 1.f / 60;
        acc += dt;
        int steps = 0;
        while (acc >= 1.f / 60 - 1e-5f && steps < 5) {
            if (shot) {   // walks right, fights whatever steps out, jumps the guardian's blow
                k = Pad(); press = Pad();
                const Foe *e = cur && cur->st != DEAD && cur->st != DIE ? cur : nullptr;
                bool hunt = e && std::fabs(e->x - P.x) < 500, boss = !e && P.x > 3250 && !BS.done;
                if (hunt || boss) {
                    float d = (boss ? BS.x : e->x) - P.x, reach = boss ? 290.f : 190.f;
                    P.face = d > 0 ? 1 : -1;
                    k.r = d > reach - 40; k.l = d < -(reach - 40);
                    press.attack = std::fabs(d) < reach && P.cool <= 0;
                } else k.r = !BS.done && !e;
                press.jump = BS.st == B_STRIKE && P.on && P.x > 3250;
                if (god) P.inv = std::max(P.inv, .5f);
                if (passive) {   // stands near whatever steps out and takes its blows
                    k = Pad(); press = Pad();
                    float tx = e ? e->x - 130 : boss || (!e && P.x > 3250) ? BS.x - 250 : P.x + 100;
                    k.r = tx - P.x > 20; k.l = P.x - tx > 60;
                }
            }
            k.jump = press.jump; k.attack = press.attack; k.dodge = press.dodge;
            press = Pad();
            bool alive = P.die <= 0;
            t += 1.f / 60; update(k, cam, t); acc -= 1.f / 60; steps++; ticks++;
            if (alive && P.die > 0) deaths++;
        }

        flip ^= 1;
        drawForest(cam, t, flip);
        frames++;
        if (now - mark >= freq) { fps = frames; frames = 0; mark = now; }
        if (showFps && !shot) { SDL_SetRenderDrawColor(R, 220, 214, 190, 255); number(SW - 44, 14, fps); }

        if (shot) {   // one picture for each new sight
            int want = -1;
            static bool got[10];
            if (cur && cur->born > 1.1f && !got[cur->kind]) want = cur->kind;
            if (BS.st == B_RAISE && BS.tm > .5f && !got[4]) want = 4;
            if (BS.shock > .5f && !got[5]) want = 5;
            if (BS.done && !wasDone) { wasDone = true; doneAt = ticks; }
            if (wasDone && ticks > doneAt + 60 && !got[6]) want = 6;
            if (P.die > 0 && P.die < 1.1f && !got[7]) want = 7;
            if (P.rise > 0 && P.rise < .5f && !got[8]) want = 8;
            if (passive) {
                want = -1;
                if (P.hurtT > .2f && !got[0]) want = 0;
                if (!orbs.empty() && orbs[0].life < 2.93f && !got[1]) want = 1;
                if (cur && cur->st == BURST && cur->tm > .2f && !got[2]) want = 2;
                if (cur && cur->st == DIVE && cur->tm > .4f && !got[3]) want = 3;
                if (BS.st == B_IMPACT && BS.tm > .1f && !got[4]) want = 4;
                if (P.die > 0 && P.die < 1.1f && !got[7]) want = 7;
                if (P.rise > 0 && P.rise < .5f && !got[8]) want = 8;
            }
            if (want >= 0) {
                got[want] = true; shots++;
                std::vector<uint8_t> px(SW * SH * 4);
                SDL_RenderReadPixels(R, nullptr, SDL_PIXELFORMAT_ABGR8888, px.data(), SW * 4);
                char path[256];
                snprintf(path, sizeof path, "%s_%d.rgba", shot, want);
                SDL_RWops *f = SDL_RWFromFile(path, "wb");
                SDL_RWwrite(f, px.data(), 1, px.size());
                SDL_RWclose(f);
                printf("picture %d at %.1fs  hero x=%.0f hp=%d\n", want, ticks / 60.f, P.x, P.hp);
            }
            for (const Foe &fe : foes) if (fe.out) seenKind |= 1 << fe.kind;
            if ((wasDone && ticks > doneAt + 90) || ticks > 60 * (passive ? 40 : 150)) {
                printf("end %.1fs: guardian freed=%d knots=%d met=%x beaten=%d/%d deaths=%d hp=%d textures %.1f MB\n", ticks / 60.f, BS.done, BS.knots, seenKind,
                       (int)std::count_if(foes.begin(), foes.end(), [](const Foe &q) { return q.st == DEAD; }), (int)foes.size(), deaths, P.hp, texBytes / 1048576.0);
                run = false;
            }
        }
        SDL_RenderPresent(R);
    }
    SDL_Quit();
    return 0;
}
