#include "cube.h"

int botclientskill = 2;

extern vector<char> *bootclientlog;
extern Texture *notexture, *noworldtexture;
extern ENetPeer *curpeer, *connpeer;
extern void connectserv_(const char *servername, int serverport = 0, const char *password = NULL, int role = CR_DEFAULT);
extern void renderscores(void *menu, bool init);
extern void *scoremenu, *kickmenu, *banmenu, *forceteammenu, *giveadminmenu, *docmenu, *applymenu, *downloaddemomenu, *servmenu, *searchmenu, *serverinfomenu;

static bool askslot(ENetSocket sock, ENetAddress &addr)
{
    uchar data[MAXTRANS];
    ENetBuffer buf;
    ENetAddress from;
    buf.data = data;
    buf.dataLength = sizeof(data);
    while(enet_socket_receive(sock, &from, &buf, 1) > 0) buf.dataLength = sizeof(data);
    ucharbuf q(data, sizeof(data));
    putint(q, 1);
    putint(q, EXTPING_BOTSLOT);
    buf.dataLength = q.length();
    if(enet_socket_send(sock, &addr, &buf, 1) <= 0) return false;
    enet_uint32 events = ENET_SOCKET_WAIT_RECEIVE;
    if(enet_socket_wait(sock, &events, 500) < 0 || !(events & ENET_SOCKET_WAIT_RECEIVE)) return false;
    buf.dataLength = sizeof(data);
    int len = enet_socket_receive(sock, &from, &buf, 1);
    if(len <= 0) return false;
    ucharbuf p(data, len);
    string text;
    getint(p);
    getint(p);
    if(getint(p) != VITA_PROTOCOL_VERSION) return false;
    loopi(3) getint(p);
    loopi(2) getstring(text, p);
    loopi(2) getint(p);
    return getint(p) == EXTPING_BOTSLOT && getint(p) == 1;
}

int botclientmain(int argc, char **argv)
{
    static const char *names[] = { "Ferrugem", "Sombra", "Trovao", "Faisca", "Granito", "Lobo", "Corvo", "Pantera", "Brasa", "Vulto", "Falcao", "Tigre", "Zarolho", "Bigode", "Pimenta", "Parafuso" };
    const int numnames = sizeof(names) / sizeof(names[0]);
    int index = argc > 1 ? clamp(atoi(argv[1]), 0, 3) : 0, port = argc > 2 ? atoi(argv[2]) : CUBE_DEFAULT_SERVER_PORT;
    if(argc > 3) botclientskill = clamp(atoi(argv[3]), 0, 4);
    setlocale(LC_ALL, "POSIX");
    DELETEP(bootclientlog);
    extern int clientloglinesremaining;
    clientloglinesremaining = getenv("BOTLOG") ? 100000 : 0;
    entropy_init(time(NULL) + index * 7919 + (uint)(size_t)&index);
    srand(time(NULL) + index * 7919);

    if(enet_initialize() < 0) return 1;
    ENetSocket sock = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
    if(sock == ENET_SOCKET_NULL) return 1;
    enet_socket_set_option(sock, ENET_SOCKOPT_NONBLOCK, 1);
    ENetAddress info;
    enet_address_set_host(&info, "127.0.0.1");
    info.port = CUBE_SERVINFO_PORT(port);
    enet_time_set(0);
    while(!getenv("BOTHUMAN") && !askslot(sock, info)) SDL_Delay(900 + rnd(300));
    enet_socket_destroy(sock);

    static Texture blank;
    static char blankname[] = "";
    blank.name = blankname;
    blank.xs = blank.ys = 64;
    notexture = noworldtexture = &blank;
    pushscontext(IEXC_CFG);
    empty_world(7, true);
    scoremenu = addmenu("score", "columns", false, renderscores, NULL, false, true);
    servmenu = addmenu("server");
    searchmenu = addmenu("search");
    serverinfomenu = addmenu("serverinfo");
    kickmenu = addmenu("kick player");
    banmenu = addmenu("ban player");
    forceteammenu = addmenu("force team");
    giveadminmenu = addmenu("give admin");
    docmenu = addmenu("reference");
    applymenu = addmenu("apply");
    downloaddemomenu = addmenu("Download demo");
    execfile("config/mapmodelattributes.cfg");
    exec("config/scripts.cfg");

    defformatstring(name)("BOT_%s", names[(rnd(numnames / 4) * 4 + index) % numnames]);
    copystring(player1->name, name, MAXNAMELEN + 1);
    player1->team = TEAM_SPECT;
    extern bool sendmapidenttoserver;
    sendmapidenttoserver = false;
    connectserv_("127.0.0.1", port);
    int start = SDL_GetTicks();
    while(curpeer || connpeer)
    {
        SDL_Delay(12);
        int millis = SDL_GetTicks() - start;
        if(millis <= totalmillis) continue;
        int elapsed = millis - totalmillis;
        curtime = ispaused ? 0 : elapsed;
        lastmillis += curtime;
        totalmillis = millis;
        updateworld(curtime, lastmillis);
    }
    enet_deinitialize();
    fflush(stdout);
    _exit(0);
}
