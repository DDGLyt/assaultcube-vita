#pragma once

#ifdef __cplusplus

#define VITA_HOMEDIR "ux0:data/assaultcube"

enum { VT_LOGIC = 0, VT_WORLD, VT_MODELS, VT_EFFECTS, VT_HUD, VT_SWAP, VT_NUM };

extern int menuscale, hudtextscale;
extern void vita_boot();
extern void vita_log(const char *line);
extern void vita_logmem();
extern int vita_freevram();
extern void vita_message(const char *title, const char *msg);
extern void vita_exit(int code);
extern void vita_checkinput();
extern void vita_releaseinput();
extern void vita_keepawake();
extern void vita_beginframe();
extern void vita_mark(int section);
extern bool vita_drawlistfull();
extern void vita_endframe(float fps);

extern bool vita_benchactive();
extern void vita_benchupdate(const int *times);

extern bool vita_imeactive();
extern bool vita_imeopen(const char *title, const char *text, int maxlen, bool password, void (*done)(const char *text));
extern void vita_imeupdate();

extern void vita_random(unsigned char *pool, int len);
extern void vita_netinit();
extern void vita_netupdate();
extern bool vita_netbegin(const char *host, int port, const char *password, int role);
extern void vita_connectionlost(const char *why);
extern bool vita_connecting();
extern void vita_dropconnection();
extern void vita_closepings();
extern bool vita_abortpressed();

extern bool vita_menucapture();
extern bool vita_menutext(const char *&label, const char *&value, int &maxlen, bool &password);
extern void vita_setmenutext(const char *text);
extern int vita_menutap(float x, float y);
extern void vita_menupage(int dir);

extern "C" void glGenerateMipmap(unsigned int target);

#endif
