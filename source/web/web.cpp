// browser version: mouse, pause and saved profile

#include "cube.h"
#include <emscripten.h>
#include <emscripten/html5.h>

VARP(webpause, 0, 1, 1);

static bool locked = false, waslocked = false;
static float mousex = 0, mousey = 0;
static int movex = 0, movey = 0;
static bool moved = false;
static int lastsave = 0, mapstart = 0;
static bool dirty = false, hidden_ = false;

EM_JS(void, js_wantlock, (int want), { Module.wantLock(want); });
EM_JS(void, js_limiter, (), {
    const c = AL.currentCtx;
    if(!c) return;
    const l = c.audioCtx.createDynamicsCompressor();
    l.threshold.value = -9; l.knee.value = 6; l.ratio.value = 20; l.attack.value = 0.002; l.release.value = 0.15;
    const g = c.audioCtx.createGain();
    g.gain.value = 0.8;
    c.gain.disconnect();
    c.gain.connect(l).connect(g).connect(c.audioCtx.destination);
    Module.saida = g;
});
EM_JS(void, js_name, (char *buf, int size), { stringToUTF8(Module.nome || "", buf, size); });
EM_JS(void, js_named, (const char *name), { Module.nomeMudou(UTF8ToString(name)); });
EM_JS(void, js_syncprofile, (), { Module.syncProfile(); });
EM_JS(void, js_message, (const char *msg, int fatal), { Module.gameOver(UTF8ToString(msg), fatal); });

static EM_BOOL onmove(int type, const EmscriptenMouseEvent *e, void *)
{
    if(locked) { if(type == EMSCRIPTEN_EVENT_MOUSEMOVE) movex += e->movementX, movey += e->movementY; }
    else
    {
        double w = 1, h = 1;
        emscripten_get_element_css_size("#canvas", &w, &h);
        mousex = e->targetX / float(max(w, 1.0));
        mousey = e->targetY / float(max(h, 1.0));
        moved = true;
    }
    return EM_FALSE;
}

static EM_BOOL onlock(int type, const EmscriptenPointerlockChangeEvent *e, void *)
{
    locked = e->isActive;
    movex = movey = 0;
    return EM_FALSE;
}

static EM_BOOL onhide(int type, const EmscriptenVisibilityChangeEvent *e, void *)
{
    if(e->hidden) hidden_ = true;
    return EM_FALSE;
}

void web_boot()
{
    SDL_SetHint("SDL_EMSCRIPTEN_ASYNCIFY", "0");
    emscripten_set_mousemove_callback("#canvas", NULL, EM_FALSE, onmove);
    emscripten_set_mousedown_callback("#canvas", NULL, EM_FALSE, onmove);
    emscripten_set_pointerlockchange_callback(EMSCRIPTEN_EVENT_TARGET_DOCUMENT, NULL, EM_FALSE, onlock);
    emscripten_set_visibilitychange_callback(NULL, EM_FALSE, onhide);
}

extern void newname(const char *name);

void web_named(const char *name) { js_named(name); }

void web_startname()
{
    string name;
    js_name(name, sizeof(name));
    if(name[0]) newname(name);
}

void web_mapstarted() { mapstart = max(lastmillis, 1); }

extern void gameframe();

extern "C" EMSCRIPTEN_KEEPALIVE void web_tick() // keeps an online game alive while the page is hidden
{
    if(multiplayer(NULL)) gameframe();
}

void web_sleep(int ms) { emscripten_sleep(ms); }

static void saveprofile()
{
    extern void writecfg();
    extern void savehistory();
    writecfg();
    savehistory();
    entropy_save();
    js_syncprofile();
    lastsave = totalmillis;
    dirty = false;
}

static void checksize()
{
    extern SDL_Window *screen;
    extern int scr_w, scr_h;
    double w = 0, h = 0;
    emscripten_get_element_css_size("#canvas", &w, &h);
    double scale = emscripten_get_device_pixel_ratio();
    if(w * scale > 2560) scale = 2560 / w;
    int neww = max(int(w * scale + 0.5), 320), newh = max(int(h * scale + 0.5), 240), curw = 0, curh = 0;
    SDL_GetWindowSize(screen, &curw, &curh);
    if(w < 1 || h < 1 || (neww == curw && newh == curh)) return;
    scr_w = neww;
    scr_h = newh;
    SDL_SetWindowSize(screen, neww, newh);
}

static bool inmenu() { return menuwantsmouse(); }

void web_checkinput()
{
    static int lastwant = -1;
    static bool limited = false;
    if(!limited) { limited = true; js_limiter(); }
    checksize();
    if(web_netclosed()) web_netlost();
    bool menu = inmenu();
    int want = !menu;
    if(waslocked && !locked && want)
    {
        showmenu("main");
        menu = true;
        want = 0;
    }
    waslocked = locked;
    if(want != lastwant) js_wantlock(lastwant = want);

    if(menu)
    {
        dirty = true;
        if(moved) web_menuhover(mousex, mousey);
    }
    else if(locked && (movex || movey)) mousemove(movex, movey);
    moved = false;
    movex = movey = 0;

    extern int paused;
    paused = webpause && !multiplayer(NULL) && mapstart && lastmillis - mapstart > 1000 && (menu || !locked);

    if((dirty && !menu && totalmillis - lastsave > 5000) || hidden_)
    {
        hidden_ = false;
        saveprofile();
    }
}

bool web_mousebutton(int button, bool down)
{
    static bool swallowup = false;
    if(inmenu())
    {
        if(button == SDL_BUTTON_LEFT && !vita_menucapture())
        {
            if(down)
            {
                int key = vita_menutap(mousex, mousey);
                if(key) { keypress(key, 0, true); keypress(key, 0, false); }
            }
            return true;
        }
        if(button == SDL_BUTTON_RIGHT && !vita_menucapture())
        {
            keypress(SDLK_ESCAPE, 0, down);
            return true;
        }
        return false;
    }
    if(!locked) { if(down) swallowup = true; return down; }
    if(!down && swallowup) { swallowup = false; return true; }
    return false;
}

void web_quit()
{
    js_syncprofile();
    js_message("", 0);
    emscripten_cancel_main_loop();
}

void web_fatal(const char *msg)
{
    js_message(msg, 1);
    emscripten_force_exit(EXIT_FAILURE);
}
