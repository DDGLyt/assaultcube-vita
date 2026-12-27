#include "cube.h"
#include "bot/bot.h"

#define BENCHFILE VITA_HOMEDIR "/desempenho.txt"

enum { B_OFF = 0, B_NEXT, B_LOADING, B_WARMUP, B_MEASURE };
enum { WARMUP = 6000000, MEASURE = 30000000, LOADTIMEOUT = 90000000, BINS = 1000, BINUS = 250, NUMBOTS = 7 };

static const char *benchmaps[] = { "ac_arabian", "ac_gothic", "ac_industrial", "ac_kazemat", "ac_outpost", "ac_rattrap", "ac_snow", "ac_terros" };
static const char *sections[VT_NUM] = { "logica", "mundo", "modelos", "efeitos", "hud", "ecra" };

static int state = B_OFF, mapindex = 0, frames = 0, slow = 0, worst = 0, bins[BINS];
static long long elapsed = 0, sums[VT_NUM];
static vector<char *> lines;
static void *benchmenu = NULL;

extern int vsync, maxfps;
static int oldmaxfps = 0;

bool vita_benchactive() { return state != B_OFF; }

static void out(const char *s, ...)
{
    defvformatstring(l, s, s);
    lines.add(newstring(l));
    clientlogf("teste: %s", l);
    FILE *f = fopen(BENCHFILE, "a");
    if(!f) return;
    fprintf(f, "%s\n", l);
    fclose(f);
}

static float percentile(int permille)
{
    int want = frames * permille / 1000, n = 0;
    loopi(BINS) if((n += bins[i]) > want) return (i + 1) * BINUS / 1000.0f;
    return BINS * BINUS / 1000.0f;
}

static void report()
{
    if(!frames) return;
    out("%s: media %.1f fps, 1%% pior %.1f fps, pior fotograma %.0f ms", benchmaps[mapindex],
        frames * 1e6f / elapsed, 1000.0f / percentile(990), worst / 1000.0f);
    out("  abaixo de 30 fps: %.1f%% dos fotogramas (%d bots)", slow * 100.0f / frames, bots.length());
    string s = " ";
    loopi(VT_NUM) concatformatstring(s, " %s %.1f", sections[i], sums[i] / 1000.0f / frames);
    out("%s (ms)", s);
    vita_logmem();
}

static void finish(const char *why)
{
    state = B_OFF;
    maxfps = oldmaxfps;
    SDL_GL_SetSwapInterval(vsync ? 1 : 0);
    player1->move = 0;
    if(m_botmode) execute("kickallbots");
    if(why) out("%s", why);
    if(!benchmenu) benchmenu = addmenu("vita benchmark", "Performance test results");
    menureset(benchmenu);
    loopv(lines) menuitemmanual(benchmenu, lines[i]);
    menuitemmanual(benchmenu, (char *)"");
    menuitemmanual(benchmenu, (char *)"Saved to " BENCHFILE);
    closemenu(NULL);
    showmenu("vita benchmark");
}

static void progress(int left)
{
    static int shown = -1;
    left = (left + 4999999) / 5000000 * 5;
    if(left == shown) return;
    shown = left;
    hudoutf("performance test: map %d of %d, %d seconds left (START stops it)", mapindex + 1, int(sizeof(benchmaps) / sizeof(benchmaps[0])), left);
}

static void nextmap()
{
    closemenu(NULL);
    if(m_botmode) execute("kickallbots");
    defformatstring(cmd)("addOnLoadOnce [ kickallbots; addnbot %d random good; mode 0 ]; mode 8; map %s 10", NUMBOTS, benchmaps[mapindex]);
    execute(cmd);
    state = B_LOADING;
    elapsed = 0;
}

void vita_bench()
{
    if(state != B_OFF) { finish("interrompido"); return; }
    if(multiplayer(NULL) || watchingdemo || editmode) { conoutf("\f3the performance test only runs in singleplayer"); return; }
    if(benchmenu) menureset(benchmenu);
    lines.deletearrays();
    out("AssaultCube Vita " VITA_BUILD ", %dx%d", screenw, screenh);
    oldmaxfps = maxfps;
    maxfps = 0;
    SDL_GL_SetSwapInterval(0);
    mapindex = 0;
    state = B_NEXT;
}
COMMANDN(vitabench, vita_bench, "");

void vita_benchupdate(const int *times)
{
    if(state == B_OFF) return;
    if(state == B_NEXT) { nextmap(); return; }
    int total = 0;
    loopi(VT_NUM) total += times[i];
    vita_keepawake();

    if(state == B_LOADING)
    {
        elapsed += total;
        if(!strcmp(behindpath(getclientmap()), benchmaps[mapindex]) && bots.length() && player1->state == CS_ALIVE) { state = B_WARMUP; elapsed = 0; }
        else if(elapsed > LOADTIMEOUT) { finish("o mapa nao arrancou"); return; }
        return;
    }
    if(multiplayer(NULL)) { finish("interrompido"); return; }

    player1->move = 1;
    player1->yaw += total * 45e-6f;
    if(player1->yaw >= 360) player1->yaw -= 360;
    player1->pitch = 0;
    if(player1->state == CS_DEAD) tryrespawn();

    elapsed += total;
    progress(state == B_WARMUP ? int(WARMUP - elapsed) + MEASURE : int(MEASURE - elapsed));
    if(state == B_WARMUP)
    {
        if(elapsed < WARMUP) return;
        state = B_MEASURE;
        elapsed = frames = slow = worst = 0;
        memset(bins, 0, sizeof(bins));
        memset(sums, 0, sizeof(sums));
        return;
    }
    frames++;
    if(total > 33400) slow++;
    worst = max(worst, total);
    bins[min(total / BINUS, BINS - 1)]++;
    loopi(VT_NUM) sums[i] += times[i];
    if(elapsed < MEASURE) return;
    report();
    if(++mapindex < int(sizeof(benchmaps) / sizeof(benchmaps[0]))) state = B_NEXT;
    else finish(NULL);
}
