#pragma once

#include "webgl.h"

extern int menuscale, hudtextscale;
extern void web_boot();
extern void web_checkinput();
extern bool web_mousebutton(int button, bool down);
extern void web_quit();
extern void web_mapstarted();
extern void web_startname();
extern void web_named(const char *name);
extern void web_netlost();
extern "C" int web_netclosed();
extern void web_fatal(const char *msg);
extern void web_sleep(int ms);

extern bool vita_menucapture();
extern bool menuwantsmouse();
extern int vita_menutap(float x, float y);
extern bool web_menuhover(float x, float y);
