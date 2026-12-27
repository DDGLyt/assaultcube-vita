#include <windows.h>
#include <stdio.h>
#include <string.h>

static LONG WINAPI report(EXCEPTION_POINTERS *e)
{
    static LONG once = 0;
    if(InterlockedExchange(&once, 1)) return EXCEPTION_EXECUTE_HANDLER;
    CreateDirectoryA("profile", NULL);
    FILE *f = fopen("profile/falha.txt", "w");
    if(f)
    {
        CONTEXT c = *e->ContextRecord;
        fprintf(f, "AssaultCube PC v" VITA_VERSION " %s\n%08lx", __DATE__ " " __TIME__, e->ExceptionRecord->ExceptionCode);
        for(DWORD i = 0; i < e->ExceptionRecord->NumberParameters && i < 2; i++) fprintf(f, " %llx", (unsigned long long)e->ExceptionRecord->ExceptionInformation[i]);
        fputc('\n', f);
        for(int i = 0; i < 48 && c.Rip; i++)
        {
            HMODULE m = NULL;
            char name[MAX_PATH] = "?";
            if(GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (char *)c.Rip, &m)) GetModuleFileNameA(m, name, MAX_PATH);
            char *s = strrchr(name, '\\');
            fprintf(f, "%s %llx\n", s ? s + 1 : name, (unsigned long long)c.Rip - (unsigned long long)m);
            fflush(f);
            DWORD64 base = 0, frame = 0;
            void *data = NULL;
            RUNTIME_FUNCTION *r = RtlLookupFunctionEntry(c.Rip, &base, NULL);
            if(r) RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, r, &c, &data, &frame, NULL);
            else if(!i && !IsBadReadPtr((void *)c.Rsp, 8)) { c.Rip = *(DWORD64 *)c.Rsp; c.Rsp += 8; }
            else break;
        }
        fclose(f);
    }
    ClipCursor(NULL);
    MessageBoxW(NULL, L"O jogo parou por causa de um erro. Os pormenores ficaram em profile\\falha.txt, na pasta do jogo.", L"AssaultCube", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
    return EXCEPTION_EXECUTE_HANDLER;
}

static struct installer { installer() { SetUnhandledExceptionFilter(report); } } install;
