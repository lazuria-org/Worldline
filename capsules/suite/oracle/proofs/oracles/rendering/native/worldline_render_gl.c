#include <jni.h>
#include <stdint.h>
#include <stdlib.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GL/gl.h>

typedef struct {
  EGLDisplay display;
  EGLSurface surface;
  EGLContext context;
} OffscreenContext;

static const unsigned char *buf_ptr(JNIEnv *env, jobject buf, jint byte_offset) {
  if (!buf) {
    return NULL;
  }
  const unsigned char *base = (const unsigned char *)(*env)->GetDirectBufferAddress(env, buf);
  return base ? base + byte_offset : NULL;
}

static unsigned char *buf_ptr_mut(JNIEnv *env, jobject buf, jint byte_offset) {
  if (!buf) {
    return NULL;
  }
  unsigned char *base = (unsigned char *)(*env)->GetDirectBufferAddress(env, buf);
  return base ? base + byte_offset : NULL;
}

JNIEXPORT jlong JNICALL Java_worldline_render_bridge_WorldlineGlBridge_nCreateContext(
    JNIEnv *env, jclass cls, jint width, jint height) {
  (void)env;
  (void)cls;
  PFNEGLGETPLATFORMDISPLAYEXTPROC get_platform_display =
      (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
  if (!get_platform_display) {
    return 0;
  }
  EGLDisplay dpy =
      get_platform_display(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL);
  if (dpy == EGL_NO_DISPLAY) {
    return 0;
  }
  EGLint major = 0, minor = 0;
  if (!eglInitialize(dpy, &major, &minor)) {
    return 0;
  }
  if (!eglBindAPI(EGL_OPENGL_API)) {
    eglTerminate(dpy);
    return 0;
  }
  EGLint cfg_attribs[] = {
      EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
      EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
      EGL_RED_SIZE, 8,
      EGL_GREEN_SIZE, 8,
      EGL_BLUE_SIZE, 8,
      EGL_ALPHA_SIZE, 8,
      EGL_DEPTH_SIZE, 24,
      EGL_NONE
  };
  EGLConfig cfg = NULL;
  EGLint num = 0;
  if (!eglChooseConfig(dpy, cfg_attribs, &cfg, 1, &num) || num < 1) {
    eglTerminate(dpy);
    return 0;
  }
  EGLint pb_attribs[] = {EGL_WIDTH, width, EGL_HEIGHT, height, EGL_NONE};
  EGLSurface surf = eglCreatePbufferSurface(dpy, cfg, pb_attribs);
  if (surf == EGL_NO_SURFACE) {
    eglTerminate(dpy);
    return 0;
  }
  EGLint ctx_attribs[] = {
      EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_COMPATIBILITY_PROFILE_BIT,
      EGL_NONE
  };
  EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctx_attribs);
  if (ctx == EGL_NO_CONTEXT) {
    eglDestroySurface(dpy, surf);
    eglTerminate(dpy);
    return 0;
  }
  if (!eglMakeCurrent(dpy, surf, surf, ctx)) {
    eglDestroyContext(dpy, ctx);
    eglDestroySurface(dpy, surf);
    eglTerminate(dpy);
    return 0;
  }
  OffscreenContext *state = (OffscreenContext *)malloc(sizeof(OffscreenContext));
  if (!state) {
    eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(dpy, ctx);
    eglDestroySurface(dpy, surf);
    eglTerminate(dpy);
    return 0;
  }
  state->display = dpy;
  state->surface = surf;
  state->context = ctx;
  return (jlong)(intptr_t)state;
}

JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_nDestroyContext(
    JNIEnv *env, jclass cls, jlong handle) {
  (void)env;
  (void)cls;
  OffscreenContext *state = (OffscreenContext *)(intptr_t)handle;
  if (!state) {
    return;
  }
  eglMakeCurrent(state->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
  eglDestroyContext(state->display, state->context);
  eglDestroySurface(state->display, state->surface);
  eglTerminate(state->display);
  free(state);
}

#define GL_FORWARD(method, params, call) \
  JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_##method params { \
    (void)e; (void)c; call; \
  }

GL_FORWARD(glAlphaFunc, (JNIEnv *e, jclass c, jint f, jfloat r), glAlphaFunc(f, r))
GL_FORWARD(glBindTexture, (JNIEnv *e, jclass c, jint t, jint id), glBindTexture(t, id))
GL_FORWARD(glBlendFunc, (JNIEnv *e, jclass c, jint s, jint d), glBlendFunc(s, d))
GL_FORWARD(glCallList, (JNIEnv *e, jclass c, jint l), glCallList(l))
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glCallLists(
    JNIEnv *e, jclass c, jint n, jobject b, jint off) {
  (void)c; glCallLists(n, GL_UNSIGNED_INT, buf_ptr(e, b, off));
}
GL_FORWARD(glClear, (JNIEnv *e, jclass c, jint m), glClear(m))
GL_FORWARD(glClearColor, (JNIEnv *e, jclass c, jfloat r, jfloat g, jfloat b, jfloat a), glClearColor(r, g, b, a))
GL_FORWARD(glClearDepth, (JNIEnv *e, jclass c, jdouble d), glClearDepth(d))
GL_FORWARD(glColor3f, (JNIEnv *e, jclass c, jfloat r, jfloat g, jfloat b), glColor3f(r, g, b))
GL_FORWARD(glColor4f, (JNIEnv *e, jclass c, jfloat r, jfloat g, jfloat b, jfloat a), glColor4f(r, g, b, a))
GL_FORWARD(glColorMask, (JNIEnv *e, jclass c, jboolean r, jboolean g, jboolean b, jboolean a), glColorMask(r, g, b, a))
GL_FORWARD(glColorMaterial, (JNIEnv *e, jclass c, jint f, jint m), glColorMaterial(f, m))
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glColorPointerBuf(
    JNIEnv *e, jclass c, jint s, jint t, jint st, jobject b, jint off) {
  (void)c; glColorPointer(s, t, st, buf_ptr(e, b, off));
}
GL_FORWARD(glColorPointerOff, (JNIEnv *e, jclass c, jint s, jint t, jint st, jlong off), glColorPointer(s, t, st, (const void *)(uintptr_t)off))
GL_FORWARD(glCullFace, (JNIEnv *e, jclass c, jint m), glCullFace(m))
GL_FORWARD(glDeleteLists, (JNIEnv *e, jclass c, jint l, jint r), glDeleteLists(l, r))
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glDeleteTextures(
    JNIEnv *e, jclass c, jint n, jobject b, jint off) {
  (void)c; glDeleteTextures(n, (const GLuint *)buf_ptr(e, b, off));
}
GL_FORWARD(glDepthFunc, (JNIEnv *e, jclass c, jint f), glDepthFunc(f))
GL_FORWARD(glDepthMask, (JNIEnv *e, jclass c, jboolean f), glDepthMask(f))
GL_FORWARD(glDisable, (JNIEnv *e, jclass c, jint cap), glDisable(cap))
GL_FORWARD(glDisableClientState, (JNIEnv *e, jclass c, jint cap), glDisableClientState(cap))
GL_FORWARD(glDrawArrays, (JNIEnv *e, jclass c, jint m, jint f, jint n), glDrawArrays(m, f, n))
GL_FORWARD(glEnable, (JNIEnv *e, jclass c, jint cap), glEnable(cap))
GL_FORWARD(glEnableClientState, (JNIEnv *e, jclass c, jint cap), glEnableClientState(cap))
GL_FORWARD(glEndList, (JNIEnv *e, jclass c), glEndList())
GL_FORWARD(glFinish, (JNIEnv *e, jclass c), glFinish())
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glFog(
    JNIEnv *e, jclass c, jint p, jobject b, jint off) {
  (void)c; glFogfv(p, (const GLfloat *)buf_ptr(e, b, off));
}
GL_FORWARD(glFogf, (JNIEnv *e, jclass c, jint p, jfloat v), glFogf(p, v))
GL_FORWARD(glFogi, (JNIEnv *e, jclass c, jint p, jint v), glFogi(p, v))
JNIEXPORT jint JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glGenLists(
    JNIEnv *e, jclass c, jint r) { (void)e; (void)c; return (jint)glGenLists(r); }
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glGenTextures(
    JNIEnv *e, jclass c, jint n, jobject b, jint off) {
  (void)c; glGenTextures(n, (GLuint *)buf_ptr_mut(e, b, off));
}
JNIEXPORT jint JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glGetError(
    JNIEnv *e, jclass c) { (void)e; (void)c; return (jint)glGetError(); }
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glGetFloat(
    JNIEnv *e, jclass c, jint p, jobject b, jint off) {
  (void)c; glGetFloatv(p, (GLfloat *)buf_ptr_mut(e, b, off));
}
JNIEXPORT jstring JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glGetString(
    JNIEnv *e, jclass c, jint name) {
  (void)c;
  const char *str = (const char *)glGetString(name);
  return str ? (*e)->NewStringUTF(e, str) : NULL;
}
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glLight(
    JNIEnv *e, jclass c, jint l, jint p, jobject b, jint off) {
  (void)c; glLightfv(l, p, (const GLfloat *)buf_ptr(e, b, off));
}
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glLightModel(
    JNIEnv *e, jclass c, jint p, jobject b, jint off) {
  (void)c; glLightModelfv(p, (const GLfloat *)buf_ptr(e, b, off));
}
GL_FORWARD(glLineWidth, (JNIEnv *e, jclass c, jfloat w), glLineWidth(w))
GL_FORWARD(glLoadIdentity, (JNIEnv *e, jclass c), glLoadIdentity())
GL_FORWARD(glMatrixMode, (JNIEnv *e, jclass c, jint m), glMatrixMode(m))
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glMultMatrix(
    JNIEnv *e, jclass c, jobject b, jint off) {
  (void)c; glMultMatrixf((const GLfloat *)buf_ptr(e, b, off));
}
GL_FORWARD(glNewList, (JNIEnv *e, jclass c, jint l, jint m), glNewList(l, m))
GL_FORWARD(glNormal3f, (JNIEnv *e, jclass c, jfloat x, jfloat y, jfloat z), glNormal3f(x, y, z))
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glNormalPointerBuf(
    JNIEnv *e, jclass c, jint t, jint st, jobject b, jint off) {
  (void)c; glNormalPointer(t, st, buf_ptr(e, b, off));
}
GL_FORWARD(glNormalPointerOff, (JNIEnv *e, jclass c, jint t, jint st, jlong off), glNormalPointer(t, st, (const void *)(uintptr_t)off))
GL_FORWARD(glOrtho, (JNIEnv *e, jclass c, jdouble l, jdouble r, jdouble b, jdouble t, jdouble n, jdouble f), glOrtho(l, r, b, t, n, f))
GL_FORWARD(glPixelStorei, (JNIEnv *e, jclass c, jint p, jint v), glPixelStorei(p, v))
GL_FORWARD(glPolygonOffset, (JNIEnv *e, jclass c, jfloat f, jfloat u), glPolygonOffset(f, u))
GL_FORWARD(glPopMatrix, (JNIEnv *e, jclass c), glPopMatrix())
GL_FORWARD(glPushMatrix, (JNIEnv *e, jclass c), glPushMatrix())
GL_FORWARD(glReadBuffer, (JNIEnv *e, jclass c, jint m), glReadBuffer(m))
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glReadPixels(
    JNIEnv *e, jclass c, jint x, jint y, jint w, jint h, jint fmt, jint t, jobject b, jint off) {
  (void)c; glReadPixels(x, y, w, h, fmt, t, buf_ptr_mut(e, b, off));
}
GL_FORWARD(glRotatef, (JNIEnv *e, jclass c, jfloat a, jfloat x, jfloat y, jfloat z), glRotatef(a, x, y, z))
GL_FORWARD(glScaled, (JNIEnv *e, jclass c, jdouble x, jdouble y, jdouble z), glScaled(x, y, z))
GL_FORWARD(glScalef, (JNIEnv *e, jclass c, jfloat x, jfloat y, jfloat z), glScalef(x, y, z))
GL_FORWARD(glShadeModel, (JNIEnv *e, jclass c, jint m), glShadeModel(m))
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glTexCoordPointerBuf(
    JNIEnv *e, jclass c, jint s, jint t, jint st, jobject b, jint off) {
  (void)c; glTexCoordPointer(s, t, st, buf_ptr(e, b, off));
}
GL_FORWARD(glTexCoordPointerOff, (JNIEnv *e, jclass c, jint s, jint t, jint st, jlong off), glTexCoordPointer(s, t, st, (const void *)(uintptr_t)off))
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glTexImage2D(
    JNIEnv *e, jclass c, jint tgt, jint lvl, jint ifmt, jint w, jint h, jint brd,
    jint fmt, jint t, jobject b, jint off) {
  (void)c; glTexImage2D(tgt, lvl, ifmt, w, h, brd, fmt, t, buf_ptr(e, b, off));
}
GL_FORWARD(glTexParameteri, (JNIEnv *e, jclass c, jint t, jint p, jint v), glTexParameteri(t, p, v))
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glTexSubImage2D(
    JNIEnv *e, jclass c, jint tgt, jint lvl, jint xo, jint yo, jint w, jint h,
    jint fmt, jint t, jobject b, jint off) {
  (void)c; glTexSubImage2D(tgt, lvl, xo, yo, w, h, fmt, t, buf_ptr(e, b, off));
}
GL_FORWARD(glTranslatef, (JNIEnv *e, jclass c, jfloat x, jfloat y, jfloat z), glTranslatef(x, y, z))
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glVertexPointerBuf(
    JNIEnv *e, jclass c, jint s, jint t, jint st, jobject b, jint off) {
  (void)c; glVertexPointer(s, t, st, buf_ptr(e, b, off));
}
GL_FORWARD(glVertexPointerOff, (JNIEnv *e, jclass c, jint s, jint t, jint st, jlong off), glVertexPointer(s, t, st, (const void *)(uintptr_t)off))
GL_FORWARD(glViewport, (JNIEnv *e, jclass c, jint x, jint y, jint w, jint h), glViewport(x, y, w, h))
JNIEXPORT jlong JNICALL Java_worldline_render_bridge_WorldlineGlBridge_bufferAddress(
    JNIEnv *e, jclass c, jobject b, jint off) {
  (void)c; return (jlong)(uintptr_t)buf_ptr(e, b, off);
}
JNIEXPORT jint JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glGenTexture(
    JNIEnv *e, jclass c) {
  (void)e; (void)c; GLuint id = 0; glGenTextures(1, &id); return (jint)id;
}
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glDeleteTexture(
    JNIEnv *e, jclass c, jint id) {
  (void)e; (void)c; GLuint tex = (GLuint)id; glDeleteTextures(1, &tex);
}
JNIEXPORT jint JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glGetInteger(
    JNIEnv *e, jclass c, jint p) {
  (void)e; (void)c; GLint v = 0; glGetIntegerv(p, &v); return (jint)v;
}
JNIEXPORT jint JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glGetTexLevelParameteri(
    JNIEnv *e, jclass c, jint tgt, jint lvl, jint p) {
  (void)e; (void)c; GLint v = 0; glGetTexLevelParameteriv(tgt, lvl, p, &v); return (jint)v;
}
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glGetTexImage(
    JNIEnv *e, jclass c, jint tgt, jint lvl, jint fmt, jint t, jobject b, jint off) {
  (void)c; glGetTexImage(tgt, lvl, fmt, t, buf_ptr_mut(e, b, off));
}
GL_FORWARD(glScissor, (JNIEnv *e, jclass c, jint x, jint y, jint w, jint h), glScissor(x, y, w, h))
GL_FORWARD(glTexParameterf, (JNIEnv *e, jclass c, jint t, jint p, jfloat v), glTexParameterf(t, p, v))
GL_FORWARD(glTranslated, (JNIEnv *e, jclass c, jdouble x, jdouble y, jdouble z), glTranslated(x, y, z))

typedef void (*PFN_GEN_QUERIES)(GLsizei, GLuint *);
typedef void (*PFN_BEGIN_QUERY)(GLenum, GLuint);
typedef void (*PFN_END_QUERY)(GLenum);
typedef void (*PFN_GET_QUERY_UIV)(GLuint, GLenum, GLuint *);

JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glGenQueries(
    JNIEnv *e, jclass c, jint n, jobject b, jint off) {
  (void)c;
  PFN_GEN_QUERIES fn = (PFN_GEN_QUERIES)eglGetProcAddress("glGenQueries");
  if (fn) {
    fn((GLsizei)n, (GLuint *)buf_ptr_mut(e, b, off));
  }
}
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glBeginQuery(
    JNIEnv *e, jclass c, jint target, jint id) {
  (void)e; (void)c;
  PFN_BEGIN_QUERY fn = (PFN_BEGIN_QUERY)eglGetProcAddress("glBeginQuery");
  if (fn) {
    fn((GLenum)target, (GLuint)id);
  }
}
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glEndQuery(
    JNIEnv *e, jclass c, jint target) {
  (void)e; (void)c;
  PFN_END_QUERY fn = (PFN_END_QUERY)eglGetProcAddress("glEndQuery");
  if (fn) {
    fn((GLenum)target);
  }
}
JNIEXPORT void JNICALL Java_worldline_render_bridge_WorldlineGlBridge_glGetQueryObjectuiv(
    JNIEnv *e, jclass c, jint id, jint pname, jobject b, jint off) {
  (void)c;
  PFN_GET_QUERY_UIV fn = (PFN_GET_QUERY_UIV)eglGetProcAddress("glGetQueryObjectuiv");
  if (fn) {
    fn((GLuint)id, (GLenum)pname, (GLuint *)buf_ptr_mut(e, b, off));
  }
}
