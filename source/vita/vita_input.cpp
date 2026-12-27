#include "cube.h"
#include <psp2/ctrl.h>
#include <psp2/touch.h>

VARP(stickdeadzone, 0, 30, 120);
VARP(sticksensitivity, 10, 100, 1000);
VARP(leftstick, 0, 1, 1);
VARP(rightstick, 0, 0, 1);
VARP(dpadmove, 0, 1, 1);
VARP(touchmenus, 0, 1, 1);

extern bool vita_touching();
extern bool vita_touchaim(const SceTouchData &t, int elapsed, float &yaw, float &pitch);
extern gmenu *curmenu;
extern bool saycommandon;
extern textinputbuffer cmdline;
extern float sensitivity, sensitivityscale;
extern int invmouse;

struct padbutton { unsigned mask; int menukey, gamekey, altkey, combokey; int held, repeatat; bool down; };

static padbutton buttons[] =
{
    { SCE_CTRL_UP,       SDLK_UP,       SDLK_UP,                SDLK_g, SDLK_F1 },
    { SCE_CTRL_DOWN,     SDLK_DOWN,     SDLK_DOWN,              SDLK_4, SDLK_F2 },
    { SCE_CTRL_LEFT,     SDLK_LEFT,     SDLK_LEFT,              SDLK_q, SDLK_v },
    { SCE_CTRL_RIGHT,    SDLK_RIGHT,    SDLK_RIGHT,             SDLK_v, SDLK_t },
    { SCE_CTRL_CROSS,    SDLK_RETURN,   SDLK_SPACE,             0,      0 },
    { SCE_CTRL_CIRCLE,   SDLK_ESCAPE,   SDLK_LSHIFT,            0,      SDLK_y },
    { SCE_CTRL_SQUARE,   SDLK_F5,       SDLK_r,                 0,      SDLK_BACKSPACE },
    { SCE_CTRL_TRIANGLE, SDLK_F1,       SDL_AC_BUTTON_WHEELUP,  0,      SDLK_LALT },
    { SCE_CTRL_START,    SDLK_ESCAPE,   SDLK_ESCAPE,            0,      0 },
    { SCE_CTRL_SELECT,   0,             SDLK_TAB,               0,      0 },
    { SCE_CTRL_LTRIGGER, SDLK_PAGEUP,   SDL_AC_BUTTON_RIGHT,    0,      0 },
    { SCE_CTRL_RTRIGGER, SDLK_PAGEDOWN, SDL_AC_BUTTON_LEFT,     0,      0 },
};

enum { NUMBUTTONS = sizeof(buttons) / sizeof(buttons[0]), REPEATDELAY = 400, REPEATRATE = 90, TAPMOVE = 40, SWIPE = 160 };

static bool movement[4];
static const int movekeys[4] = { SDLK_w, SDLK_s, SDLK_a, SDLK_d };

static void sendkey(int code, bool down)
{
    keypress(code, 0, down, KMOD_NONE);
}

static void movekey(int i, bool want)
{
    if(movement[i] == want) return;
    movement[i] = want;
    sendkey(movekeys[i], want);
}

void vita_releaseinput()
{
    loopi(NUMBUTTONS) if(buttons[i].held)
    {
        int key = buttons[i].held;
        buttons[i].held = 0;
        sendkey(key, false);
    }
    loopi(4) movekey(i, false);
}

static float axis(int raw)
{
    float v = raw - 127.5f, a = fabs(v) - stickdeadzone;
    if(a <= 0) return 0;
    a = min(a / (127.5f - stickdeadzone), 1.0f);
    return v < 0 ? -a : a;
}

static void menutextdone(const char *text)
{
    if(!text) return;
    vita_setmenutext(text);
    sendkey(SDLK_RETURN, true);
    sendkey(SDLK_RETURN, false);
}

static bool editmenutext()
{
    const char *label, *value;
    int maxlen;
    bool password;
    return vita_menutext(label, value, maxlen, password) && vita_imeopen(label, value, maxlen, password, menutextdone);
}

static void consoledone(const char *text)
{
    if(!saycommandon) return;
    if(text)
    {
        copystring(cmdline.buf, text);
        cmdline.pos = -1;
        sendkey(SDLK_RETURN, false);
    }
    else
    {
        sendkey(SDLK_ESCAPE, true);
        sendkey(SDLK_ESCAPE, false);
    }
}

static void checkconsole()
{
    static bool seen = false;
    if(saycommandon && !seen && !vita_imeopen("AssaultCube", cmdline.buf, MAXSTRLEN - 1, false, consoledone)) consoledone(NULL);
    seen = saycommandon;
}

static void checktouch(bool menu, int elapsed, float &yaw, float &pitch)
{
    static bool touching = false, moved = false;
    static int startx = 0, starty = 0, lasty = 0;
    SceTouchData t;
    memset(&t, 0, sizeof(t));
    if(sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1) < 0) return;
    float dx = 0, dy = 0;
    if(vita_touchaim(t, elapsed, dx, dy) && !menu) { yaw = dx; pitch = dy; }
    if(!menu || !touchmenus) { touching = t.reportNum > 0; moved = true; return; }
    if(t.reportNum > 0)
    {
        int x = t.report[0].x, y = t.report[0].y;
        if(!touching) { touching = true; moved = false; startx = x; starty = lasty = y; }
        if(abs(x - startx) > TAPMOVE || abs(y - starty) > TAPMOVE) moved = true;
        lasty = y;
        return;
    }
    if(!touching) return;
    touching = false;
    if(moved)
    {
        if(startx >= 0 && abs(lasty - starty) > SWIPE) vita_menupage(lasty < starty ? 1 : -1);
        return;
    }
    int key = vita_menutap(startx / 1920.0f, starty / 1088.0f);
    if(!key || (key == SDLK_RETURN && editmenutext())) return;
    sendkey(key, true);
    sendkey(key, false);
}

bool vita_anybutton()
{
    SceCtrlData pad;
    memset(&pad, 0, sizeof(pad));
    SceTouchData t;
    memset(&t, 0, sizeof(t));
    if(sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1) >= 0 && t.reportNum > 0) return true;
    return sceCtrlPeekBufferPositive(0, &pad, 1) >= 0 && pad.buttons != 0;
}

bool vita_abortpressed()
{
    SceCtrlData pad;
    memset(&pad, 0, sizeof(pad));
    if(sceCtrlPeekBufferPositive(0, &pad, 1) < 0 || !(pad.buttons & SCE_CTRL_CIRCLE)) return false;
    loopi(NUMBUTTONS) if(buttons[i].mask == SCE_CTRL_CIRCLE)
    {
        if(buttons[i].down) return false;
        buttons[i].down = true;
    }
    return true;
}

void vita_checkinput()
{
    static int lasttime = 0;
    static float restx = 0, resty = 0;

    SceCtrlData pad;
    memset(&pad, 0, sizeof(pad));
    if(sceCtrlPeekBufferPositive(0, &pad, 1) < 0) return;
    int now = SDL_GetTicks(), elapsed = clamp(now - lasttime, 0, 100);
    lasttime = now;
    float tx = 0, ty = 0;
    entropy_add_byte(pad.lx ^ pad.ly ^ pad.rx ^ pad.ry ^ now);

    vita_netupdate();
    vita_imeupdate();
    if(!vita_imeactive()) checkconsole();
    if(vita_imeactive())
    {
        loopi(NUMBUTTONS) buttons[i].down = (pad.buttons & buttons[i].mask) != 0;
        checktouch(false, elapsed, tx, ty);
        return;
    }

    if(vita_benchactive())
    {
        extern void vita_bench();
        bool stop = (pad.buttons & SCE_CTRL_START) != 0, wasdown = buttons[8].down;
        loopi(NUMBUTTONS) buttons[i].down = (pad.buttons & buttons[i].mask) != 0;
        if(stop && !wasdown) vita_bench();
        return;
    }

    loopi(NUMBUTTONS)
    {
        padbutton &b = buttons[i];
        bool down = (pad.buttons & b.mask) != 0, was = b.down, menu = curmenu && curmenu->allowinput, capture = vita_menucapture();
        b.down = down;
        if(down && !was)
        {
            if(menu && !capture)
            {
                if(b.menukey == SDLK_RETURN && editmenutext()) return;
                b.held = b.menukey;
            }
            else if(!capture && b.combokey && (pad.buttons & SCE_CTRL_SELECT)) b.held = b.combokey;
            else b.held = i < 4 && !dpadmove ? b.altkey : b.gamekey;
            b.repeatat = now + REPEATDELAY;
            if(b.held) sendkey(b.held, true);
        }
        else if(!down && b.held)
        {
            int key = b.held;
            b.held = 0;
            sendkey(key, false);
        }
        else if(down && menu && !capture && i < 4 && b.held == b.menukey && now >= b.repeatat)
        {
            b.repeatat = now + REPEATRATE;
            sendkey(b.held, true);
        }
        if(vita_imeactive()) return;
    }

    bool menu = curmenu && curmenu->allowinput;
    checktouch(menu, elapsed, tx, ty);
    menu = menu || (curmenu && curmenu->allowinput) || vita_imeactive();

    float lx = menu || !leftstick ? 0 : axis(pad.lx), ly = menu || !leftstick ? 0 : axis(pad.ly);
    movekey(0, ly < -0.15f);
    movekey(1, ly > 0.15f);
    movekey(2, lx < -0.15f);
    movekey(3, lx > 0.15f);

    if(menu) return;
    float rx = rightstick ? axis(pad.rx) : 0, ry = rightstick ? axis(pad.ry) : 0;
    float turn = elapsed * sticksensitivity / 50.0f, flip = invmouse ? -1 : 1;
    float assist = updateaimassist(elapsed, vita_touching() || rx || ry, tx + rx * fabs(rx) * turn, (ty + ry * fabs(ry) * turn) * flip);
    if(rx || ry || tx || ty)
    {
        float stick = turn * assist;
        float touch = 33.0f * sensitivityscale / sensitivity * assist;
        restx += rx * fabs(rx) * stick + tx * touch;
        resty += ry * fabs(ry) * stick + ty * touch;
    }
    int ix = (int)restx, iy = (int)resty;
    restx -= ix;
    resty -= iy;
    if(ix || iy) mousemove(ix, iy);
}
