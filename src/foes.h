// The forest's creatures and its guardian, ported from the web game (same numbers, 60 steps a second).
// Included by main.cpp after the hero and the drawing helpers it needs.

enum State { WALK, IDLE, ATTACK, HIT, DIE, DEAD, FLOAT_, CAST, HIDE, WAKE, BURST, HOVER, WIND, DIVE, RISE };
enum Kind { PATALA, ROOT, SPIRIT, BAT };
struct Foe {
    Kind kind; float x0, mn, mx; int maxHp;
    float x = 0, y = FLOOR, fy = 600, kb = 0, tm = 0, cd = 0, born = 0, sx = 0, sy = 0, tx = 0, ty = 0;
    int face = -1, dir = -1, hp = 0, seen = -1; State st = WALK; bool hit = false, out = false;
    Foe(Kind k, float home, float lo, float hi, int h) : kind(k), x0(home), mn(lo), mx(hi), maxHp(h) {}
};
static std::vector<Foe> foes = {Foe(PATALA, 3050, 2850, 3150, 2), Foe(ROOT, 1600, 0, 0, 3), Foe(SPIRIT, 2150, 0, 0, 2), Foe(BAT, 2650, 0, 0, 2)};
struct Orb { float x, y, vx, vy, life; };
struct Puff { float x, y, vx, vy, a, r; Color col; };
static std::vector<Orb> orbs;
static std::vector<Puff> puffs;
static Foe *cur = nullptr;
static float gap = .2f;
static bool hinted[4];

struct Boss { float x = BX, y = FLOOR, tm = 0, cd = 1.5f, flash = 0, shock = 0; int face = -1, knots = 3, hits = 0, seen = -1; bool done = false; int st = 0; } BS;
enum { B_IDLE, B_RAISE, B_STRIKE, B_IMPACT, B_STAGGER, B_BREAK, B_FREE };

static State idleState(const Foe &e) { return e.kind == ROOT ? HIDE : e.kind == BAT ? HOVER : e.kind == SPIRIT ? FLOAT_ : WALK; }
static void reviveOne(Foe &e) {
    e.x = e.x0; e.st = idleState(e); e.tm = 0; e.cd = e.kind == PATALA ? 0 : 1.2f; e.hp = e.maxHp; e.seen = -1;
    e.face = -1; e.kb = 0; e.hit = false; e.fy = 600; e.y = e.kind == BAT ? 710 : FLOOR; e.out = false; e.born = 0;
}
static void reviveAll() { orbs.clear(); puffs.clear(); cur = nullptr; gap = .2f; for (Foe &e : foes) reviveOne(e); }

static void puff(float x, float y, Color col, int n) {
    for (int i = 0; i < n && puffs.size() < 90; i++) {
        float a = i * 2.4f, v = 40 + (i * 67 % 130);
        puffs.push_back({x, y, std::cos(a) * v, std::sin(a) * v - 60, 1, (float)(3 + i % 4), col});
    }
}
static void hint(int which, int text) { if (!hinted[which] && msgT <= 0) { hinted[which] = true; say(text, 5); } }

// true while the keris is mid-swing and the target is in front of it
static bool struck(float ox, float oy, int &seen, float reach) {
    float e = ATK - P.atk;
    if (P.atk <= 0 || e < .08f || e > .26f || seen == P.swing) return false;
    float d = (ox - P.x) * P.face;
    if (d < -40 || d > reach || std::fabs(P.y - oy) > 130) return false;
    seen = P.swing;
    return true;
}
static void hurt(float from) {
    if (P.inv > 0 || P.roll > 0 || P.die > 0 || P.rise > 0) return;
    P.hp--; P.inv = 1.2f; P.kb = .22f; P.vx = (P.x < from ? -1 : 1) * 11.f; P.vy = -7; P.on = false; P.atk = 0; P.hurtT = .36f;
    if (P.hp <= 0) { P.die = 2.1f; P.vx *= .5f; orbs.clear(); say(6, 4); }
}
static void wound(Foe &e, Color col) {
    e.hp--; e.tm = 0; e.st = e.hp > 0 ? HIT : DIE; e.kb = P.face * (e.hp > 0 ? 8.f : 3.f);
    puff(e.x, e.kind == BAT ? e.fy : e.y - (e.kind == SPIRIT ? 150 : 60), col, e.hp > 0 ? 7 : 26);
}

/* one monster at a time: the next steps out only after this one is beaten or left far behind */
static void director(float sec) {
    bool bossNear = !BS.done && P.x > 3250;
    if (cur) {
        cur->born += sec;
        if (cur->st == DEAD) { cur->out = false; cur = nullptr; gap = .6f; }
        else if (cur->st != DIE && (bossNear || std::fabs(P.x - cur->x) > 1150)) { reviveOne(*cur); cur = nullptr; gap = 1; }
        return;
    }
    gap -= sec;
    if (gap > 0 || bossNear || P.die > 0 || P.rise > 0) return;
    Foe *best = nullptr; float near_ = 1e9f;
    for (Foe &e : foes) {
        float d = std::fabs(P.x - e.x0);
        if (e.st != DEAD && e.st != DIE && d > (e.kind == BAT ? 0 : 130)) {
            float r = e.x0 > P.x ? e.x0 : e.x0 + 1e4f;
            if (d < 820 && r < near_) { best = &e; near_ = r; }
        }
    }
    if (!best) return;
    cur = best; cur->out = true; cur->born = 0; cur->cd = std::max(cur->cd, .6f);
    puff(cur->x, cur->kind == BAT ? 600 : cur->y - 70, cur->kind == ROOT ? OCHRE : TEAL, 18);
}

static void updatePatala(Foe &e, float sec) {
    float dx = P.x - e.x; bool level = std::fabs(P.y - e.y) < 120;
    if (struck(e.x, e.y, e.seen, 215)) { e.hp--; e.tm = 0; e.st = e.hp > 0 ? HIT : DIE; e.kb = P.face * (e.hp > 0 ? 9.f : 4.f); return; }
    if (e.st == HIT) { e.x = clampf(e.x + e.kb, e.mn, e.mx); e.kb *= .85f; if (e.tm > .36f) { e.st = WALK; e.tm = 0; e.cd = .4f; } return; }
    if (e.st == ATTACK) {
        if (e.tm > .45f && e.tm < .62f) {
            e.x = clampf(e.x + e.face * 9, e.mn, e.mx);
            float d = (P.x - e.x) * e.face;
            if (!e.hit && d > -50 && d < 125 && level) { e.hit = true; hurt(e.x); }
        }
        if (e.tm > 1.05f) { e.st = WALK; e.tm = 0; e.cd = .9f; }
        return;
    }
    if (std::fabs(dx) < 430 && level) {
        e.face = dx < 0 ? -1 : 1;
        if (std::fabs(dx) < 170 && e.cd <= 0) { e.st = ATTACK; e.tm = 0; e.hit = false; }
        else if (std::fabs(dx) > 110) { e.x = clampf(e.x + e.face * 2.3f, e.mn, e.mx); e.st = WALK; }
        else e.st = IDLE;
    } else {
        e.st = std::fmod(e.tm, 6.f) < 4 ? WALK : IDLE;
        if (e.st == WALK) { e.x += e.dir * .9f; if (e.x >= e.mx) e.dir = -1; if (e.x <= e.mn) e.dir = 1; e.x = clampf(e.x, e.mn, e.mx); e.face = e.dir; }
    }
}
static void updateSpirit(Foe &e) {
    float dx = P.x - e.x, ad = std::fabs(dx);
    if (struck(e.x, e.y, e.seen, 190)) { wound(e, TEAL); return; }
    if (e.st == HIT) { e.x += e.kb; e.kb *= .85f; if (e.tm > .4f) { e.st = FLOAT_; e.tm = 0; e.cd = .7f; } return; }
    if (e.st == CAST) {
        if (!e.hit && e.tm > .8f) {
            e.hit = true;
            float ox = e.x + e.face * 95, oy = e.y - 190, tx = P.x - ox, ty = P.y - 95 - oy, d = std::hypot(tx, ty);
            if (d < 1) d = 1;
            orbs.push_back({ox, oy, tx / d * 6.2f, ty / d * 6.2f, 3});
        }
        if (e.tm > 1.35f) { e.st = FLOAT_; e.tm = 0; e.cd = 2; }
        return;
    }
    if (ad < 640 && P.die <= 0) {
        e.face = dx < 0 ? -1 : 1; hint(0, 0);
        int go = ad > 430 ? e.face : ad < 220 ? -e.face : 0;
        e.x = clampf(e.x + go * 1.6f, e.x0 - 260, e.x0 + 200);
        if (e.cd <= 0 && ad < 560) { e.st = CAST; e.tm = 0; e.hit = false; }
    } else e.x += (e.x0 - e.x) * .01f;
}
static void updateRoot(Foe &e) {
    float dx = P.x - e.x, ad = std::fabs(dx);
    if (struck(e.x, e.y, e.seen, 190)) { wound(e, OCHRE); return; }
    if (e.st == HIT) { if (e.tm > .35f) { e.st = HIDE; e.tm = 0; e.cd = .5f; } }
    else if (e.st == WAKE) { if (e.tm > .55f) { e.st = BURST; e.tm = 0; e.hit = false; puff(e.x, e.y - 20, OCHRE, 12); } }
    else if (e.st == BURST) {
        if (!e.hit && e.tm > .08f && e.tm < .5f && ad < 135 && P.y > e.y - 125 && P.roll <= 0) { e.hit = true; hurt(e.x); }
        if (e.tm > 1.05f) { e.st = HIDE; e.tm = 0; e.cd = 1.3f; }
    } else if (ad < 165 && P.y > e.y - 200 && e.cd <= 0 && P.die <= 0) { e.st = WAKE; e.tm = 0; e.face = dx < 0 ? -1 : 1; hint(1, 1); }
}
static void updateBat(Foe &e, float t) {
    float dx = P.x - e.x, ad = std::fabs(dx), lo = e.x0 - 520, hi = e.x0 + 520;
    if (struck(e.x, e.y, e.seen, 200)) { wound(e, VIOLET); return; }
    if (e.st == HIT) { e.x = clampf(e.x + e.kb, lo, hi); e.kb *= .85f; if (e.tm > .4f) { e.st = RISE; e.tm = 0; e.sx = e.x; e.sy = e.fy; } }
    else if (e.st == WIND) {
        e.face = dx < 0 ? -1 : 1; e.fy += (560 - e.fy) * .08f;
        if (e.tm > .55f) { e.st = DIVE; e.tm = 0; e.hit = false; e.sx = e.x; e.sy = e.fy; e.tx = clampf(P.x + e.face * 60, lo, hi); e.ty = std::min(P.y - 85, 800.f); }
    } else if (e.st == DIVE) {
        float u = std::min(1.f, e.tm / .6f);
        e.x = e.sx + (e.tx - e.sx) * u; e.fy = e.sy + (e.ty - e.sy) * std::sin(u * 1.5707963f);
        if (!e.hit && P.roll <= 0 && std::hypot(e.x + e.face * 40 - P.x, e.fy - (P.y - 95)) < 80) { e.hit = true; hurt(e.x - e.face * 40); }
        if (u >= 1) { e.st = RISE; e.tm = 0; e.sx = e.x; e.sy = e.fy; }
    } else if (e.st == RISE) {
        float u = std::min(1.f, e.tm / .9f);
        e.x = clampf(e.x + e.face * 2.4f * (1 - u), lo, hi); e.fy = e.sy + (600 - e.sy) * (1 - (1 - u) * (1 - u));
        if (u >= 1) { e.st = HOVER; e.tm = 0; e.cd = 2; }
    } else {
        e.fy += (600 + std::sin(t * 2.2f + e.x0) * 22 - e.fy) * .08f;
        if (ad < 560 && P.die <= 0) {
            e.face = dx < 0 ? -1 : 1; hint(2, 2);
            float want = clampf(P.x - e.face * 230, lo, hi);
            e.x += clampf(want - e.x, -2.4f, 2.4f);
            if (e.cd <= 0 && ad < 430) { e.st = WIND; e.tm = 0; }
        } else e.x += (e.x0 - e.x) * .01f;
    }
    e.y = e.fy + 110;
}

static void updateBoss(float sec) {
    Boss &b = BS;
    b.tm += sec; b.cd = std::max(0.f, b.cd - sec); b.flash = std::max(0.f, b.flash - sec); b.shock = std::max(0.f, b.shock - sec * 1.6f);
    if (b.done) return;
    float dx = P.x - b.x;
    if (b.st != B_BREAK && struck(b.x, b.y, b.seen, 300)) {
        b.flash = .15f; b.hits++;
        if (b.hits >= 4) { b.hits = 0; b.knots--; b.st = B_BREAK; b.tm = 0; say(b.knots ? 3 : 4, 3); }
    }
    if (b.st == B_BREAK) { if (b.tm > 1) { b.tm = 0; if (b.knots) b.st = B_STAGGER; else { b.done = true; b.st = B_FREE; say(5, 6); } } }
    else if (b.st == B_STAGGER) { if (b.tm > 1.4f) { b.st = B_IDLE; b.tm = 0; b.cd = .6f; } }
    else if (b.st == B_IDLE) {
        if (std::fabs(dx) < 750) {
            b.face = dx < 0 ? -1 : 1;
            if (std::fabs(dx) > 290) b.x = clampf(b.x + b.face * 1.1f, 3450, 4050);
            if (std::fabs(dx) < 430 && b.cd <= 0) { b.st = B_RAISE; b.tm = 0; }
        }
    } else if (b.st == B_RAISE) { if (b.tm > .95f) { b.st = B_STRIKE; b.tm = 0; } }
    else if (b.st == B_STRIKE) {
        if (b.tm > .16f) { b.st = B_IMPACT; b.tm = 0; b.shock = 1; float d = dx * b.face; if (d > -60 && d < 370 && P.on && P.y > 780) hurt(b.x); }
    } else if (b.st == B_IMPACT) { if (b.tm > .8f) { b.st = B_IDLE; b.tm = 0; b.cd = 1.3f; } }
}

static void updateFoes(float sec, float t) {
    director(sec);
    for (Foe &e : foes) {
        e.tm += sec; e.cd = std::max(0.f, e.cd - sec);
        if (e.st == DIE) { if (e.kind == BAT) e.fy += 4; if (e.tm > (e.kind == PATALA ? .9f : .8f)) { e.st = DEAD; e.tm = 0; } continue; }
        if (e.st == DEAD) { if (e.tm > 25 && std::fabs(P.x - e.x0) > 1200) reviveOne(e); continue; }
        if (!e.out || e.born < .8f) continue;
        if (e.kind == PATALA) updatePatala(e, sec);
        else if (e.kind == SPIRIT) updateSpirit(e);
        else if (e.kind == ROOT) updateRoot(e);
        else updateBat(e, t);
    }
    for (size_t i = orbs.size(); i--;) {
        Orb &o = orbs[i];
        o.life -= sec; o.x += o.vx; o.y += o.vy;
        float e = ATK - P.atk, d = (o.x - P.x) * P.face;
        if (P.atk > 0 && e >= .08f && e <= .26f && d > -20 && d < 240 && o.y > P.y - 230 && o.y < P.y + 20) { puff(o.x, o.y, TEAL, 10); orbs.erase(orbs.begin() + i); continue; }
        if (P.roll <= 0 && P.die <= 0 && std::hypot(o.x - P.x, o.y - (P.y - 95)) < 55) {
            float from = o.x - o.vx * 10;
            puff(o.x, o.y, TEAL, 8);
            orbs.erase(orbs.begin() + i);
            hurt(from);                 // a killing blow empties the whole list,
            if (P.die > 0) break;       // so nothing may touch it after this
            continue;
        }
        if (o.life <= 0 || o.y > FLOOR) orbs.erase(orbs.begin() + i);
    }
    for (size_t i = puffs.size(); i--;) {
        Puff &p = puffs[i];
        p.a -= sec * 1.4f; p.x += p.vx * sec; p.y += p.vy * sec; p.vy += 60 * sec;
        if (p.a <= 0) puffs.erase(puffs.begin() + i);
    }
    updateBoss(sec);
}

/* ---------- drawing ---------- */
struct Shine { float x, y; Color col; float r, a; };
static std::vector<Shine> shines;   // eyes and cores that glow through the dark, in screen pixels

static void actor(const Tex &img, const Frame &f, float x, float y, float cam, int face, float a, SDL_BlendMode mode = SDL_BLENDMODE_BLEND) {
    float sx = (x - cam) * S, sy = y * S;
    SDL_FRect d{face > 0 ? sx - f.ax : sx - (f.w - f.ax), sy - f.ay, (float)f.w, (float)f.h};
    if (d.x >= SW || d.x + d.w <= 0 || a <= 0) return;
    SDL_Rect s{f.x, f.y, f.w, f.h};
    SDL_SetTextureBlendMode(img.t, mode);
    SDL_SetTextureAlphaMod(img.t, (Uint8)(clampf(a, 0, 1) * 255));
    SDL_RenderCopyExF(R, img.t, &s, &d, 0, nullptr, face > 0 ? SDL_FLIP_NONE : SDL_FLIP_HORIZONTAL);
}
static void shine(const Frame &f, float x, float y, float cam, int face, Color col, float rad, float a) {
    for (int i = 0; i < f.n; i++) shines.push_back({(x - cam) * S + face * f.p[i][0], y * S + f.p[i][1], col, rad, a});
}
static void shadow(float x, float y, float rx, float ry, float a) { glow(x, y, rx * 1.3f, ry * 1.3f, BLACK, a, SDL_BLENDMODE_BLEND); }

static void drawFoes(float cam, float t) {
    shines.clear();
    for (const Foe &e : foes) {
        if (!e.out || e.st == DEAD || e.x < cam - 360 || e.x > cam + VW + 360) continue;
        float born = clampf(e.born / .8f, 0, 1);
        float a = (e.st == DIE ? clampf((.8f - e.tm) / .5f, 0, 1) : 1) * born;
        if (e.kind == PATALA) {
            const Frame *f; float pa = born;
            if (e.st == ATTACK) f = &F_PATATK[e.tm < .45f ? 0 : e.tm < .55f ? 1 : e.tm < .68f ? 2 : 3];
            else if (e.st == HIT) f = &F_PATHIT[e.tm < .18f ? 0 : 1];
            else if (e.st == DIE) { f = &F_PATHIT[e.tm < .2f ? 1 : e.tm < .5f ? 2 : 3]; pa *= clampf((.9f - e.tm) / .3f, 0, 1); }
            else f = e.st == WALK ? &F_PATWALK[(int)(t * 7) % 4] : &F_PATIDLE[(int)(t * 3) % 4];
            shadow(e.x - cam, e.y + 2, 70, 12, .8f);
            actor(T_PATALA, *f, e.x, e.y, cam, e.face, pa);
            shine(*f, e.x, e.y, cam, e.face, TEAL, e.st == ATTACK && e.tm < .45f ? 30 : 17, .85f * pa);
        } else if (e.kind == ROOT) {
            const Frame &f = e.st == BURST ? F_ROOT[e.tm < .14f ? 3 : e.tm < .55f ? 4 : 5] : e.st == WAKE || e.st == HIT ? F_ROOT[2] : e.st == DIE ? F_ROOT[5] : F_ROOT[(int)(t * 1.3f) % 2];
            float x = e.x + (e.st == WAKE ? std::sin(t * 55) * 5 : 0);
            shadow(e.x - cam, e.y + 4, 110, 16, .8f);
            actor(T_MON, f, x, e.y + 6, cam, e.face, a);
            shine(f, x, e.y + 6, cam, e.face, OCHRE, e.st == HIDE ? 9 : 22, (e.st == HIDE ? .35f : .85f) * a);
        } else if (e.kind == SPIRIT) {
            const Frame &f = e.st == CAST ? F_SPIRIT[e.tm < .55f ? 3 : e.tm < .8f ? 4 : 5] : e.st == HIT || e.st == DIE ? F_SPIRIT[2] : F_SPIRIT[(int)(t * 3.2f) % 3];
            float y = e.y - 170 + std::sin(t * 2 + e.x0) * 10 - (e.st == DIE ? e.tm * 60 : 0);
            shadow(e.x - cam, e.y + 2, 56, 9, .45f);
            actor(T_MON, f, e.x, y, cam, e.face, .93f * a);
            shines.push_back({(e.x - cam) * S, y * S, TEAL, 110, .2f * a});
            if (e.st == CAST && e.tm < .8f) shine(f, e.x, y, cam, e.face, TEAL, 26 + e.tm * 40, .85f);
        } else {
            const Frame &f = e.st == DIVE ? F_BAT[e.tm < .3f ? 4 : 5] : e.st == WIND ? F_BAT[2] : e.st == HIT || e.st == DIE ? F_BAT[3] : F_BAT[(int)(t * 8) % 4];
            shadow(e.x - cam, FLOOR + 2, 62, 10, .4f);
            actor(T_MON, f, e.x, e.fy, cam, e.face, a);
            shine(f, e.x, e.fy, cam, e.face, TEAL, e.st == WIND ? 30 : 14, .9f * a);
            shines.push_back({(e.x - cam) * S, e.fy * S, VIOLET, 120, .14f * a});
        }
    }
    const Boss &b = BS;
    if (b.x < cam - 400 || b.x > cam + VW + 400) return;
    const Frame &f = b.st == B_RAISE ? F_BOSSACT[0] : b.st == B_STRIKE ? F_BOSSACT[1] : b.st == B_IMPACT ? F_BOSSACT[2]
                   : b.st == B_STAGGER ? F_BOSSHURT[0] : b.st == B_BREAK ? F_BOSSHURT[1] : b.st == B_FREE ? F_BOSSHURT[2] : F_BOSSIDLE[(int)(t * 2.6f) % 3];
    float x = b.x + (b.st == B_BREAK ? std::sin(t * 60) * 4 : 0);
    shadow(b.x - cam, b.y + 4, 170, 22, .85f);
    actor(T_BOSS, f, x, b.y, cam, b.face, 1);
    if (b.flash > 0) actor(T_BOSS, f, x, b.y, cam, b.face, b.flash * 3, SDL_BLENDMODE_ADD);
    shine(f, x, b.y, cam, b.face, b.done ? TEAL : VIOLET, b.st == B_RAISE ? 60 : 36, .8f);
}

static void diamond(float x, float y, float r, Color c) {   // screen pixels
    SDL_Color col{c.r, c.g, c.b, 255};
    SDL_Vertex v[4] = {{{x, y - r}, col, {0, 0}}, {{x + r, y}, col, {0, 0}}, {{x, y + r}, col, {0, 0}}, {{x - r, y}, col, {0, 0}}};
    const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(R, nullptr, v, 4, idx, 6);
}
// everything that shines by itself, drawn over the darkness
static void drawFoeLights(float cam) {
    for (const Shine &s : shines) glow(s.x / S, s.y / S, s.r, s.r, s.col, s.a, SDL_BLENDMODE_ADD);
    const Boss &b = BS;
    if (b.shock > 0) {   // the guardian's blow runs along the ground
        float r = (1 - b.shock) * 340 + 40, cx = b.x + b.face * 170 - cam;
        SDL_SetRenderDrawBlendMode(R, SDL_BLENDMODE_ADD);
        SDL_SetRenderDrawColor(R, 170, 120, 235, (Uint8)(b.shock * 200));
        for (int k = 0; k < 3; k++) {
            SDL_FPoint p[41];
            for (int i = 0; i <= 40; i++) { float a = i * 6.2831853f / 40; p[i] = {(cx + std::cos(a) * (r + k * 3)) * S, (b.y + std::sin(a) * (r * .14f + k)) * S}; }
            SDL_RenderDrawLinesF(R, p, 41);
        }
        SDL_SetRenderDrawBlendMode(R, SDL_BLENDMODE_BLEND);
        glow(cx, b.y - 6, 90 + r * .4f, 90 + r * .4f, VIOLET, b.shock * .5f, SDL_BLENDMODE_ADD);
    }
    if (!b.done && std::fabs(P.x - b.x) < 900)
        for (int i = 0; i < 3; i++) {
            float x = b.x - 44 + i * 44 - cam, y = b.y - 525;
            diamond(x * S, y * S, 6, i < b.knots ? Color{164, 104, 236} : Color{126, 196, 188});
            if (i < b.knots) glow(x, y, 30, 30, VIOLET, .6f, SDL_BLENDMODE_ADD);
        }
    for (const Orb &o : orbs) {
        glow(o.x - cam, o.y, 66, 66, TEAL, .6f, SDL_BLENDMODE_ADD);
        for (int i = 1; i < 5; i++) glow(o.x - cam - o.vx * i * 4, o.y - o.vy * i * 4, 22 - i * 3, 22 - i * 3, TEAL, .55f - i * .1f, SDL_BLENDMODE_ADD);
        const Frame &f = F_ORB[0];
        SDL_Rect s{f.x, f.y, f.w, f.h};
        SDL_FRect d{(o.x - cam) * S - f.ax, o.y * S - f.ay, (float)f.w, (float)f.h};
        SDL_FPoint c{f.ax, f.ay};
        SDL_SetTextureBlendMode(T_MON.t, SDL_BLENDMODE_BLEND);
        SDL_SetTextureAlphaMod(T_MON.t, 255);
        SDL_RenderCopyExF(R, T_MON.t, &s, &d, std::atan2(o.vy, o.vx) * 57.29578f, &c, SDL_FLIP_NONE);
    }
    for (const Puff &p : puffs) glow(p.x - cam, p.y, p.r * 4, p.r * 4, p.col, p.a, SDL_BLENDMODE_ADD);
}
