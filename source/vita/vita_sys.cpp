#include <vitaGL.h>
#include <SDL2/SDL_hints.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/rng.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>
#include <psp2/touch.h>
#include "font.h"
#include "vita.h"

int _newlib_heap_size_user = 160 * 1024 * 1024;
extern "C" { unsigned int sceUserMainThreadStackSize = 4 * 1024 * 1024; }

#define LOGFILE VITA_HOMEDIR "/vita.log"
#define OLDLOGFILE VITA_HOMEDIR "/vita_anterior.log"
#define MAXLOGSIZE (1024 * 1024)

static SceUID logfd = -1;
static int logsize = 0;
static uint32_t *msgfb = NULL;
static bool vglready = false;

void vita_log(const char *line)
{
    if(logfd < 0 || logsize > MAXLOGSIZE) return;
    char buf[1200];
    int n = snprintf(buf, sizeof buf, "[%8.2f] %s\n", sceKernelGetProcessTimeWide() / 1e6, line);
    if(n >= (int)sizeof buf) { n = sizeof buf - 1; buf[n - 1] = '\n'; }
    int w = sceIoWrite(logfd, buf, n);
    if(w > 0) logsize += w;
}

void vita_logmem()
{
    struct mallinfo mi = mallinfo();
    SceKernelFreeMemorySizeInfo k;
    memset(&k, 0, sizeof k);
    k.size = sizeof k;
    sceKernelGetFreeMemorySize(&k);
    char buf[256];
    int n = snprintf(buf, sizeof buf, "mem: heap %u/%u KB | sistema livre user %d cdram %d KB",
        (unsigned)mi.uordblks / 1024, (unsigned)_newlib_heap_size_user / 1024, k.size_user / 1024, k.size_cdram / 1024);
    if(vglready) snprintf(buf + n, sizeof buf - n, " | vgl livre vram %u ram %u phy %u KB",
        (unsigned)vglMemFree(VGL_MEM_VRAM) / 1024, (unsigned)vglMemFree(VGL_MEM_RAM) / 1024, (unsigned)vglMemFree(VGL_MEM_PHYCONT) / 1024);
    vita_log(buf);
}

int vita_freevram() { return vglMemFree(VGL_MEM_VRAM) / 1024; }

void vita_keepawake()
{
    sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
}

static uint64_t marktime = 0;
static int marks[VT_NUM];

void vita_beginframe()
{
    memset(marks, 0, sizeof marks);
    marktime = sceKernelGetProcessTimeWide();
}

static void checkdrawlist();

void vita_mark(int section)
{
    if(section == VT_HUD) checkdrawlist();
    uint64_t now = sceKernelGetProcessTimeWide();
    marks[section] += now - marktime;
    marktime = now;
}

extern "C" int frame_elem_purge_idx;
enum { DRAWLISTMAX = 14000 };

bool vita_drawlistfull() { return frame_elem_purge_idx >= DRAWLISTMAX; }

static void checkdrawlist()
{
    static int logged = 0;
    if(frame_elem_purge_idx <= logged + 500) return;
    logged = frame_elem_purge_idx;
    char buf[80];
    snprintf(buf, sizeof buf, "lista da vitaGL: maximo %d de 16384%s", logged, vita_drawlistfull() ? ", modelos cortados" : "");
    vita_log(buf);
}

void vita_endframe(float fps)
{
    static int sums[VT_NUM], frames = 0;
    vita_mark(VT_SWAP);
    for(int i = 0; i < VT_NUM; i++) sums[i] += marks[i];
    frames++;
    vita_benchupdate(marks);
    static uint64_t last = 0;
    static bool first = true;
    uint64_t now = sceKernelGetProcessTimeWide();
    if(!first && now - last < 10000000) return;
    char buf[160];
    float n = 1000.0f * frames;
    snprintf(buf, sizeof buf, first ? "primeiro ciclo" : "fps %.1f | ms: logica %.1f mundo %.1f modelos %.1f efeitos %.1f hud %.1f ecra %.1f", fps,
        sums[VT_LOGIC] / n, sums[VT_WORLD] / n, sums[VT_MODELS] / n, sums[VT_EFFECTS] / n, sums[VT_HUD] / n, sums[VT_SWAP] / n);
    memset(sums, 0, sizeof sums);
    frames = 0;
    first = false;
    last = now;
    vita_log(buf);
    vita_logmem();
}

void vita_exit(int code)
{
    vita_log(code ? "saida com erro" : "saida normal");
    if(logfd >= 0) sceIoClose(logfd);
    logfd = -1;
    sceKernelExitProcess(code);
}

enum { COLS = 48, ROWS = 14, LINEH = 34, CHARW = 18, MARGIN = 40 };

static int drawtext(const char *s, int row, uint32_t color)
{
    int col = 0;
    for(; *s && row < ROWS; s++)
    {
        unsigned char c = *s;
        if(c == '\n' || col >= COLS) { row++; col = 0; }
        if(c < 32 || c > 126 || row >= ROWS) continue;
        for(int x = 0; x < 15; x++)
            for(int y = 0; y < 21; y++)
                if(font5x7[c - 32][x / 3] >> (y / 3) & 1)
                    msgfb[(MARGIN + row * LINEH + y) * 960 + MARGIN + col * CHARW + x] = color;
        col++;
    }
    return row + 1;
}

void vita_message(const char *title, const char *msg)
{
    vita_log(title);
    vita_log(msg);
    if(!msgfb) return;
    for(int i = 0; i < 960 * 544; i++) msgfb[i] = 0xFF301810;
    int row = drawtext(title, 0, 0xFF60C0FF);
    drawtext(msg, row + 1, 0xFFFFFFFF);
    drawtext("START para sair", ROWS - 1, 0xFFC0C0C0);
    SceDisplayFrameBuf d;
    memset(&d, 0, sizeof d);
    d.size = sizeof d;
    d.base = msgfb;
    d.pitch = 960;
    d.width = 960;
    d.height = 544;
    SceCtrlData pad;
    do
    {
        sceDisplaySetFrameBuf(&d, SCE_DISPLAY_SETBUF_NEXTFRAME);
        sceKernelDelayThread(50000);
        memset(&pad, 0, sizeof pad);
        sceCtrlPeekBufferPositive(0, &pad, 1);
    } while(!(pad.buttons & SCE_CTRL_START));
}

static void checkshacccg()
{
    SceIoStat st;
    int a = sceIoGetstat("ur0:data/libshacccg.suprx", &st), b = sceIoGetstat("ur0:data/external/libshacccg.suprx", &st);
    char buf[128];
    snprintf(buf, sizeof buf, "libshacccg: ur0:data 0x%08X, ur0:data/external 0x%08X", a, b);
    vita_log(buf);
    if(a >= 0 || b >= 0) return;
    vita_message("FALTA O FICHEIRO libshacccg.suprx",
        "O AssaultCube precisa dele para desenhar.\nColoca-o em ur0:data/ e volta a abrir o jogo.");
    vita_exit(1);
}

void vita_random(unsigned char *pool, int len)
{
    unsigned char chunk[64];
    int failed = 0;
    for(int i = 0; i < len; i += sizeof chunk)
    {
        if(sceKernelGetRandomNumber(chunk, sizeof chunk) < 0) { failed++; continue; }
        for(int j = 0; j < (int)sizeof chunk && i + j < len; j++) pool[i + j] ^= chunk[j];
    }
    if(failed) vita_log("AVISO: o gerador aleatorio da consola falhou");
}

void vita_boot()
{
    sceIoMkdir("ux0:data", 0777);
    sceIoMkdir(VITA_HOMEDIR, 0777);
    sceIoRemove(OLDLOGFILE);
    sceIoRename(LOGFILE, OLDLOGFILE);
    logfd = sceIoOpen(LOGFILE, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
    vita_log("AssaultCube Vita " VITA_BUILD);

    SceUID mem = sceKernelAllocMemBlock("mensagem", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, 0x200000, NULL);
    if(mem < 0 || sceKernelGetMemBlockBase(mem, (void **)&msgfb) < 0) { msgfb = NULL; vita_log("sem memoria para o ecra de aviso"); }

    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
    checkshacccg();

    SDL_SetHint(SDL_HINT_THREAD_STACK_SIZE, "262144");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    vita_netinit();
    vita_logmem();
}

extern "C" GLboolean __real_vglInitExtended(int, int, int, int, SceGxmMultisampleMode);
// sdl2_vitagl asks for an empty pool, which leaves glBegin without memory
extern "C" GLboolean __wrap_vglInitExtended(int pool, int w, int h, int ram, SceGxmMultisampleMode msaa)
{
    GLboolean r = __real_vglInitExtended(pool ? pool : 4 * 1024 * 1024, w, h, ram > 24 * 1024 * 1024 ? ram : 24 * 1024 * 1024, msaa);
    vglready = true;
    vita_log("vitaGL iniciado");
    vita_logmem();
    return r;
}
