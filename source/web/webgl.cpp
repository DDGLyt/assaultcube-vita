// OpenGL 1.x fixed pipeline, as far as the game uses it, on top of WebGL

#define WEBGL_INTERNAL
#include "cube.h"
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <emscripten/html5.h>
#include <string>

enum { UNITS = 2, NUMBUFFERS = 512, MAXIMM = 65532 };
enum { A_POS = 0, A_COLOR, A_TEX0, A_TEX1, A_NUM };

struct combine { int mode; int func[2], src[2][3], op[2][3], scale[2]; };

struct progkey
{
    int tex[UNITS], alphatex[UNITS], texmat[UNITS], fog, alphatest;
    combine env[UNITS];
};

struct program
{
    progkey key;
    GLuint id;
    GLint mvp, mvz, texmat[UNITS], envcolor[UNITS], fogcolor, fogrange, alpharef;
    int mvpver, texver[UNITS], envver, fogver;
    float ref;
};

struct matrixstack
{
    glmatrixf m[32];
    int pos, ver;
    bool identity;
};

struct clientarray { bool on; GLint size; GLenum type; GLsizei stride; const uchar *p; };

struct immvert { float x, y, z; uchar c[4]; float s0, t0, r0, s1, t1, r1; };

static matrixstack stacks[2 + UNITS];
static matrixstack *cur = &stacks[0];
static int curstack = 0, unit = 0, clientunit = 0;
static clientarray arrays[A_NUM];
static float color[4] = { 1, 1, 1, 1 }, texcoord[UNITS][3], envcolor[UNITS][4], fogcolor[4], fogstart = 0, fogend = 1, alpharef = 0;
static bool texon[UNITS], fogon = false, alphaon = false, keydirty = true;
static GLuint bound[UNITS];
static vector<uchar> alphatextures;
static combine env[UNITS];
static int envver = 1, fogver = 1;
static vector<program *> programs;
static program *prog = NULL;
static vector<immvert> imm;
static GLenum immtype;
static bool attribon[A_NUM];
static GLuint buffers[2][NUMBUFFERS], quadindices = 0;
static int nextbuffer[2] = { 0, 0 };

static bool isalpha_(GLuint id) { return int(id) < alphatextures.length() && alphatextures[int(id)]; }

static const char *arg(combine &e, int part, int i, int n, char *buf)
{
    const char *src;
    switch(e.src[part][i])
    {
        case GL_TEXTURE: src = n ? "t1" : "t0"; break;
        case GL_CONSTANT_ARB: src = n ? "uEnv1" : "uEnv0"; break;
        case GL_PRIMARY_COLOR_ARB: src = "vColor"; break;
        default: src = "c"; break;
    }
    const char *fmt;
    if(part) fmt = e.op[part][i] == GL_ONE_MINUS_SRC_ALPHA || e.op[part][i] == GL_ONE_MINUS_SRC_COLOR ? "(1.0-%s.a)" : "%s.a";
    else switch(e.op[part][i])
    {
        case GL_ONE_MINUS_SRC_COLOR: fmt = "(1.0-%s.rgb)"; break;
        case GL_SRC_ALPHA: fmt = "%s.aaa"; break;
        case GL_ONE_MINUS_SRC_ALPHA: fmt = "(1.0-%s.aaa)"; break;
        default: fmt = "%s.rgb"; break;
    }
    sprintf(buf, fmt, src);
    return buf;
}

static void addcombine(std::string &s, combine &e, int part, int n)
{
    char a[3][64], buf[256];
    loopi(3) arg(e, part, i, n, a[i]);
    switch(e.func[part])
    {
        case GL_REPLACE: sprintf(buf, "%s", a[0]); break;
        case GL_ADD: sprintf(buf, "%s+%s", a[0], a[1]); break;
        case GL_SUBTRACT_ARB: sprintf(buf, "%s-%s", a[0], a[1]); break;
        case GL_INTERPOLATE_ARB: sprintf(buf, "%s*%s+%s*(1.0-%s)", a[0], a[2], a[1], a[2]); break;
        default: sprintf(buf, "%s*%s", a[0], a[1]); break;
    }
    s += part ? "n.a=(" : "n.rgb=(";
    s += buf;
    sprintf(buf, ")*%d.0;\n", max(e.scale[part], 1));
    s += buf;
}

static GLuint compile(GLenum type, const std::string &src)
{
    GLuint sh = glCreateShader(type);
    const char *p = src.c_str();
    glShaderSource(sh, 1, &p, NULL);
    glCompileShader(sh);
    GLint ok;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if(!ok)
    {
        char log[1024];
        glGetShaderInfoLog(sh, sizeof(log), NULL, log);
        printf("shader: %s\n%s\n", log, p);
    }
    return sh;
}

static program *makeprogram(const progkey &k)
{
    std::string v =
        "attribute vec4 aPos;attribute vec4 aColor;attribute vec4 aTex0;attribute vec4 aTex1;\n"
        "uniform mat4 uMvp;uniform vec4 uMvz;uniform mat4 uTex0;uniform mat4 uTex1;\n"
        "varying lowp vec4 vColor;varying highp vec4 vTex0;varying highp vec4 vTex1;varying highp float vDist;\n"
        "void main(){vColor=aColor;gl_Position=uMvp*aPos;\n";
    v += k.texmat[0] ? "vTex0=uTex0*aTex0;" : "vTex0=aTex0;";
    v += k.texmat[1] ? "vTex1=uTex1*aTex1;" : "vTex1=aTex1;";
    v += "vDist=abs(dot(uMvz,aPos));}\n";

    std::string f =
        "precision mediump float;varying lowp vec4 vColor;varying highp vec4 vTex0;varying highp vec4 vTex1;varying highp float vDist;\n"
        "uniform sampler2D uS0;uniform sampler2D uS1;uniform vec4 uEnv0;uniform vec4 uEnv1;uniform vec4 uFog;uniform highp vec2 uFogRange;uniform float uRef;\n"
        "void main(){vec4 c=vColor;vec4 n;\n";
    loopi(UNITS) if(k.tex[i])
    {
        combine e = k.env[i];
        char buf[128];
        sprintf(buf, k.texmat[i] ? "vec4 t%d=texture2DProj(uS%d,vTex%d);\n" : "vec4 t%d=texture2D(uS%d,vTex%d.xy);\n", i, i, i);
        f += buf;
        switch(e.mode)
        {
            case GL_COMBINE_ARB:
                addcombine(f, e, 0, i);
                addcombine(f, e, 1, i);
                f += "c=clamp(n,0.0,1.0);\n";
                break;
            case GL_REPLACE:
                sprintf(buf, "c=t%d;\n", i);
                f += buf;
                break;
            default:
                sprintf(buf, k.alphatex[i] ? "c.a*=t%d.a;\n" : "c*=t%d;\n", i);
                f += buf;
                break;
        }
    }
    if(k.alphatest) f += "if(c.a<=uRef)discard;\n";
    if(k.fog) f += "c.rgb=mix(uFog.rgb,c.rgb,clamp((uFogRange.y-vDist)*uFogRange.x,0.0,1.0));\n";
    f += "gl_FragColor=c;}\n";

    program *p = new program;
    p->key = k;
    p->id = glCreateProgram();
    glAttachShader(p->id, compile(GL_VERTEX_SHADER, v));
    glAttachShader(p->id, compile(GL_FRAGMENT_SHADER, f));
    static const char *names[A_NUM] = { "aPos", "aColor", "aTex0", "aTex1" };
    loopi(A_NUM) glBindAttribLocation(p->id, i, names[i]);
    glLinkProgram(p->id);
    p->mvp = glGetUniformLocation(p->id, "uMvp");
    p->mvz = glGetUniformLocation(p->id, "uMvz");
    p->texmat[0] = glGetUniformLocation(p->id, "uTex0");
    p->texmat[1] = glGetUniformLocation(p->id, "uTex1");
    p->envcolor[0] = glGetUniformLocation(p->id, "uEnv0");
    p->envcolor[1] = glGetUniformLocation(p->id, "uEnv1");
    p->fogcolor = glGetUniformLocation(p->id, "uFog");
    p->fogrange = glGetUniformLocation(p->id, "uFogRange");
    p->alpharef = glGetUniformLocation(p->id, "uRef");
    glUseProgram(p->id);
    glUniform1i(glGetUniformLocation(p->id, "uS0"), 0);
    glUniform1i(glGetUniformLocation(p->id, "uS1"), 1);
    p->mvpver = p->envver = p->fogver = p->texver[0] = p->texver[1] = -1;
    p->ref = -1;
    return p;
}

static int matrixversion = 0;

static void touch(bool identity = false)
{
    cur->ver = ++matrixversion;
    if(curstack >= 2 && cur->identity != identity) keydirty = true;
    cur->identity = identity;
}

static void useprogram()
{
    if(keydirty || !prog)
    {
        progkey k;
        memset(&k, 0, sizeof(k));
        k.fog = fogon;
        k.alphatest = alphaon;
        loopi(UNITS) if(texon[i] && bound[i])
        {
            k.tex[i] = 1;
            k.texmat[i] = !stacks[2 + i].identity;
            k.env[i].mode = env[i].mode;
            if(env[i].mode == GL_COMBINE_ARB) k.env[i] = env[i];
            else k.alphatex[i] = isalpha_(bound[i]);
        }
        keydirty = false;
        if(!prog || memcmp(&prog->key, &k, sizeof(k)))
        {
            prog = NULL;
            loopv(programs) if(!memcmp(&programs[i]->key, &k, sizeof(k))) { prog = programs[i]; break; }
            if(!prog) prog = programs.add(makeprogram(k));
            glUseProgram(prog->id);
        }
    }
    program &p = *prog;
    int ver = max(stacks[0].ver, stacks[1].ver);
    if(p.mvpver != ver)
    {
        glmatrixf mvp, &mv = stacks[0].m[stacks[0].pos];
        mvp.mul(stacks[1].m[stacks[1].pos], mv);
        glUniformMatrix4fv(p.mvp, 1, GL_FALSE, mvp.v);
        if(p.key.fog) glUniform4f(p.mvz, mv.v[2], mv.v[6], mv.v[10], mv.v[14]);
        p.mvpver = ver;
    }
    loopi(UNITS) if(p.key.texmat[i] && p.texver[i] != stacks[2 + i].ver)
    {
        glUniformMatrix4fv(p.texmat[i], 1, GL_FALSE, stacks[2 + i].m[stacks[2 + i].pos].v);
        p.texver[i] = stacks[2 + i].ver;
    }
    if(p.envver != envver)
    {
        loopi(UNITS) if(p.envcolor[i] >= 0) glUniform4fv(p.envcolor[i], 1, envcolor[i]);
        p.envver = envver;
    }
    if(p.key.fog && p.fogver != fogver)
    {
        glUniform4fv(p.fogcolor, 1, fogcolor);
        glUniform2f(p.fogrange, 1.0f / (fogend > fogstart ? fogend - fogstart : 1.0f), fogend);
        p.fogver = fogver;
    }
    if(p.key.alphatest && p.ref != alpharef) glUniform1f(p.alpharef, p.ref = alpharef);
}

static void upload(GLenum target, const void *data, int len)
{
    int n = target == GL_ELEMENT_ARRAY_BUFFER ? 1 : 0;
    glBindBuffer(target, buffers[n][nextbuffer[n]++ % NUMBUFFERS]);
    glBufferData(target, len, data, GL_STREAM_DRAW);
}

static void useattrib(int i, bool on)
{
    if(attribon[i] == on) return;
    attribon[i] = on;
    if(on) glEnableVertexAttribArray(i);
    else glDisableVertexAttribArray(i);
}

static void constattribs()
{
    if(!attribon[A_COLOR]) glVertexAttrib4fv(A_COLOR, color);
    loopi(UNITS) if(!attribon[A_TEX0 + i]) glVertexAttrib4f(A_TEX0 + i, texcoord[i][0], texcoord[i][1], texcoord[i][2], 1);
}

static int typesize(GLenum type)
{
    switch(type)
    {
        case GL_UNSIGNED_BYTE: case GL_BYTE: return 1;
        case GL_SHORT: case GL_UNSIGNED_SHORT: return 2;
        default: return 4;
    }
}

static bool wanted(int i) { return arrays[i].on && (i < A_TEX0 || prog->key.tex[i - A_TEX0]); }

static bool sendarrays(int first, int count)
{
    if(!arrays[A_POS].on || count <= 0) return false;
    useprogram();
    const uchar *lo = NULL, *hi = NULL;
    bool together = true;
    loopi(A_NUM) if(wanted(i))
    {
        clientarray &a = arrays[i];
        const uchar *end = a.p + a.size * typesize(a.type);
        if(!lo || a.p < lo) lo = a.p;
        if(!hi || end > hi) hi = end;
        if(a.stride != arrays[A_POS].stride) together = false;
    }
    int stride = arrays[A_POS].stride;
    if(hi - lo > stride) together = false;
    if(together) upload(GL_ARRAY_BUFFER, lo + first * stride, (count - 1) * stride + int(hi - lo));
    loopi(A_NUM)
    {
        bool on = wanted(i);
        useattrib(i, on);
        if(!on) continue;
        clientarray &a = arrays[i];
        if(!together) upload(GL_ARRAY_BUFFER, a.p + first * a.stride, (count - 1) * a.stride + a.size * typesize(a.type));
        glVertexAttribPointer(i, a.size, a.type, a.type != GL_FLOAT, a.stride, (void *)(size_t)(together ? a.p - lo : 0));
    }
    constattribs();
    return true;
}

static void drawquads(int count)
{
    if(!quadindices)
    {
        ushort *idx = new ushort[MAXIMM / 4 * 6];
        loopi(MAXIMM / 4)
        {
            static const int order[6] = { 0, 1, 2, 0, 2, 3 };
            loopj(6) idx[i * 6 + j] = i * 4 + order[j];
        }
        glGenBuffers(1, &quadindices);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, quadindices);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, MAXIMM / 4 * 6 * sizeof(ushort), idx, GL_STATIC_DRAW);
        delete[] idx;
    }
    else glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, quadindices);
    glDrawElements(GL_TRIANGLES, count / 4 * 6, GL_UNSIGNED_SHORT, 0);
}

static void drawtype(GLenum type, int count)
{
    switch(type)
    {
        case GL_QUADS: drawquads(count); break;
        case GL_QUAD_STRIP: glDrawArrays(GL_TRIANGLE_STRIP, 0, count); break;
        case GL_POLYGON: glDrawArrays(GL_TRIANGLE_FAN, 0, count); break;
        default: glDrawArrays(type, 0, count); break;
    }
}

void wgl_reset()
{
    loopi(2 + UNITS)
    {
        stacks[i].pos = 0;
        stacks[i].m[0].identity();
        stacks[i].ver = ++matrixversion;
        stacks[i].identity = true;
    }
    loopi(UNITS)
    {
        memset(&env[i], 0, sizeof(env[i]));
        env[i].mode = GL_MODULATE;
    }
    loopi(2) glGenBuffers(NUMBUFFERS, buffers[i]);
    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE ctx = emscripten_webgl_get_current_context();
    emscripten_webgl_enable_extension(ctx, "EXT_texture_filter_anisotropic");
    glDisable(GL_DITHER);
}

void wgl_begin(GLenum type) { immtype = type; imm.setsize(0); }

void wgl_vertex(float x, float y, float z)
{
    immvert &v = imm.add();
    v.x = x; v.y = y; v.z = z;
    loopi(4) v.c[i] = uchar(clamp(color[i], 0.0f, 1.0f) * 255.0f + 0.5f);
    v.s0 = texcoord[0][0]; v.t0 = texcoord[0][1]; v.r0 = texcoord[0][2];
    v.s1 = texcoord[1][0]; v.t1 = texcoord[1][1]; v.r1 = texcoord[1][2];
}

void wgl_end()
{
    int n = imm.length();
    if(!n) return;
    useprogram();
    const int size = immtype == GL_QUADS ? MAXIMM : n;
    for(int first = 0; first < n; first += size)
    {
        int count = min(size, n - first);
        upload(GL_ARRAY_BUFFER, &imm[first], count * sizeof(immvert));
        useattrib(A_POS, true);
        useattrib(A_COLOR, true);
        glVertexAttribPointer(A_POS, 3, GL_FLOAT, GL_FALSE, sizeof(immvert), (void *)offsetof(immvert, x));
        glVertexAttribPointer(A_COLOR, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(immvert), (void *)offsetof(immvert, c));
        loopi(UNITS)
        {
            useattrib(A_TEX0 + i, prog->key.tex[i] != 0);
            if(prog->key.tex[i]) glVertexAttribPointer(A_TEX0 + i, 3, GL_FLOAT, GL_FALSE, sizeof(immvert), (void *)(i ? offsetof(immvert, s1) : offsetof(immvert, s0)));
        }
        constattribs();
        drawtype(immtype, count);
    }
    imm.setsize(0);
}

void wgl_texcoord(int n, float s, float t, float r) { texcoord[n][0] = s; texcoord[n][1] = t; texcoord[n][2] = r; }
void wgl_color(float r, float g, float b, float a) { color[0] = r; color[1] = g; color[2] = b; color[3] = a; }

void wgl_enable(GLenum cap, bool on)
{
    switch(cap)
    {
        case GL_TEXTURE_2D: if(texon[unit] != on) { texon[unit] = on; keydirty = true; } break;
        case GL_FOG: if(fogon != on) { fogon = on; keydirty = true; } break;
        case GL_ALPHA_TEST: if(alphaon != on) { alphaon = on; keydirty = true; } break;
        case GL_BLEND: case GL_DEPTH_TEST: case GL_CULL_FACE: case GL_SCISSOR_TEST: case GL_STENCIL_TEST: case GL_POLYGON_OFFSET_FILL:
            if(on) glEnable(cap);
            else glDisable(cap);
            break;
        default: break;
    }
}

static clientarray *findarray(GLenum array)
{
    switch(array)
    {
        case GL_VERTEX_ARRAY: return &arrays[A_POS];
        case GL_COLOR_ARRAY: return &arrays[A_COLOR];
        case GL_TEXTURE_COORD_ARRAY: return &arrays[A_TEX0 + clientunit];
        default: return NULL;
    }
}

void wgl_clientstate(GLenum array, bool on)
{
    clientarray *a = findarray(array);
    if(a) a->on = on;
}

void wgl_pointer(GLenum array, GLint size, GLenum type, GLsizei stride, const void *p)
{
    clientarray *a = findarray(array);
    if(!a) return;
    a->size = size;
    a->type = type;
    a->stride = stride ? stride : size * typesize(type);
    a->p = (const uchar *)p;
}

void wgl_matrixmode(GLenum mode)
{
    curstack = mode == GL_PROJECTION ? 1 : (mode == GL_TEXTURE ? 2 + unit : 0);
    cur = &stacks[curstack];
}

void wgl_loadidentity() { cur->m[cur->pos].identity(); touch(true); }
void wgl_loadmatrix(const GLfloat *m) { memcpy(cur->m[cur->pos].v, m, 16 * sizeof(float)); touch(); }

void wgl_multmatrix(const GLfloat *m)
{
    glmatrixf a = cur->m[cur->pos], b;
    memcpy(b.v, m, 16 * sizeof(float));
    cur->m[cur->pos].mul(a, b);
    touch();
}

void wgl_pushmatrix()
{
    if(cur->pos >= 31) return;
    cur->m[cur->pos + 1] = cur->m[cur->pos];
    cur->pos++;
}

void wgl_popmatrix() { if(cur->pos > 0) { cur->pos--; touch(); } }

void wgl_ortho(double l, double r, double b, double t, double n, double f)
{
    float m[16] = { float(2/(r-l)), 0, 0, 0, 0, float(2/(t-b)), 0, 0, 0, 0, float(-2/(f-n)), 0, float(-(r+l)/(r-l)), float(-(t+b)/(t-b)), float(-(f+n)/(f-n)), 1 };
    wgl_multmatrix(m);
}

void wgl_frustum(double l, double r, double b, double t, double n, double f)
{
    float m[16] = { float(2*n/(r-l)), 0, 0, 0, 0, float(2*n/(t-b)), 0, 0, float((r+l)/(r-l)), float((t+b)/(t-b)), float(-(f+n)/(f-n)), -1, 0, 0, float(-2*f*n/(f-n)), 0 };
    wgl_multmatrix(m);
}

void wgl_rotate(float a, float x, float y, float z)
{
    float len = sqrtf(x*x + y*y + z*z);
    if(len <= 0) return;
    x /= len; y /= len; z /= len;
    float c = cosf(a * RAD), s = sinf(a * RAD), d = 1 - c;
    float m[16] = { x*x*d+c, y*x*d+z*s, z*x*d-y*s, 0, x*y*d-z*s, y*y*d+c, z*y*d+x*s, 0, x*z*d+y*s, y*z*d-x*s, z*z*d+c, 0, 0, 0, 0, 1 };
    wgl_multmatrix(m);
}

void wgl_translate(float x, float y, float z)
{
    float *m = cur->m[cur->pos].v;
    loopi(4) m[12 + i] += m[i] * x + m[4 + i] * y + m[8 + i] * z;
    touch();
}

void wgl_scale(float x, float y, float z)
{
    float *m = cur->m[cur->pos].v;
    loopi(4) { m[i] *= x; m[4 + i] *= y; m[8 + i] *= z; }
    touch();
}

void wgl_texenvi(GLenum pname, GLint v)
{
    combine &e = env[unit];
    keydirty = true;
    switch(pname)
    {
        case GL_TEXTURE_ENV_MODE: e.mode = v; break;
        case GL_COMBINE_RGB_ARB: e.func[0] = v; break;
        case GL_COMBINE_ALPHA_ARB: e.func[1] = v; break;
        case GL_RGB_SCALE_ARB: e.scale[0] = v; break;
        case GL_ALPHA_SCALE: e.scale[1] = v; break;
        default:
            if(pname >= GL_SOURCE0_RGB_ARB && pname <= GL_SOURCE0_RGB_ARB + 2) e.src[0][pname - GL_SOURCE0_RGB_ARB] = v;
            else if(pname >= GL_SOURCE0_ALPHA_ARB && pname <= GL_SOURCE0_ALPHA_ARB + 2) e.src[1][pname - GL_SOURCE0_ALPHA_ARB] = v;
            else if(pname >= GL_OPERAND0_RGB_ARB && pname <= GL_OPERAND0_RGB_ARB + 2) e.op[0][pname - GL_OPERAND0_RGB_ARB] = v;
            else if(pname >= GL_OPERAND0_ALPHA_ARB && pname <= GL_OPERAND0_ALPHA_ARB + 2) e.op[1][pname - GL_OPERAND0_ALPHA_ARB] = v;
            break;
    }
}

void wgl_texenvfv(GLenum pname, const GLfloat *v)
{
    if(pname != GL_TEXTURE_ENV_COLOR) return;
    loopi(4) envcolor[unit][i] = clamp(v[i], 0.0f, 1.0f);
    envver++;
}

void wgl_fogf(GLenum pname, float v)
{
    if(pname == GL_FOG_START) fogstart = v;
    else if(pname == GL_FOG_END) fogend = v;
    else return;
    fogver++;
}

void wgl_fogfv(GLenum pname, const GLfloat *v)
{
    if(pname != GL_FOG_COLOR) return;
    memcpy(fogcolor, v, sizeof(fogcolor));
    fogver++;
}

void wgl_alphafunc(GLenum func, float ref) { alpharef = ref; }

void wgl_getfloatv(GLenum pname, GLfloat *v)
{
    switch(pname)
    {
        case GL_MODELVIEW_MATRIX: memcpy(v, stacks[0].m[stacks[0].pos].v, 16 * sizeof(float)); break;
        case GL_PROJECTION_MATRIX: memcpy(v, stacks[1].m[stacks[1].pos].v, 16 * sizeof(float)); break;
        case GL_CURRENT_COLOR: memcpy(v, color, sizeof(color)); break;
        default: glGetFloatv(pname, v); break;
    }
}

void wgl_getintegerv(GLenum pname, GLint *v)
{
    if(pname == GL_MAX_TEXTURE_UNITS_ARB) *v = UNITS;
    else glGetIntegerv(pname, v);
}

const GLubyte *wgl_getstring(GLenum name)
{
    if(name != GL_EXTENSIONS) return glGetString(name);
    static bool aniso = strstr((const char *)glGetString(GL_EXTENSIONS), "EXT_texture_filter_anisotropic") != NULL;
    return (const GLubyte *)(aniso ? "GL_ARB_texture_env_combine GL_ARB_multitexture GL_ARB_fragment_program GL_EXT_texture_filter_anisotropic"
                                   : "GL_ARB_texture_env_combine GL_ARB_multitexture GL_ARB_fragment_program");
}

void wgl_bindtexture(GLenum target, GLuint id)
{
    if(bound[unit] == id) return;
    if(!bound[unit] || !id || isalpha_(bound[unit]) != isalpha_(id)) keydirty = true;
    bound[unit] = id;
    glBindTexture(target, id);
}

void wgl_deletetextures(GLsizei n, const GLuint *ids)
{
    loopi(n)
    {
        loopj(UNITS) if(bound[j] == ids[i]) { bound[j] = 0; keydirty = true; }
        if(int(ids[i]) < alphatextures.length()) alphatextures[int(ids[i])] = 0;
    }
    glDeleteTextures(n, ids);
}

void wgl_teximage(GLenum target, GLint level, GLint internal, GLsizei w, GLsizei h, GLint border, GLenum format, GLenum type, const void *data)
{
    GLuint id = bound[unit];
    while(alphatextures.length() <= int(id)) alphatextures.add(0);
    if((alphatextures[id] != 0) != (format == GL_ALPHA)) { alphatextures[id] = format == GL_ALPHA; keydirty = true; }
    glTexImage2D(target, level, format, w, h, border, format, type, data);
}

void wgl_readpixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, void *dst)
{
    int bpp = format == GL_RGBA ? 4 : (format == GL_RGB ? 3 : 1);
    uchar *tmp = new uchar[w * h * 4], *d = (uchar *)dst;
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, tmp);
    loopi(w * h) loopj(bpp) *d++ = tmp[i * 4 + j];
    delete[] tmp;
}

void wgl_getteximage(GLenum target, GLint level, GLenum format, GLenum type, void *dst)
{
    extern int minimapres;
    int size = 1 << minimapres;
    while(size > min(screenw, screenh)) size /= 2;
    GLuint fbo;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bound[unit], 0);
    wgl_readpixels(0, 0, size, size, format, type, dst);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &fbo);
}

void wgl_drawarrays(GLenum mode, GLint first, GLsizei count) { if(sendarrays(first, count)) drawtype(mode, count); }

void wgl_drawelements(GLenum mode, GLsizei count, GLenum type, const void *idx)
{
    if(count <= 0 || type != GL_UNSIGNED_SHORT) return;
    const ushort *s = (const ushort *)idx;
    int lo = 0xFFFF, hi = 0;
    loopi(count) { lo = min(lo, int(s[i])); hi = max(hi, int(s[i])); }
    if(!sendarrays(0, hi + 1)) return;
    upload(GL_ELEMENT_ARRAY_BUFFER, idx, count * sizeof(ushort));
    glDrawElements(mode, count, type, 0);
}

void wgl_activetexture(GLenum u)
{
    unit = clamp(int(u - GL_TEXTURE0_ARB), 0, UNITS - 1);
    glActiveTexture(GL_TEXTURE0 + unit);
    if(curstack >= 2) wgl_matrixmode(GL_TEXTURE);
}

void wgl_clientactivetexture(GLenum u) { clientunit = clamp(int(u - GL_TEXTURE0_ARB), 0, UNITS - 1); }
void wgl_multitexcoord2f(GLenum u, GLfloat s, GLfloat t) { wgl_texcoord(clamp(int(u - GL_TEXTURE0_ARB), 0, UNITS - 1), s, t, 0); }
void wgl_multitexcoord3f(GLenum u, GLfloat s, GLfloat t, GLfloat r) { wgl_texcoord(clamp(int(u - GL_TEXTURE0_ARB), 0, UNITS - 1), s, t, r); }
