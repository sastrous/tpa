// PC only: plays the whole game by itself and saves a picture of each new sight.
//   TPA_SHOT=/tmp/x ./tpa            new game: menu, settings, prologue, waking, fights, memory, pause
//   TPA_SHOT=/tmp/x TPA_LOAD=1 ./tpa continues the saved game and checks that it came back
static struct Bot {
    int phase = 0, wait = 0, deaths = 0, seen = 0, ticks = 0;
    bool got[64] = {false};
    std::string snap;
    std::vector<std::string> taken;

    void shoot(const std::string &name) {
        if (std::find(taken.begin(), taken.end(), name) != taken.end()) return;
        taken.push_back(name);
        snap = name;
    }
    // takes the picture first; true once it has been taken, so the caller may move on
    bool look(const std::string &name) {
        if (std::find(taken.begin(), taken.end(), name) != taken.end()) return true;
        shoot(name);
        wait = 2;
        return false;
    }
    // fills in the buttons for the next step; returns false when the run is over
    bool drive(Pad &k, Btn &b, bool load) {
        ticks++;
        if (ticks > 60 * 240) { printf("BOT: ran out of time in phase %d\n", phase); return false; }
        if (wait > 0) { wait--; return true; }
        k = Pad(); b = Btn();
        auto press = [&](bool &which) { which = true; wait = 8; };
        auto pick = [&](int want) { if (G.sel < want) press(b.down); else if (G.sel > want) press(b.up); else press(b.ok); };
        if (load) {
            if (phase == 0) { if (ticks < 60) return true; shoot("menu_saved"); printf("BOT: save found=%d\n", G.hasSave); if (!G.hasSave) return false; phase = 1; pick(0); }
            else if (G.sc == SC_PLAY) { if (ticks < 200) return true; shoot("loaded"); printf("BOT: loaded x=%.0f knots=%d done=%d memory=%d dark=%d\n", P.x, BS.knots, BS.done, G.memSeen, G.dark); return false; }
            else pick(0);
            return true;
        }
        if (G.sc == SC_MENU) {
            if (phase == 0) { if (ticks < 90 || !look("menu")) return true; phase = 1; pick(1); }
            else if (phase == 1) pick(1);                        // how to play
            else if (phase == 3) pick(2);                        // settings
            else if (phase == 5) pick(0);                        // new game
            else if (phase == 12) { shoot("menu_again"); phase = 13; printf("BOT: back at the menu, save=%d\n", G.hasSave); return false; }
        } else if (G.sc == SC_PANEL) {
            wait = 20;
            if (G.panel == PN_HOW) { if (!look("how")) return true; if (phase == 1) { phase = 3; wait = 30; } else if (phase == 3) { b.back = true; } }
            else if (G.panel == PN_SET) {
                if (phase == 3) { phase = 4; return true; }
                if (!look("settings")) return true; if (G.sel != 1) b.up = true; else { b.back = true; phase = 5; }
            } else if (phase == 10) { if (!look("pause")) return true; phase = 11; }
            else pick(3);                                        // main menu
            if (G.panel == PN_PAUSE && phase == 11) phase = 12;
        } else if (G.sc == SC_STORY) {
            if (G.cardT > 4.5f || (G.memoryStory && G.cardT > 3)) { char n[16]; snprintf(n, sizeof n, G.memoryStory ? "mem%d" : "card%d", G.card); if (look(n)) press(b.ok); }
        } else if (G.sc == SC_WAKE) {
            if (G.wi < 3 && G.wt > 2.6f) { char n[16]; snprintf(n, sizeof n, "wake%d", G.wi); if (look(n)) press(b.ok); }
            if (G.wi == 3 && G.wt > 1.5f) shoot("chapter");
        } else if (getenv("TPA_PASSIVE")) {   // never fights: must fall and get up again
            k.r = !cur || cur->x - P.x > 140;
            if (P.die > 0) seen = 2;
            if (seen == 2 && P.die <= 0 && P.rise <= 0) { printf("BOT: fell and got up at x=%.0f hp=%d save=%s", P.x, P.hp, readFile("save.txt").c_str()); return false; }
        } else {
            const Foe *e = cur && cur->st != DEAD && cur->st != DIE ? cur : nullptr;
            if (!BS.done) {
                bool hunt = e && std::fabs(e->x - P.x) < 500, boss = !e && P.x > 3250;
                if (hunt || boss) {
                    float d = (boss ? BS.x : e->x) - P.x, reach = boss ? 290.f : 190.f;
                    P.face = d > 0 ? 1 : -1;
                    k.r = d > reach - 40; k.l = d < -(reach - 40);
                    k.attack = std::fabs(d) < reach && P.cool <= 0;
                } else k.r = !e;
                k.jump = BS.st == B_STRIKE && P.on && P.x > 3250;
                if (G.banner > 1) shoot("start");
                if (BS.st == B_RAISE && BS.tm > .5f) shoot("boss");
                if (cur && cur->born > 1.1f && !seen) { seen = 1; shoot("monster"); }
            } else if (!G.memSeen) {
                if (std::fabs(P.x - MEMX) > 60) k.r = P.x < MEMX, k.l = P.x > MEMX;
                else if (P.on) { if (phase == 5) { phase = 8; wait = 40; } else if (phase == 8) { shoot("memory_near"); phase = 9; wait = 2; } else b.tri = true; }
            } else {
                if (phase == 9) { phase = 10; wait = 90; }
                else if (phase == 10) { if (look("cleared")) press(b.start); }
            }
        }
        return true;
    }
} bot;
