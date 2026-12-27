// intro.cpp: rotating 3D "DDGL" logo shown at startup

#include "cube.h"

struct introquad { vec p[4], n; };

static vector<introquad> introquads;
static const float INTRODEPTH = 0.45f, INTROHALF = 0.17f;

static void introface(const vec &a, const vec &b, const vec &c, const vec &d, const vec &n)
{
    introquad &q = introquads.add();
    q.p[0] = a; q.p[1] = b; q.p[2] = c; q.p[3] = d;
    q.n = n;
}

static void introstroke(const float *pts, int num, bool closed)
{
    vector<vec> in, out;
    loopi(num)
    {
        vec cur(pts[i * 2], pts[i * 2 + 1], 0), dirs[2];
        int numdirs = 0;
        loopk(2)
        {
            int a = i - 1 + k, b = i + k;
            if(closed) { a = (a + num) % num; b %= num; }
            else if(a < 0 || b >= num) continue;
            vec d(pts[b * 2] - pts[a * 2], pts[b * 2 + 1] - pts[a * 2 + 1], 0);
            dirs[numdirs++] = d.normalize();
        }
        vec n(-dirs[0].y, dirs[0].x, 0);
        float len = INTROHALF;
        if(numdirs > 1)
        {
            vec m(-dirs[0].y - dirs[1].y, dirs[0].x + dirs[1].x, 0);
            m.normalize();
            len /= max(m.dot(n), 0.4f);
            n = m;
        }
        in.add(vec(n).mul(len).add(cur));
        out.add(vec(n).mul(-len).add(cur));
    }
    const vec front(0, 0, 1), back(0, 0, -1);
    loopi(closed ? num : num - 1)
    {
        int j = (i + 1) % num;
        vec f(0, 0, INTRODEPTH / 2);
        #define FR(v) vec(v).add(f)
        #define BK(v) vec(v).sub(f)
        vec dir = vec(in[j]).sub(in[i]).normalize(), side(-dir.y, dir.x, 0);
        introface(FR(in[i]), FR(in[j]), FR(out[j]), FR(out[i]), front);
        introface(BK(in[i]), BK(in[j]), BK(out[j]), BK(out[i]), back);
        introface(FR(in[i]), FR(in[j]), BK(in[j]), BK(in[i]), side);
        dir = vec(out[j]).sub(out[i]).normalize();
        introface(FR(out[i]), FR(out[j]), BK(out[j]), BK(out[i]), vec(dir.y, -dir.x, 0));
        if(!closed && !i) introface(FR(in[0]), FR(out[0]), BK(out[0]), BK(in[0]), vec(side.y, -side.x, 0).mul(-1));
        if(!closed && j == num - 1) introface(FR(in[j]), FR(out[j]), BK(out[j]), BK(in[j]), vec(side.y, -side.x, 0));
    }
}

static void buildintro()
{
    if(introquads.length()) return;
    const float pitch = 1.62f, start = -1.5f * pitch - 0.55f;
    float pts[64];
    loopk(2)
    {
        float x = start + k * pitch;
        int n = 0;
        pts[n++] = x; pts[n++] = -0.83f;
        pts[n++] = x; pts[n++] = 0.83f;
        loopi(13)
        {
            float a = PI / 2 - i * PI / 12;
            pts[n++] = x + 0.35f + 0.73f * cosf(a);
            pts[n++] = 0.83f * sinf(a);
        }
        introstroke(pts, n / 2, true);
    }
    float x = start + 2 * pitch;
    int n = 0;
    loopi(17)
    {
        float a = (42 + i * 276 / 16.0f) * RAD;
        pts[n++] = x + 0.52f + 0.68f * cosf(a);
        pts[n++] = 0.83f * sinf(a);
    }
    pts[n - 2] = x + 1.08f; pts[n - 1] = -0.55f;
    pts[n++] = x + 1.08f; pts[n++] = -0.02f;
    pts[n++] = x + 0.55f; pts[n++] = -0.02f;
    introstroke(pts, n / 2, false);
    x += pitch + 0.1f;
    const float l[] = { x, 1.0f, x, -0.83f, x + 1.0f, -0.83f };
    introstroke(l, 3, false);
}

static void drawintro(float angle, float fade)
{
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    float h = 0.1f * tanf(21 * RAD), w = h * screenw / max(screenh, 1);
    glFrustum(-w, w, -h, h, 0.1f, 100);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glTranslatef(0, 0, -9.5f);
    glRotatef(angle, 0, 1, 0);

    const float s = sinf(angle * RAD), c = cosf(angle * RAD);
    glBegin(GL_QUADS);
    loopv(introquads)
    {
        const introquad &q = introquads[i];
        vec n(q.n.x * c + q.n.z * s, q.n.y, q.n.z * c - q.n.x * s);
        float light = max(n.dot(vec(0.30f, 0.45f, 0.84f)), 0.0f), shine = powf(light, 12) * 0.45f;
        float k = 0.35f + 0.85f * light;
        glColor3f(min(0.1059f * k + shine, 1.0f) * fade, min(0.2853f * k + shine, 1.0f) * fade, min(0.8286f * k + shine, 1.0f) * fade);
        loopk(4) glVertex3f(q.p[k].x, q.p[k].y, q.p[k].z);
    }
    glEnd();
}

void playintro()
{
#ifdef __vita__
    extern bool vita_anybutton();
    vita_log("animacao DDGL");
#endif
    buildintro();
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FOG);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    const int LENGTH = 4600, FADE = 600;
    int start = SDL_GetTicks(), stop = LENGTH, now;
    while((now = SDL_GetTicks() - start) < stop)
    {
        float fade = clamp(min(now, stop - now) / float(FADE), 0.0f, 1.0f), left = max(1 - now / 3600.0f, 0.0f);
        drawintro(-430 * left * left, fade);
        SDL_GL_SwapWindow(screen);
#ifdef __EMSCRIPTEN__
        web_sleep(5);
#endif
        bool skip = false;
#ifdef __vita__
        skip = vita_anybutton();
#else
        SDL_Event e;
        while(SDL_PollEvent(&e)) if(e.type == SDL_KEYDOWN || e.type == SDL_MOUSEBUTTONDOWN) skip = true;
#ifndef __EMSCRIPTEN__
        SDL_Delay(5);
#endif
#endif
        if(skip && now > FADE) stop = min(stop, now + 250);
    }
    loopi(2)
    {
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        SDL_GL_SwapWindow(screen);
    }
    glEnable(GL_FOG);
    glEnable(GL_CULL_FACE);
    glDepthFunc(GL_LESS);
    introquads.shrink(0);
}
