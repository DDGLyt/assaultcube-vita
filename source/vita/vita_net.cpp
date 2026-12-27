#include "cube.h"
#include <psp2/kernel/threadmgr.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/power.h>
#include <psp2/sysmodule.h>

enum { POLLRATE = 1000, LOGRATE = 10000, WIFIGRACE = 8000, WAITLIMIT = 30000 };

extern void connectserv_(const char *servername, int serverport, const char *password, int role);
extern gmenu *curmenu;

static struct { bool valid, lan; string host, password; int port, role; } target;
static volatile int resumed = 0;
static bool online = true, waiting = false;
static int lastpoll = 0, lastlog = 0, offlinesince = 0, waitsince = 0;

static int powercallback(int, int, int event, void *)
{
    if(event & (SCE_POWER_CB_SYSTEM_RESUMING | SCE_POWER_CB_SYSTEM_RESUME)) resumed = 1;
    return 0;
}

static int powerthread(SceSize, void *)
{
    int cb = sceKernelCreateCallback("ac_power", 0, powercallback, NULL);
    if(cb >= 0) scePowerRegisterCallback(cb);
    for(;;) sceKernelDelayThreadCB(1000000);
    return 0;
}

void vita_netinit()
{
    static char mem[1024 * 1024];
    SceNetInitParam p;
    memset(&p, 0, sizeof p);
    p.memory = mem;
    p.size = sizeof mem;
    int m = sceSysmoduleLoadModule(SCE_SYSMODULE_NET), n = sceNetInit(&p), c = sceNetCtlInit();
    int t = sceKernelCreateThread("ac_power", powerthread, 0x10000100, 0x1000, 0, 0, NULL);
    if(t >= 0) sceKernelStartThread(t, 0, NULL);
    defformatstring(buf)("rede: modulo 0x%08X, sceNetInit 0x%08X, sceNetCtlInit 0x%08X, energia 0x%08X", m, n, c, t);
    vita_log(buf);
}

static bool pollonline()
{
    int state = 0;
    return sceNetCtlInetGetState(&state) < 0 || state == SCE_NETCTL_STATE_CONNECTED;
}

static void waitforwifi()
{
    waiting = true;
    waitsince = totalmillis;
    hudoutf("\f3no Wi-Fi connection, waiting for it... (circle to cancel)");
}

bool vita_netbegin(const char *host, int port, const char *password, int role)
{
    target.lan = host == NULL;
    copystring(target.host, host ? host : "");
    copystring(target.password, password ? password : "");
    target.port = port;
    target.role = role;
    target.valid = true;
    waiting = false;
    online = pollonline();
    if(online) return true;
    waitforwifi();
    return false;
}

void vita_reconnect()
{
    if(!target.valid) { conoutf("\f3there is no server to reconnect to"); return; }
    string host, password;
    copystring(host, target.host);
    copystring(password, target.password);
    connectserv_(target.lan ? NULL : host, target.port, password, target.role);
}
COMMANDN(vitareconnect, vita_reconnect, "");

void vita_connectionlost(const char *why)
{
    hudoutf("\f3connection lost: %s", why);
    closemenu(NULL);
    showmenu("connection lost");
}

static void checkresume()
{
    static int lastresume = 0;
    if(!resumed) return;
    resumed = 0;
    bool repeated = lastresume && totalmillis - lastresume < 3000; // the system sends more than one event
    lastresume = max(totalmillis, 1);
    if(repeated) return;
    bool playing = curpeer != NULL, connecting = vita_connecting();
    clientlogf("rede: consola retomada%s", playing ? " durante um jogo" : "");
    vita_dropconnection();
    if(playing) vita_connectionlost("the console was suspended");
    else if(connecting) hudoutf("\f3connection attempt cancelled");
    lastpoll = 0;
}

static void checkwifi()
{
    bool was = online;
    online = pollonline();
    if(was != online) clientlogf("rede: Wi-Fi %s", online ? "ligado" : "desligado");
    bool inuse = curpeer || vita_connecting();
    if(online)
    {
        if(offlinesince && inuse) hudoutf("\f0Wi-Fi is back");
        offlinesince = 0;
        if(waiting) { waiting = false; vita_reconnect(); }
        return;
    }
    if(waiting && totalmillis - waitsince > WAITLIMIT)
    {
        waiting = false;
        hudoutf("\f3no Wi-Fi connection");
    }
    if(!inuse) { offlinesince = 0; return; }
    if(!offlinesince)
    {
        offlinesince = max(totalmillis, 1);
        hudoutf("\f3Wi-Fi lost, trying to recover...");
    }
    else if(totalmillis - offlinesince > WIFIGRACE)
    {
        offlinesince = 0;
        vita_dropconnection();
        vita_connectionlost("no Wi-Fi");
    }
}

void vita_netupdate()
{
    checkresume();
    if(waiting && vita_abortpressed())
    {
        waiting = false;
        hudoutf("\f3connection attempt cancelled");
    }
    if(!lastpoll || totalmillis - lastpoll >= POLLRATE)
    {
        lastpoll = max(totalmillis, 1);
        checkwifi();
    }
    if(totalmillis - lastlog < LOGRATE) return;
    lastlog = totalmillis;
    if(curpeer || (!curmenu && player1->state == CS_ALIVE)) vita_keepawake();
    if(curpeer) clientlogf("rede: ping %u ms, perda %.1f%%, %d jogadores", curpeer->roundTripTime,
        curpeer->packetLoss * 100.0f / ENET_PEER_PACKET_LOSS_SCALE, players.length() + 1);
}
