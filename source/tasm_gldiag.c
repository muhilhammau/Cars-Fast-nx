/* tasm_gldiag.c -- what Cars still needs on top of the runtime's renderer.
 *
 * This file used to be the Gangstar Miami Vindication "why is the screen
 * black" layer: per-draw tracing with vertex/uniform dumps, framebuffer and
 * program probes, a software fixed-function matrix stack, 800x480 letterbox
 * scaling and -- worst of it -- a hardcoded cutscene matrix substituted for
 * any matrix that arrived with a NaN. None of that suits Cars: the engine is
 * shader-only (no fixed-function calls), draws 1280x720 into a 1280x720
 * surface, and the runtime already presents the frame. The per-draw work was
 * also the reason debug.log grew past 600 KB per run.
 *
 * Two things are left, both real:
 *   1. GLSL ES 1.00 wants every #extension before any other statement, and
 *      the engine emits them after the precision block; Mesa 20.1 rejects
 *      that ("moved 106 byte(s) of #extension lines to the top" in the log).
 *   2. A shader that fails to compile or link is logged with its info log,
 *      so the failure is visible instead of a silently black draw.
 *
 * [debug] gl_trace = true adds the first matrices the engine uploads and the
 * viewports it sets. A NaN upload is always reported: that is a fault in the
 * engine's camera, not a trace (the sanitizer that used to hide it is gone,
 * see the step-1 notes in the port's history). MIT.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <GLES2/gl2.h>
#include <switch.h>

#include "cars.h"
#include "rt_cfg.h"
#include "rt_window.h"
#include "util.h"

extern int cars_game_w, cars_game_h;
extern int tasm_game_w, tasm_game_h;

static int g_trace = -1;

/* Tracking for gameplay verification: whether SceneFrameTime has ever been
 * non-zero (gameplay started) and the latest WVP zero/non-zero state. */
static int g_wvp_zero = 1;
static int g_sceneframetime_nonzero = 0;
static float g_last_sceneframetime = 0.0f;
/* Bone palettes come as a matrix array (count > 4): uploaded only while the
 * engine's skinning is on (DebugEnableSkinning). */
static unsigned g_skin_uploads, g_skin_max;
static int trace_on(void) {
  if (g_trace < 0)
    g_trace = rt_config_bool("debug", "gl_trace");
  return g_trace;
}

/* ---------------------------------------------------------------- shaders -- */

/* #extension lines to the top (after a leading #version), in the order they
 * appeared. A line qualifies only when it starts with it: matching anywhere in
 * the line also catches mentions inside comments and moves words, which broke
 * a shader the first time this was rewritten. */
static void hoist_ext(GLuint s) {
  GLint len = 0;
  glGetShaderiv(s, GL_SHADER_SOURCE_LENGTH, &len);
  if (len < 16 || len > 262144)
    return;
  char *src = (char *)malloc((size_t)len + 2);
  char *ext = (char *)malloc((size_t)len + 2);
  char *rest = (char *)malloc((size_t)len + 2);
  char *out = (char *)malloc((size_t)len + 4);
  if (!src || !ext || !rest || !out)
    goto done;
  {
    GLsizei got = 0;
    glGetShaderSource(s, len, &got, src);
    src[got] = 0;
    size_t ne = 0, nr = 0;
    for (const char *p = src; *p;) {
      const char *e = strchr(p, '\n');
      size_t n = e ? (size_t)(e - p) + 1 : strlen(p);
      const char *q = p;
      while (q < p + n && (*q == ' ' || *q == '\t'))
        q++;
      if (strncmp(q, "#extension", 10) == 0) {
        memcpy(ext + ne, p, n);
        ne += n;
        if (!e)
          ext[ne++] = '\n';
      } else {
        memcpy(rest + nr, p, n);
        nr += n;
      }
      p += n;
    }
    if (ne) {
      size_t vn = 0;
      if (nr >= 8 && strncmp(rest, "#version", 8) == 0) {
        const char *e = (const char *)memchr(rest, '\n', nr);
        vn = e ? (size_t)(e - rest) + 1 : nr;
      }
      memcpy(out, rest, vn);
      memcpy(out + vn, ext, ne);
      memcpy(out + vn + ne, rest + vn, nr - vn);
      out[nr + ne] = 0;
      const char *sp = out;
      glShaderSource(s, 1, &sp, NULL);
      static int logged;
      if (logged < 4) {
        logged++;
        debugPrintf("[gl-shader] shader %u: moved %u byte(s) of #extension lines to the top\n", (unsigned)s,
                    (unsigned)ne);
      }
    }
  }
done:
  free(src); free(ext); free(rest); free(out);
}

static void shader_info(const char *what, GLuint obj, void (*getiv)(GLuint, GLenum, GLint *),
                        void (*getlog)(GLuint, GLsizei, GLsizei *, char *), GLboolean ok) {
  if (ok)
    return;
  static int budget = 12;
  if (budget-- <= 0)
    return;
  GLint len = 0;
  getiv(obj, GL_INFO_LOG_LENGTH, &len);
  if (len <= 0)
    len = 1;
  if (len > 4096)
    len = 4096;
  char *log = (char *)malloc((size_t)len + 1);
  if (!log) {
    debugPrintf("[gl-shader] %s %u FAILED (no memory for its log)\n", what, (unsigned)obj);
    return;
  }
  GLsizei got = 0;
  getlog(obj, len, &got, log);
  if (got < 0)
    got = 0;
  log[got] = 0;
  debugPrintf("[gl-shader] %s %u FAILED:\n%s\n", what, (unsigned)obj, log);
  free(log);
}

static void (*r_glCompileShader)(GLuint);
static void (*r_glLinkProgram)(GLuint);
static void (*r_glUniformMatrix4fv)(GLint, GLsizei, GLboolean, const GLfloat *);

static void w_glCompileShader(GLuint s) {
  hoist_ext(s);
  r_glCompileShader(s);
  GLint ok = 0;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  shader_info("shader", s, glGetShaderiv, glGetShaderInfoLog, ok ? GL_TRUE : GL_FALSE);
}

static void w_glLinkProgram(GLuint p) {
  r_glLinkProgram(p);
  GLint ok = 0;
  glGetProgramiv(p, GL_LINK_STATUS, &ok);
  shader_info("program", p, glGetProgramiv, glGetProgramInfoLog, ok ? GL_TRUE : GL_FALSE);
}

/* ------------------------------------------------------- the engine's view -- */

static void log_screen_once(void) {
  static int done;
  if (done)
    return;
  done = 1;
  int ww = 0, wh = 0;
  dcr_window_size(&ww, &wh);
  GLint vp[4] = {0}, sb[4] = {0}, mv[2] = {0};
  glGetIntegerv(0x0BA2, vp); /* GL_VIEWPORT */
  glGetIntegerv(0x0C10, sb); /* GL_SCISSOR_BOX */
  glGetIntegerv(0x0D3A, mv); /* GL_MAX_VIEWPORT_DIMS */
  debugPrintf("[screen] window %dx%d | cars_game %dx%d | tasm_game %dx%d | viewport %d,%d %dx%d | "
              "scissor %d,%d %dx%d | max viewport %dx%d\n",
              ww, wh, cars_game_w, cars_game_h, tasm_game_w, tasm_game_h, (int)vp[0], (int)vp[1],
              (int)vp[2], (int)vp[3], (int)sb[0], (int)sb[1], (int)sb[2], (int)sb[3], (int)mv[0], (int)mv[1]);
}

/* The matrices the engine hands the shader: the first few with gl_trace, and
 * always the ones carrying a NaN (eight of those). A NaN upload also prints
 * the viewport and scissor the pass is under: a zero-sized region is the
 * cheapest way for an aspect of width/height to come out 0/0. */
static void view_now(char *buf, size_t len) {
  GLint fb = 0, vp[4] = {0}, sc[4] = {0};
  glGetIntegerv(0x8CA6, &fb); /* GL_FRAMEBUFFER_BINDING */
  glGetIntegerv(0x0BA2, vp);  /* GL_VIEWPORT */
  glGetIntegerv(0x0C10, sc);  /* GL_SCISSOR_BOX */
  snprintf(buf, len, "fbo=%d vp=%d,%d %dx%d scissor=%d,%d %dx%d", (int)fb, (int)vp[0], (int)vp[1],
           (int)vp[2], (int)vp[3], (int)sc[0], (int)sc[1], (int)sc[2], (int)sc[3]);
}

/* Every uniform of the program that is bound right now: what the engine feeds
 * the shader on this frame. A NaN frame and a clean one of the same program
 * then differ only in the numbers, which is how the degenerate input shows. */
static void dump_uniforms(const char *tag) {
  GLint prog = 0, n = 0;
  glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
  if (prog <= 0)
    return;
  glGetProgramiv((GLuint)prog, GL_ACTIVE_UNIFORMS, &n);
  debugPrintf("[udump] %s prog=%d uniforms=%d\n", tag, (int)prog, (int)n);
  for (GLint i = 0; i < n && i < 24; i++) {
    char name[64];
    GLsizei len = 0;
    GLint size = 0;
    GLenum type = 0;
    name[0] = 0;
    glGetActiveUniform((GLuint)prog, (GLuint)i, sizeof name, &len, &size, &type, name);
    GLint loc = glGetUniformLocation((GLuint)prog, name);
    if (loc < 0)
      continue;
    if (type == GL_FLOAT_MAT4) {
      GLfloat v[16] = {0};
      glGetUniformfv((GLuint)prog, loc, v);
      int bad = 0;
      for (int k = 0; k < 16; k++)
        if (isnan(v[k])) { bad = 1; break; }
      /* Track WVP zero/non-zero state for gameplay verification. */
      if (strcmp(name, "WorldViewProjectionMatrix") == 0) {
        int allzero = 1;
        for (int k = 0; k < 16; k++)
          if (v[k] != 0.0f) { allzero = 0; break; }
        g_wvp_zero = allzero;
      }
      debugPrintf("[udump]   %s mat4 nan=%d : %g %g %g %g | %g %g %g %g | %g %g %g %g | %g %g %g %g\n", name, bad,
                  (double)v[0], (double)v[1], (double)v[2], (double)v[3], (double)v[4], (double)v[5],
                  (double)v[6], (double)v[7], (double)v[8], (double)v[9], (double)v[10], (double)v[11],
                  (double)v[12], (double)v[13], (double)v[14], (double)v[15]);
    } else if (type == GL_FLOAT_VEC4 || type == GL_FLOAT_VEC3 || type == GL_FLOAT_VEC2 || type == GL_FLOAT) {
      GLfloat v[4] = {0};
      glGetUniformfv((GLuint)prog, loc, v);
      /* Track SceneFrameTime for gameplay verification. */
      if (strcmp(name, "SceneFrameTime") == 0) {
        g_last_sceneframetime = v[0];
        if (v[0] != 0.0f)
          g_sceneframetime_nonzero = 1;
      }
      debugPrintf("[udump]   %s f : %g %g %g %g\n", name, (double)v[0], (double)v[1], (double)v[2], (double)v[3]);
    } else if (type == GL_INT || type == GL_BOOL || type == GL_SAMPLER_2D || type == GL_SAMPLER_CUBE) {
      GLint v[4] = {0};
      glGetUniformiv((GLuint)prog, loc, v);
      debugPrintf("[udump]   %s i : %d\n", name, (int)v[0]);
    } else {
      debugPrintf("[udump]   %s type=0x%x\n", name, (unsigned)type);
    }
  }
}

static void log_matrix(GLint loc, GLsizei count, GLboolean transpose, const GLfloat *m) {
  static int n, nan_seen;
  int nan = 0;
  for (int i = 0; i < 16; i++)
    if (isnan(m[i])) { nan = 1; break; }
  n++;
  /* The first matrix upload of each program while tracing (the clean side of
   * the comparison): before the line cap below, so a program that first
   * appears late in the run is still dumped. */
  static GLint seen[8], nan_prog[4];
  static int nseen, nan_dumps, n_nanprog, clean_after[4];
  if (!nan && trace_on()) {
    GLint prog = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
    int known = 0;
    for (int i = 0; i < nseen; i++)
      if (seen[i] == prog)
        known = 1;
    if (!known && nseen < 8) {
      seen[nseen++] = prog;
      dump_uniforms("clean");
    }
    /* A program that already showed a NaN once: its next clean upload is the
     * comparison (same shader, same uniforms, only the numbers differ). */
    for (int i = 0; i < n_nanprog; i++)
      if (nan_prog[i] == prog && clean_after[i] < 2) {
        clean_after[i]++;
        dump_uniforms("clean-after-nan");
      }
  }
  /* With [debug] gl_trace the clean uploads are logged too, capped at 200; a
   * NaN upload is always logged, up to eight, each with its uniforms. */
  int show = nan ? nan_seen < 8 : (trace_on() && n <= 200);
  if (nan) {
    if (!show)
      return;
    nan_seen++;
    GLint prog = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
    int known = 0;
    for (int i = 0; i < n_nanprog; i++)
      if (nan_prog[i] == prog)
        known = 1;
    if (!known && n_nanprog < 4)
      nan_prog[n_nanprog++] = prog;
    if (nan_dumps < 4) {
      nan_dumps++;
      dump_uniforms("nan");
    }
  } else if (!show)
    return;
  char v[96] = "";
  view_now(v, sizeof v);
  debugPrintf("[mat] loc=%d count=%d nan=%d transpose=%d vid=%d | %g %g %g %g | %g %g %g %g | %g %g %g %g | %g %g %g %g %s\n",
              (int)loc, (int)count, nan, (int)transpose, cars_video_calls(), (double)m[0], (double)m[1], (double)m[2], (double)m[3],
              (double)m[4], (double)m[5], (double)m[6], (double)m[7], (double)m[8], (double)m[9],
              (double)m[10], (double)m[11], (double)m[12], (double)m[13], (double)m[14], (double)m[15],
              v);
}

static void w_glUniformMatrix4fv(GLint loc, GLsizei count, GLboolean transpose, const GLfloat *value) {
  log_screen_once();
  r_glUniformMatrix4fv(loc, count, transpose, value);
  if (count > 4) {
    g_skin_uploads++;
    if ((unsigned)count > g_skin_max)
      g_skin_max = (unsigned)count;
  }
  /* After the upload, so the uniform dump reads the values the shader will
   * actually see on this frame. */
  if (count > 0 && count <= 4 && value)
    log_matrix(loc, count, transpose, value);
}

/* An empty scissor/rect is what turns a "visible size" into 0x0 and an aspect
 * into 0/0; log those always (they are a fault, not a trace), once each value. */
static void (*r_glScissor)(GLint, GLint, GLsizei, GLsizei);
static void w_glScissor(GLint x, GLint y, GLsizei w, GLsizei h) {
  static GLint lx = 1, ly = 1, lw = 1, lh = 1;
  static int budget = 12;
  if ((w <= 0 || h <= 0) && budget > 0 && (x != lx || y != ly || w != lw || h != lh)) {
    budget--;
    lx = x; ly = y; lw = w; lh = h;
    debugPrintf("[gl] empty scissor %d,%d %dx%d (%s)\n", (int)x, (int)y, (int)w, (int)h,
                trace_on() ? "trace" : "always");
  }
  r_glScissor(x, y, w, h);
}

static void (*r_glViewport)(GLint, GLint, GLsizei, GLsizei);
static void w_glViewport(GLint x, GLint y, GLsizei w, GLsizei h) {
  if (trace_on()) {
    static int n;
    if (n < 12) {
      n++;
      debugPrintf("[gl] glViewport %d %d %d %d\n", (int)x, (int)y, (int)w, (int)h);
    }
  }
  r_glViewport(x, y, w, h);
}

/* ------------------------------------------------------------------ hooks -- */

void port_gl_before_swap(void) {
  /* One line a second: enough to see the frame loop and its rate, cheap. */
  static u64 t0;
  static unsigned n;
  static unsigned frame;
  frame++;
  u64 t = armTicksToNs(armGetSystemTick());
  if (!t0)
    t0 = t;
  n++;
  if (t - t0 >= 1000000000ull) {
    debugPrintf("[fps] %u frames in %llu ms\n",
                n, (unsigned long long)((t - t0) / 1000000ull));
    t0 = t;
    n = 0;
  }
  /* Periodic uniform dump every 300 frames, only when gl_trace is on. */
  if (trace_on() && frame % 300 == 0) {
    GLint prog = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
    if (prog > 0) {
      debugPrintf("[periodic] frame=%u prog=%d wvp_zero=%d sceneframetime=%.4g skin_uploads=%u "
                  "skin_max=%u\n",
                  frame, (int)prog, g_wvp_zero, (double)g_last_sceneframetime, g_skin_uploads,
                  g_skin_max);
      dump_uniforms("periodic");
    }
  }
}

#define WRAP(nm)                                                                        \
  if (!strcmp(name, #nm)) {                                                             \
    r_##nm = (__typeof__(r_##nm))real;                                                  \
    return (uintptr_t)w_##nm;                                                           \
  }

uintptr_t port_gl_wrap(const char *name, uintptr_t real) {
  WRAP(glCompileShader)
  WRAP(glLinkProgram)
  WRAP(glUniformMatrix4fv)
  WRAP(glViewport)
  WRAP(glScissor)
  return 0;
}
