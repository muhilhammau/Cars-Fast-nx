# patch_step1.py -- langkah 1: buang tameng NaN (sanitize_matrix4fv) dari
# source/tasm_gldiag.c dan ganti dengan pencatatan: ukuran layar yang engine
# lihat, dan matriks yang ia serahkan ke shader.
import io, re, sys

path = 'source/tasm_gldiag.c'
src = open(path, encoding='utf-8').read()

start = src.index('static void sanitize_matrix4fv')
# the block ends with the closing brace of w_glUniformMatrix4fv
end_anchor = 'r_glUniformMatrix4fv(loc, count, transpose, value);'
i = src.index(end_anchor, start)
end = src.index('\n}\n', i) + len('\n}\n')

new = r'''/* Langkah 1: tameng NaN dibuang. Yang tersisa hanya pencatatan --- matriks
 * apa yang engine serahkan ke shader, dan ukuran layar yang ia lihat. NaN di
 * baris 0-1 (clip x/y) dengan baris 2-3 sehat berarti aspect 0/0 di engine,
 * bukan shader yang rusak; matriks potret hardcode sebelumnya justru
 * menyembunyikan itu. */
#define MATRIX_LOG_EARLY 16
extern int cars_game_w, cars_game_h;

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

/* The matrices the engine hands the shader: the first few of the run, then
 * only the ones that carry a NaN (eight of those). */
static void log_matrix(GLint loc, GLsizei count, const GLfloat *m) {
  static int n, nan_seen;
  int nan = 0;
  for (int i = 0; i < 16; i++)
    if (isnan(m[i])) { nan = 1; break; }
  if (!nan && n >= MATRIX_LOG_EARLY)
    return;
  n++;
  if (nan && nan_seen >= 8)
    return;
  if (nan)
    nan_seen++;
  debugPrintf("[mat] loc=%d count=%d nan=%d | %g %g %g %g | %g %g %g %g | %g %g %g %g | %g %g %g %g\n",
              (int)loc, (int)count, nan, (double)m[0], (double)m[1], (double)m[2], (double)m[3],
              (double)m[4], (double)m[5], (double)m[6], (double)m[7], (double)m[8], (double)m[9],
              (double)m[10], (double)m[11], (double)m[12], (double)m[13], (double)m[14], (double)m[15]);
}

static void w_glUniformMatrix4fv(GLint loc, GLsizei count, GLboolean transpose, const GLfloat *value) {
  log_screen_once();
  if (count > 0 && count <= 4 && value)
    log_matrix(loc, count, value);
  r_glUniformMatrix4fv(loc, count, transpose, value);
}
'''

src = src[:start] + new + src[end:]
open(path, 'w', encoding='utf-8', newline='').write(src)
print('patched', path)
print('sanitize left:', 'sanitize_matrix4fv' in src, '| cutscene_wvp left:', 'cutscene_wvp' in src)
print('matfix left:', src.count('matfix'))
