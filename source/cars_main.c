/* cars_main.c -- Cars: Fast as Lightning: port_load and port_run. */
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <switch.h>
#include "dcr_path.h"
#include "dcr_setup.h"
#include "dcr_boost.h"
#include "emu_fixups.h"
#include "error.h"
#include "gl_layer.h"
#include "rt_applet.h"
#include "rt_boot.h"
#include "rt_cfg.h"
#include "rt_window.h"
#include "so_util.h"
#include "cars.h"
#include "util.h"
#include "watchdog.h"

static so_module g_mod;
static volatile int g_running;
CarsNative g_nat;
void *g_lib_cls;
int cars_game_w = 1280, cars_game_h = 720;

static const char *const k_libs[] = {"libCars.so"};
const RtSetupPlan port_setup_plan = {
    .libs = k_libs, .nlibs = 1, .libs_what = "Unpacking the game's libraries",
    .libs_p0 = 50, .libs_p1 = 800, .classes_p0 = 800, .classes_p1 = 950,
};
uint64_t dcr_boot_frames(void) { return dcr_gl_frames(); }

/* libCars.so's fixed-point VCVTs, rewritten for the A32 decoder Ryujinx has.
 * The pool must stay within the 32 MB branch range of the module's code, and
 * under an emulator that code is the heap staging buffer so_load keeps (see
 * so_load: emulator runs the image in place), so a heap pool is the one in
 * range. Never freed: the stubs branch into it for the rest of the run. */
#define CARS_EMU_POOL_WORDS (128 * 10) /* libCars.so has 35 fixed-point VCVT sites */
static void emu_fix_module(so_module *m) {
  static uint32_t *pool;
  if (!pool)
    pool = calloc(CARS_EMU_POOL_WORDS, sizeof(*pool));
  if (!pool)
    return;
  /* The engine is stripped (no function symbols for most of .text), so this
   * is the module scan: .text only, pc-relative literals skipped. */
  int n = dcr_emu_fix_module(m, pool, CARS_EMU_POOL_WORDS);
  debugPrintf("[emu] libCars.so: %d site(s) patched for the emulator\n", n);
}

static void load_one(so_module *m, const char *name) {
  char lib[DCR_PATH_MAX];
  rt_root_path(lib, sizeof lib, name);
  int rc = so_load(m, lib, NULL, PORT_SO_REGION_BYTES);
  if (rc) fatal_error("%s could not be loaded (%d).\n\n%s", name, rc, port_apk_help());
  if (so_relocate(m)) fatal_error("%s: relocation failed.", name);
  /* Before so_finalize: under an emulator the module still runs from its
   * writable staging buffer, which is where the fix writes. */
  if (dcr_is_emulator())
    emu_fix_module(m);
  int left = so_resolve(m, NULL, 0, 0);
  if (left) debugPrintf("[boot] WARNING: %d import(s) of %s unresolved\n", left, name);
  so_fix_kuser_helpers(m);
  so_finalize(m);
  so_flush_caches(m);
  debugPrintf("[boot] %s loaded\n", name);
}

/* android32 v2 lets an emulator pass as hardware (Ryubing accepts the
 * pseudo-handle); its A32 decoder still needs the fixed-point VCVT stubs.
 * What only an emulator allows: turning a heap page into code. Mesosphere
 * refuses it, so a success here means emulator. Returns 1 if this probe
 * turned the emulator paths on (the runtime's main.c ran too early for it). */
static int detect_emulator(void) {
  if (dcr_is_emulator())
    return 0;
  void *page = memalign(0x1000, 0x1000);
  if (!page)
    return 0;
  if (R_FAILED(svcSetProcessMemoryPermission(CUR_PROCESS_HANDLE, (u64)(uintptr_t)page, 0x1000, Perm_Rx))) {
    free(page);
    return 0;
  }
  dcr_set_emulator();
  return 1;
}

int port_load(const char *apk) {
  if (detect_emulator())
    dcr_emu_fix_self(); /* Mesa's fixed-point VCVTs, before the first GL call */
  dcr_setup_from_apk(apk);
  cars_prepare_asset_aliases();
  load_one(&g_mod, "libCars.so"); /* libgenerator.so (HDIDFV only): not loaded, Java side stubbed */
  return 0;
}

static CarsFn find(const char *suffix, int required) {
  char sym[160];
  snprintf(sym, sizeof sym, CARS_SYM "%s", suffix);
  CarsFn f = (CarsFn)so_try_find_addr_rx(&g_mod, sym);
  if (required && !f) fatal_error("libCars.so has no %s", suffix);
  debugPrintf("[boot] native %s: %s\n", suffix, f ? "found" : "MISSING");
  return f;
}

static void find_natives(void) {
  g_nat.set_paths = find("GL2JNILib_setPaths", 1);
  g_nat.init = find("GL2JNILib_init", 1);
  g_nat.init_gl = find("GL2JNILib_initGL", 1);
  g_nat.resize = find("GL2JNILib_resize", 1);
  g_nat.step = find("GL2JNILib_step", 1);
  g_nat.on_pause = find("GL2JNILib_onPause", 0);
  g_nat.on_resume = find("GL2JNILib_onResume", 0);
  g_nat.destroy = find("GL2JNILib_destroy", 0);
  g_nat.touch_event = find("GL2JNILib_touchEvent", 0);
  g_nat.key_down = find("GL2JNILib_OnKeyDown", 0);
  g_nat.key_up = find("GL2JNILib_OnKeyUp", 0);
  g_nat.gamepad_key = find("GL2JNILib_GamepadKeyEvent", 0);
  g_nat.analog_stick = find("GL2JNILib_AnalogicStickEvent", 0);
  g_nat.gyro = find("GL2JNILib_gyroscopeEvent", 0);
  g_nat.state_changed = find("GL2JNILib_stateChanged", 0);
  g_nat.init_view_settings = find("GL2JNILib_InitViewSettings", 0);
  g_nat.get_view_settings = find("GL2JNILib_getViewSettings", 0);
  g_nat.remove_device = find("GL2JNILib_RemoveDevice", 0);
  g_nat.on_video_finished = find("GLUtils_SUtils_onVideoFinished", 0);
  g_nat.kb_send = find("GLUtils_SUtils_nativeSendKeyboardData", 0);
  g_nat.kb_closed = find("GL2JNILib_OnKeyboardClosed", 0);
}

/* nativeInit-style natives, class names confirmed by dexinfo.py:
 * DataSharing.nativeInit()V, GLUtils/Device.nativeInit()V, GLUtils/SUtils.nativeInit()V,
 * OLSLib.NativeInit(String,String)V, SendInfo.initMethods()V. They cache Java method IDs,
 * so the JNI table must already answer the lookups. (PushNotification/SimplifiedAndroidUtils.nativeInit
 * was not part of the dexinfo filter: add it only if the first log asks for that class.) */
static const struct { const char *sym, *cls; } k_inits[] = {
  {"GLUtils_Device_nativeInit", CARS_BASE "/GLUtils/Device"},
  {"GLUtils_SUtils_nativeInit", CARS_BASE "/GLUtils/SUtils"},
  {"DataSharing_nativeInit",    CARS_BASE "/DataSharing"},
  {"SendInfo_initMethods",      CARS_BASE "/SendInfo"},
};

static void call_inits(void *env) {
  for (size_t i = 0; i < sizeof k_inits / sizeof k_inits[0]; i++) {
    CarsFn f = find(k_inits[i].sym, 0);
    if (!f) continue;
    f(env, jni_class(k_inits[i].cls)->obj, 0, 0, 0, 0, 0, 0);
    debugPrintf("[boot] %s called\n", k_inits[i].sym);
  }
  CarsFn ols = find("OLSLib_NativeInit", 0); /* (String,String): the 2 strings are unknown, pass "" */
  if (ols) {
    uint32_t e = (uint32_t)(uintptr_t)jni_str("");
    ols(env, jni_class(CARS_BASE "/OLSLib")->obj, e, e, 0, 0, 0, 0);
  }
}

static volatile int g_video_pending, g_video_calls;
void cars_video_request(void) { g_video_pending = 1; g_video_calls++; }
int cars_video_take(void) { int v = g_video_pending; g_video_pending = 0; return v; }
int cars_video_calls(void) { return g_video_calls; }

void port_focus_lost(void)   { if (g_running && g_nat.on_pause)  g_nat.on_pause(g_jni_env, g_lib_cls, 0, 0, 0, 0, 0, 0); }
void port_focus_gained(void) { if (g_running && g_nat.on_resume) g_nat.on_resume(g_jni_env, g_lib_cls, 0, 0, 0, 0, 0, 0); }
void port_process_frozen(unsigned count) {
  debugPrintf("[game] process held (freeze %u)\n", count);
}

void port_run(void) {
  so_execute_init_array(&g_mod);
  jni_init();
  void *env = g_jni_env;
  g_lib_cls = jni_class(CARS_CLS_LIB)->obj;
  find_natives();

  /* JNI_OnLoad is at 0x10d30c: stores the JavaVM, caches classes. */
  jint (*on_load)(void *, void *) = (jint (*)(void *, void *))so_try_find_addr_rx(&g_mod, "JNI_OnLoad");
  if (on_load) debugPrintf("[boot] JNI_OnLoad -> 0x%x\n", (unsigned)on_load(g_jni_vm, NULL));

  call_inits(env);

  if (!tasm_egl_ensure()) fatal_error("No GLES 2 context could be made.\nSee debug.log.");
  int w = 1280, h = 720;
  dcr_window_size(&w, &h);
  cars_game_w = w; cars_game_h = h;
  { extern int tasm_game_w, tasm_game_h; tasm_game_w = w; tasm_game_h = h; }

  /* setPaths(String,String,String): the meaning of the three strings is not in the
   * dex listing. Guess: APK, external data folder, internal files folder. Check the
   * [path] lines in debug.log for what the game opens, then adjust. */
  uint32_t apk = (uint32_t)(uintptr_t)jni_str(dcr_apk_path());
  uint32_t ext = (uint32_t)(uintptr_t)jni_str("/sdcard/Android/data/" PORT_PACKAGE "/files");
  uint32_t in  = (uint32_t)(uintptr_t)jni_str("/data/data/" PORT_PACKAGE "/files");
  if (g_nat.init_view_settings) g_nat.init_view_settings(env, g_lib_cls, 0, 0, 0, 0, 0, 0);
  g_nat.set_paths(env, g_lib_cls, apk, ext, in, 0, 0, 0);
  g_nat.init(env, g_lib_cls, 0, 0, 0, 0, 0, 0);
  g_nat.init_gl(env, g_lib_cls, 0, 0, 0, 0, 0, 0);
  g_nat.resize(env, g_lib_cls, (uint32_t)w, (uint32_t)h, 0, 0, 0, 0);

  cars_input_init();
  g_running = 1;
  port_focus_gained();
  dcr_watchdog_start();
  debugPrintf("[boot] the game is running (%dx%d)\n", w, h);

  while (!rt_exit_requested() && appletMainLoop()) {
    rt_applet_poll();
    if (!rt_focused()) { dcr_boost_idle(); svcSleepThread(50000000ll); continue; }
    if (cars_video_take() && g_nat.on_video_finished)
      g_nat.on_video_finished(env, jni_class(CARS_CLS_SUTILS)->obj, 0, 0, 0, 0, 0, 0);
    cars_input_poll(); /* touch; gamepad TODO: GamepadKeyEvent / AnalogicStickEvent */

    g_nat.step(env, g_lib_cls, 0, 0, 0, 0, 0, 0);
    tasm_egl_swap(); /* assumption: step() does not swap itself (GLSurfaceView has a skip-swap counter: check) */
  }
  rt_applet_stop();
  log_flush_ring();
  g_running = 0;
}


