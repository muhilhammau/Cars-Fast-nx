/* cars_glue.c -- symbols the kept TASM files (tasm_gl.c, tasm_gldiag.c) still reference */
#include <stdint.h>

int tasm_game_w = 1280, tasm_game_h = 720;   /* set in port_run */

/* crosshair is a Spider-Man feature: report "menu" so it never draws */
int tasm_zone_is_menu(void) { return 1; }

/* PVRTC decoding (tasm_pvr.c) not carried over; 0 = no wrapper.
 * If Cars uses PVRTC textures the GPU will reject them: bring tasm_pvr.c back then. */
uintptr_t tasm_pvr_wrap(const char *name, uintptr_t real) { (void)name; (void)real; return 0; }

/* Game files that the engine opens from an absolute root path ("/DLC.info"),
 * and the animation/model aliases below. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <miniz/miniz.h>
#include "dcr_path.h"
#include "port_config.h"
#include "util.h"
#include "cars.h"

#define CARS_FILES_SUB "sdcard/data/" PORT_PACKAGE "/files"
#define CARS_ALIAS_SUB "data/files/cars_alias"

/* The 2015 data pack has no cos_*_00 models (costume 00 = the base car) and
 * no separate low-res race animation files. Serve the base entries from
 * Cars.bar under the names the engine asks for. */
typedef struct { const char *name, *arc, *entry; } AssetAlias;
static const AssetAlias k_aliases[] = {
  {"cos_MCQUEEN_00_low.bdae", "Cars.bar", "char_MCQUEEN_low.bdae"},
  {"cos_MCQUEEN_00_hi.bdae",  "Cars.bar", "MCQUEEN_high_ani.bdae"},
  {"cos_MATER_00_low.bdae",   "Cars.bar", "char_MATER_low.bdae"},
  {"cos_MATER_00_hi.bdae",    "Cars.bar", "MATER_high_ani.bdae"},
  {"cos_MATER__hi.bdae",      "Cars.bar", "MATER_high_ani.bdae"},
  {"char_MCQUEEN_low_ani_race.bdae", "Cars.bar", "char_MCQUEEN_low.bdae"},
  {"char_MATER_low_ani_race.bdae",   "Cars.bar", "char_MATER_low.bdae"},
  {"lightningmcqueen_low_d.tga",     "Costumes.bar", "cos_mcqueen_default_d.tga"},
};
#define N_ALIASES (sizeof k_aliases / sizeof k_aliases[0])

static int alias_for(const char *base) {
  for (unsigned i = 0; i < N_ALIASES; i++)
    if (!strcmp(base, k_aliases[i].name))
      return (int)i;
  return -1;
}

static char *read_whole_file(const char *path, size_t *len) {
  FILE *f = fopen(path, "rb");
  if (!f)
    return NULL;
  if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
  long sz = ftell(f);
  if (sz < 0 || fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
  char *buf = malloc((size_t)sz + 1);
  if (!buf) { fclose(f); return NULL; }
  size_t got = fread(buf, 1, (size_t)sz, f);
  fclose(f);
  buf[got] = 0;
  *len = got;
  return buf;
}

/* The engine's DLC.info reader gives up on a pack whose base64 metadata is
 * longer than its 1 KB buffer (pack 3 has 18 files = 1728 chars), and that
 * aborts the rest of the map: only packs 1 and 2 were loaded. Serve a copy
 * with the long entries last, and repair a stale DLCRequirement preference. */
/* Write the original as-is when no normalized copy can be made, so /DLC.info
 * never points at a missing file. */
static int copy_file(const char *dst, const char *data, size_t len) {
  FILE *f = fopen(dst, "wb");
  if (!f)
    return 0;
  int ok = fwrite(data, 1, len, f) == len;
  fclose(f);
  return ok;
}

static void prepare_dlc_info(const char *root) {
  char src[DCR_PATH_MAX], dst[DCR_PATH_MAX];
  snprintf(src, sizeof src, "%s/%s/DLC.info", root, CARS_FILES_SUB);
  snprintf(dst, sizeof dst, "%s/%s/DLC.info", root, CARS_ALIAS_SUB);
  size_t len = 0;
  char *buf = read_whole_file(src, &len);
  if (!buf)
    return;
  char *files = strstr(buf, "\"files\"");
  char *open = files ? strchr(files, '{') : NULL;
  char *end = open ? strchr(open + 1, '}') : NULL;
  if (!open || !end) {
    copy_file(dst, buf, len);
    free(buf);
    return;
  }
  struct { const char *s; size_t n; int longval; int id; } ent[32];
  int nent = 0, complete = 0;
  char *p = open + 1;
  while (p < end && nent < 32) {
    while (p < end && (*p == ',' || isspace((unsigned char)*p))) p++;
    if (p >= end) break; /* only whitespace left: every entry was read */
    if (*p != '"') break;
    char *ks = p;
    char *q = strchr(p + 1, '"');
    if (!q || q >= end) break;
    int id = atoi(ks + 1);
    p = q + 1;
    while (p < end && *p != ':') p++;
    if (p >= end) break;
    p++;
    while (p < end && isspace((unsigned char)*p)) p++;
    if (p >= end || *p != '"') break;
    char *vs = p;
    q = strchr(p + 1, '"');
    if (!q || q >= end) break;
    p = q + 1;
    if (!id) continue; /* not a pack id */
    ent[nent].s = ks;
    ent[nent].n = (size_t)(q + 1 - ks);
    ent[nent].longval = (q - vs - 1) >= 1024;
    ent[nent].id = id;
    nent++;
  }
  complete = p >= end; /* any break above leaves p before the closing brace */
  if (nent > 0 && complete) {
    FILE *f = fopen(dst, "wb");
    if (f) {
      fwrite(buf, 1, (size_t)(open + 1 - buf), f);
      int first = 1;
      for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < nent; i++) {
          if (ent[i].longval != pass) continue;
          if (!first) fputc(',', f);
          fwrite(ent[i].s, 1, ent[i].n, f);
          first = 0;
        }
      fwrite(end, 1, len - (size_t)(end - buf), f);
      fclose(f);
      debugPrintf("[alias] DLC.info normalized (%d packs)\n", nent);
    }
  } else {
    /* Parsing stopped early: never drop the entries that were not read. */
    copy_file(dst, buf, len);
    debugPrintf("[alias] DLC.info left in order (%d packs read)\n", nent);
    nent = 0;
  }
  /* A DLCRequirement cached before the fix only names the packs the old
   * reader saw; replace it with all pack ids in descending order. */
  int ids[32];
  for (int i = 0; i < nent; i++) ids[i] = ent[i].id;
  for (int i = 0; i < nent; i++)
    for (int j = i + 1; j < nent; j++)
      if (ids[j] > ids[i]) { int t = ids[i]; ids[i] = ids[j]; ids[j] = t; }
  char req[160];
  size_t rl = 0;
  for (int i = 0; i < nent; i++)
    if (ids[i] > 0 && rl + 16 < sizeof req)
      rl += (size_t)snprintf(req + rl, sizeof req - rl, "%d,", ids[i]);
  free(buf);
  if (!rl)
    return;
  char upath[DCR_PATH_MAX];
  snprintf(upath, sizeof upath, "%s/%s/UserDefaults.json", root, CARS_FILES_SUB);
  size_t ulen = 0;
  char *ub = read_whole_file(upath, &ulen);
  if (!ub)
    return;
  char *key = strstr(ub, "\"DLCRequirement\"");
  if (key) {
    char *c = strchr(key + 16, ':');
    char *q1 = c ? strchr(c, '"') : NULL;
    char *q2 = q1 ? strchr(q1 + 1, '"') : NULL;
    if (q1 && q2 && !(q2 - q1 - 1 == (long)rl && !strncmp(q1 + 1, req, rl))) {
      FILE *f = fopen(upath, "wb");
      if (f) {
        fwrite(ub, 1, (size_t)(q1 + 1 - ub), f);
        fwrite(req, 1, rl, f);
        fwrite(q2, 1, ulen - (size_t)(q2 - ub), f);
        fclose(f);
        debugPrintf("[alias] DLCRequirement repaired -> %s\n", req);
      }
    }
  }
  free(ub);
}

void cars_prepare_asset_aliases(void) {
  const char *root = dcr_game_root();
  char dir[DCR_PATH_MAX];
  /* The parents may be missing on a fresh SD card. */
  mkdir(root, 0777); /* already there: EEXIST is ignored */
  snprintf(dir, sizeof dir, "%s/data", root);
  mkdir(dir, 0777);
  snprintf(dir, sizeof dir, "%s/data/files", root);
  mkdir(dir, 0777);
  snprintf(dir, sizeof dir, "%s/%s", root, CARS_ALIAS_SUB);
  mkdir(dir, 0777);
  prepare_dlc_info(root);

  for (unsigned i = 0; i < N_ALIASES; i++) {
    char dst[DCR_PATH_MAX], arc[DCR_PATH_MAX];
    snprintf(dst, sizeof dst, "%s/%s/%s", root, CARS_ALIAS_SUB, k_aliases[i].name);
    struct stat st;
    if (stat(dst, &st) == 0 && st.st_size > 0)
      continue;
    snprintf(arc, sizeof arc, "%s/%s/%s", root, CARS_FILES_SUB, k_aliases[i].arc);
    mz_zip_archive zip;
    memset(&zip, 0, sizeof zip);
    if (!mz_zip_reader_init_file(&zip, arc, 0)) {
      debugPrintf("[alias] cannot open %s\n", arc);
      continue;
    }
    int idx = mz_zip_reader_locate_file(&zip, k_aliases[i].entry, NULL, 0);
    size_t len = 0;
    void *data = idx >= 0 ? mz_zip_reader_extract_to_heap(&zip, (mz_uint)idx, &len, 0) : NULL;
    mz_zip_reader_end(&zip);
    if (!data || !len) {
      debugPrintf("[alias] %s: %s not found in %s\n", k_aliases[i].name, k_aliases[i].entry,
                  k_aliases[i].arc);
      free(data);
      continue;
    }
    FILE *f = fopen(dst, "wb");
    int ok = f && fwrite(data, 1, len, f) == len;
    if (f)
      fclose(f);
    free(data);
    debugPrintf("[alias] %s <- %s:%s (%s, %u bytes)\n", k_aliases[i].name, k_aliases[i].arc,
                k_aliases[i].entry, ok ? "ok" : "write failed", (unsigned)len);
  }
}

/* port_path_fixup: the runtime maps /sdcard/Android/data/<pkg>/... to <root>/external/...;
 * keep the data in <root>/sdcard/data/<pkg>/... instead (like the TASM layout). */
const char *port_path_fixup(const char *real, char *out, size_t cap) {
  const char *root = dcr_game_root();
  size_t rl = strlen(root);
  if (!strncmp(real, root, rl) && !strncmp(real + rl, "/external/", 10)) {
    char tail[DCR_PATH_MAX];
    snprintf(tail, sizeof tail, "%s", real + rl + 10);   /* copy: real may be out */
    snprintf(out, cap, "%s/sdcard/data/" PORT_PACKAGE "/%s", root, tail);
    return out;
  }
  /* Flat files the engine opens from the root path: DLC.info is the
   * normalized copy, the rest live in the data folder. */
  if (!strcmp(real, "/DLC.info")) {
    char alias[DCR_PATH_MAX];
    snprintf(alias, sizeof alias, "%s/%s/DLC.info", root, CARS_ALIAS_SUB);
    struct stat st;
    if (stat(alias, &st) == 0 && st.st_size > 0) {
      snprintf(out, cap, "%s", alias);
      return out;
    }
    /* no alias copy: fall through to the plain data-folder file */
  }
  if (real[0] == '/' && real[1] && !strchr(real + 1, '/')) {
    char name[DCR_PATH_MAX], cand[DCR_PATH_MAX];
    snprintf(name, sizeof name, "%s", real + 1); /* copy: real may be out */
    snprintf(cand, sizeof cand, "%s/%s/%s", root, CARS_FILES_SUB, name);
    struct stat st;
    if (stat(cand, &st) == 0) {
      snprintf(out, cap, "%s", cand);
      return out;
    }
  }
  /* Loose-file fallback the engine tries when a .bar entry is missing. */
  const char *apk = strstr(real, "/cars.apk/");
  if (apk) {
    const char *base = apk + 10;
    if (strchr(base, '/'))
      return real;
    if (alias_for(base) >= 0) {
      snprintf(out, cap, "%s/%s/%s", root, CARS_ALIAS_SUB, base);
      return out;
    }
  }
  return real;
}
