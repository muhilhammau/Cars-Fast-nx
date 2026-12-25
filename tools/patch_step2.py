# patch_step2.py -- restore the proven #extension hoist (line starts with it,
# #version kept first) inside the trimmed tasm_gldiag.c, keeping its logging.
path = 'source/tasm_gldiag.c'
src = open(path, encoding='utf-8').read()

start = src.index('/* #extension lines to the top, in the order they appeared. */')
end_marker = 'done:\n  free(src); free(ext); free(rest); free(out);\n}\n'
end = src.index(end_marker) + len(end_marker)

new = r'''/* #extension lines to the top (after a leading #version), in the order they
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
'''

src = src[:start] + new + src[end:]
open(path, 'w', encoding='utf-8', newline='').write(src)
print('hoist restored; strstr lines left:', src.count('#extension lines to the top'))
