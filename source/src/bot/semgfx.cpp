#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

#ifdef _WIN32
#define IMPORTADA(n) void *imp_##n asm("__imp_" #n) = (void *)n;
#else
#define IMPORTADA(n)
#endif
#define NADA(n) long long n() { return 0; } IMPORTADA(n)
#define TEXTO(n) const char *n() { return ""; } IMPORTADA(n)

struct semaforo { std::mutex m; std::condition_variable c; unsigned n; };
struct fio { std::thread t; int res; };
static const auto inicio = std::chrono::steady_clock::now();

extern "C"
{
unsigned SDL_GetTicks() { return (unsigned)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - inicio).count(); }
void SDL_Delay(unsigned ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
unsigned long SDL_ThreadID() { return (unsigned long)std::hash<std::thread::id>()(std::this_thread::get_id()); }
void *SDL_CreateSemaphore(unsigned n) { semaforo *s = new semaforo; s->n = n; return s; }
void SDL_DestroySemaphore(void *p) { delete (semaforo *)p; }
int SDL_SemWait(void *p) { semaforo *s = (semaforo *)p; std::unique_lock<std::mutex> l(s->m); s->c.wait(l, [s] { return s->n > 0; }); s->n--; return 0; }
int SDL_SemWaitTimeout(void *p, unsigned ms) { semaforo *s = (semaforo *)p; std::unique_lock<std::mutex> l(s->m); if(!s->c.wait_for(l, std::chrono::milliseconds(ms), [s] { return s->n > 0; })) return 1; s->n--; return 0; }
int SDL_SemTryWait(void *p) { return SDL_SemWaitTimeout(p, 0); }
int SDL_SemPost(void *p) { semaforo *s = (semaforo *)p; { std::lock_guard<std::mutex> l(s->m); s->n++; } s->c.notify_one(); return 0; }
unsigned SDL_SemValue(void *p) { semaforo *s = (semaforo *)p; std::lock_guard<std::mutex> l(s->m); return s->n; }
void *SDL_CreateThread(int (*fn)(void *), const char *, void *data) { fio *f = new fio; f->res = 0; f->t = std::thread([f, fn, data] { f->res = fn(data); }); return f; }
void SDL_WaitThread(void *p, int *res) { fio *f = (fio *)p; if(!f) return; if(f->t.joinable()) f->t.join(); if(res) *res = f->res; delete f; }
void SDL_DetachThread(void *p) { if(p) ((fio *)p)->t.detach(); }
TEXTO(SDL_GetError)
TEXTO(SDL_GetScancodeName)
TEXTO(glGetString)
TEXTO(alGetString)
TEXTO(alcGetString)
#include "semgfx_lista.h"
}
