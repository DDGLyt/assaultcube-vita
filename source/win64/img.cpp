#include <windows.h>
#include <wincodec.h>
#include "SDL.h"
#include <vector>
static SDL_Surface *decode(const std::vector<unsigned char> &in)
{
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IWICImagingFactory *fac = NULL; IWICStream *st = NULL; IWICBitmapDecoder *dec = NULL; IWICBitmapFrameDecode *fr = NULL; IWICFormatConverter *cv = NULL; IWICComponentInfo *ci = NULL; IWICPixelFormatInfo2 *pi = NULL;
    SDL_Surface *s = NULL; UINT w = 0, h = 0; WICPixelFormatGUID pf;
    if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (void **)&fac)) &&
       SUCCEEDED(fac->CreateStream(&st)) && SUCCEEDED(st->InitializeFromMemory((BYTE *)in.data(), in.size())) &&
       SUCCEEDED(fac->CreateDecoderFromStream(st, NULL, WICDecodeMetadataCacheOnDemand, &dec)) &&
       SUCCEEDED(dec->GetFrame(0, &fr)) && SUCCEEDED(fr->GetSize(&w, &h)) && SUCCEEDED(fr->GetPixelFormat(&pf)) && SUCCEEDED(fac->CreateFormatConverter(&cv)))
    {
        BOOL alpha = FALSE;
        if(SUCCEEDED(fac->CreateComponentInfo(pf, &ci)) && SUCCEEDED(ci->QueryInterface(IID_IWICPixelFormatInfo2, (void **)&pi))) pi->SupportsTransparency(&alpha);
        bool gray = pf == GUID_WICPixelFormat8bppGray;
        if(pf == GUID_WICPixelFormat8bppIndexed || pf == GUID_WICPixelFormat4bppIndexed || pf == GUID_WICPixelFormat2bppIndexed || pf == GUID_WICPixelFormat1bppIndexed)
        {
            IWICPalette *p = NULL; alpha = FALSE;
            if(SUCCEEDED(fac->CreatePalette(&p))) { if(SUCCEEDED(fr->CopyPalette(p))) p->HasAlpha(&alpha); p->Release(); }
        }
        int bpp = gray ? 1 : alpha ? 4 : 3;
        if(SUCCEEDED(cv->Initialize(fr, gray ? GUID_WICPixelFormat8bppGray : alpha ? GUID_WICPixelFormat32bppRGBA : GUID_WICPixelFormat24bppRGB, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom)))
        {
            if(gray) s = SDL_CreateRGBSurface(0, w, h, 8, 0, 0, 0, 0);
            else if(alpha) s = SDL_CreateRGBSurface(0, w, h, 32, 0xff, 0xff00, 0xff0000, 0xff000000);
            else s = SDL_CreateRGBSurface(0, w, h, 24, 0xff, 0xff00, 0xff0000, 0);
            if(s && gray) { SDL_Color c[256]; for(int i = 0; i < 256; i++) { c[i].r = c[i].g = c[i].b = i; c[i].a = 255; } SDL_SetPaletteColors(s->format->palette, c, 0, 256); }
            std::vector<unsigned char> buf((size_t)w * bpp * h);
            if(s && SUCCEEDED(cv->CopyPixels(NULL, w * bpp, buf.size(), buf.data()))) for(UINT y = 0; y < h; y++) memcpy((char *)s->pixels + y * s->pitch, &buf[(size_t)y * w * bpp], w * bpp);
            else if(s) { SDL_FreeSurface(s); s = NULL; }
        }
    }
    if(pi) pi->Release();
    if(ci) ci->Release();
    if(cv) cv->Release();
    if(fr) fr->Release();
    if(dec) dec->Release();
    if(st) st->Release();
    if(fac) fac->Release();
    return s;
}
extern "C" SDL_Surface *IMG_Load_RW(SDL_RWops *rw, int freesrc)
{
    if(!rw) return NULL;
    std::vector<unsigned char> d; Sint64 at = rw->seek(rw, 0, RW_SEEK_CUR), n = rw->seek(rw, 0, RW_SEEK_END) - at; rw->seek(rw, at, RW_SEEK_SET);
    if(n > 0) { d.resize(n); size_t r = 0, k; while(r < d.size() && (k = rw->read(rw, &d[r], 1, d.size() - r)) > 0) r += k; d.resize(r); }
    if(freesrc) rw->close(rw);
    return d.empty() ? NULL : decode(d);
}
extern "C" SDL_Surface *IMG_Load(const char *f) { return IMG_Load_RW(SDL_RWFromFile(f, "rb"), 1); }
extern "C" int SDL_main(int, char **);
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) { SDL_SetMainReady(); return SDL_main(__argc, __argv); }
static int printfcount(int) { return 1; }
extern "C" int (*__imp__set_printf_count_output)(int) = printfcount;
