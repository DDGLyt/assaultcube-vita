#pragma once

extern void wgl_reset();
extern void wgl_begin(GLenum type);
extern void wgl_end();
extern void wgl_vertex(float x, float y, float z);
extern void wgl_texcoord(int unit, float s, float t, float r);
extern void wgl_color(float r, float g, float b, float a);
extern void wgl_enable(GLenum cap, bool on);
extern void wgl_clientstate(GLenum array, bool on);
extern void wgl_pointer(GLenum array, GLint size, GLenum type, GLsizei stride, const void *p);
extern void wgl_matrixmode(GLenum mode);
extern void wgl_loadidentity();
extern void wgl_loadmatrix(const GLfloat *m);
extern void wgl_multmatrix(const GLfloat *m);
extern void wgl_pushmatrix();
extern void wgl_popmatrix();
extern void wgl_ortho(double l, double r, double b, double t, double n, double f);
extern void wgl_frustum(double l, double r, double b, double t, double n, double f);
extern void wgl_rotate(float a, float x, float y, float z);
extern void wgl_translate(float x, float y, float z);
extern void wgl_scale(float x, float y, float z);
extern void wgl_texenvi(GLenum pname, GLint v);
extern void wgl_texenvfv(GLenum pname, const GLfloat *v);
extern void wgl_fogf(GLenum pname, float v);
extern void wgl_fogfv(GLenum pname, const GLfloat *v);
extern void wgl_alphafunc(GLenum func, float ref);
extern void wgl_getfloatv(GLenum pname, GLfloat *v);
extern void wgl_getintegerv(GLenum pname, GLint *v);
extern const GLubyte *wgl_getstring(GLenum name);
extern void wgl_bindtexture(GLenum target, GLuint id);
extern void wgl_deletetextures(GLsizei n, const GLuint *ids);
extern void wgl_teximage(GLenum target, GLint level, GLint internal, GLsizei w, GLsizei h, GLint border, GLenum format, GLenum type, const void *data);
extern void wgl_getteximage(GLenum target, GLint level, GLenum format, GLenum type, void *dst);
extern void wgl_readpixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, void *dst);
extern void wgl_drawarrays(GLenum mode, GLint first, GLsizei count);
extern void wgl_drawelements(GLenum mode, GLsizei count, GLenum type, const void *idx);
extern void wgl_activetexture(GLenum unit);
extern void wgl_clientactivetexture(GLenum unit);
extern void wgl_multitexcoord2f(GLenum unit, GLfloat s, GLfloat t);
extern void wgl_multitexcoord3f(GLenum unit, GLfloat s, GLfloat t, GLfloat r);

#ifndef WEBGL_INTERNAL
extern "C" void glClearDepthf(GLfloat d);
extern "C" void glGenerateMipmap(GLenum target);
#define glBegin wgl_begin
#define glEnd wgl_end
#define glVertex2f(x, y) wgl_vertex(x, y, 0)
#define glVertex2d(x, y) wgl_vertex(x, y, 0)
#define glVertex2i(x, y) wgl_vertex(x, y, 0)
#define glVertex3f(x, y, z) wgl_vertex(x, y, z)
inline void glVertex3fv_(const GLfloat *v) { wgl_vertex(v[0], v[1], v[2]); }
#define glVertex3fv glVertex3fv_
#define glTexCoord2f(s, t) wgl_texcoord(0, s, t, 0)
#define glTexCoord2i(s, t) wgl_texcoord(0, s, t, 0)
#define glTexCoord3f(s, t, r) wgl_texcoord(0, s, t, r)
#define glColor3f(r, g, b) wgl_color(r, g, b, 1)
#define glColor4f(r, g, b, a) wgl_color(r, g, b, a)
#define glColor3ub(r, g, b) wgl_color((r) / 255.0f, (g) / 255.0f, (b) / 255.0f, 1)
#define glColor4ub(r, g, b, a) wgl_color((r) / 255.0f, (g) / 255.0f, (b) / 255.0f, (a) / 255.0f)
inline void glColor4ubv_(const GLubyte *v) { glColor4ub(v[0], v[1], v[2], v[3]); }
inline void glColor4fv_(const GLfloat *v) { wgl_color(v[0], v[1], v[2], v[3]); }
inline void glColor3fv_(const GLfloat *v) { wgl_color(v[0], v[1], v[2], 1); }
#define glColor4ubv glColor4ubv_
#define glColor4fv glColor4fv_
#define glColor3fv glColor3fv_
#define glEnable(cap) wgl_enable(cap, true)
#define glDisable(cap) wgl_enable(cap, false)
#define glEnableClientState(a) wgl_clientstate(a, true)
#define glDisableClientState(a) wgl_clientstate(a, false)
#define glVertexPointer(size, type, stride, p) wgl_pointer(GL_VERTEX_ARRAY, size, type, stride, p)
#define glColorPointer(size, type, stride, p) wgl_pointer(GL_COLOR_ARRAY, size, type, stride, p)
#define glTexCoordPointer(size, type, stride, p) wgl_pointer(GL_TEXTURE_COORD_ARRAY, size, type, stride, p)
#define glNormalPointer(type, stride, p) wgl_pointer(GL_NORMAL_ARRAY, 3, type, stride, p)
#define glMatrixMode wgl_matrixmode
#define glLoadIdentity wgl_loadidentity
#define glLoadMatrixf wgl_loadmatrix
#define glMultMatrixf wgl_multmatrix
#define glPushMatrix wgl_pushmatrix
#define glPopMatrix wgl_popmatrix
#define glOrtho wgl_ortho
#define glFrustum wgl_frustum
#define glRotatef wgl_rotate
#define glTranslatef wgl_translate
#define glScalef wgl_scale
#define glTexEnvi(target, pname, v) wgl_texenvi(pname, v)
#define glTexEnvfv(target, pname, v) wgl_texenvfv(pname, v)
#define glFogi(pname, v) wgl_fogf(pname, v)
#define glFogf(pname, v) wgl_fogf(pname, v)
#define glFogfv wgl_fogfv
#define glAlphaFunc wgl_alphafunc
#define glGetFloatv wgl_getfloatv
#define glGetIntegerv wgl_getintegerv
#define glGetString wgl_getstring
#define glBindTexture wgl_bindtexture
#define glDeleteTextures wgl_deletetextures
#define glTexImage2D wgl_teximage
#define glGetTexImage wgl_getteximage
#define glReadPixels wgl_readpixels
#define glDrawArrays wgl_drawarrays
#define glDrawElements wgl_drawelements
#define glClearDepth(d) glClearDepthf(d)
#define glHint(target, mode) ((void)0)
#define glShadeModel(mode) ((void)0)
#define glPolygonMode(face, mode) ((void)0)
#define glGenLists(n) 0
#define glNewList(list, mode) ((void)(list))
#define glEndList() ((void)0)
#define glCallList(list) ((void)(list))
#define glDeleteLists(list, n) ((void)0)
#endif
