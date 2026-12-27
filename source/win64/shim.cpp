#include <windows.h>
extern "C" {
void* SDL_CreateSemaphore(unsigned v){return CreateSemaphoreA(0,v,0x7fffffff,0);}
void SDL_DestroySemaphore(void*s){CloseHandle(s);}
int SDL_SemWait(void*s){return WaitForSingleObject(s,INFINITE)==WAIT_OBJECT_0?0:-1;}
int SDL_SemTryWait(void*s){return WaitForSingleObject(s,0)==WAIT_OBJECT_0?0:1;}
int SDL_SemWaitTimeout(void*s,unsigned t){return WaitForSingleObject(s,t)==WAIT_OBJECT_0?0:1;}
int SDL_SemPost(void*s){return ReleaseSemaphore(s,1,0)?0:-1;}
unsigned SDL_SemValue(void*s){LONG c=0; if(WaitForSingleObject(s,0)!=WAIT_OBJECT_0)return 0; ReleaseSemaphore(s,1,&c); return c+1;}
struct T{int(*f)(void*);void*d;HANDLE h;};
static DWORD WINAPI go(void*p){T*t=(T*)p;return t->f(t->d);}
void* SDL_CreateThread(int(*f)(void*),const char*,void*d,void*,void*){T*t=new T{f,d,0};t->h=CreateThread(0,0,go,t,0,0);return t;}
void SDL_WaitThread(void*p,int*r){T*t=(T*)p;if(!t)return;WaitForSingleObject(t->h,INFINITE);DWORD c;GetExitCodeThread(t->h,&c);if(r)*r=c;CloseHandle(t->h);delete t;}
unsigned long SDL_ThreadID(){return GetCurrentThreadId();}
void SDL_Delay(unsigned t){Sleep(t);}
}
