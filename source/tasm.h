/* gmv.h -- what the The Amazing Spider-Man port's files share. MIT.
 *
 * The Amazing Spider-Man (Gameloft, com.gameloft.android.GAND.GloftAMHP):
 * libSpiderMan.so is the whole game (the APK has no libStormGLOFT); its
 * libGLiveIAP.so is not loaded. The natives are static JNI functions on Game,
 * GameRenderer and GameGLSurfaceView (the symbol names have no "ML_" part).
 */

#ifndef TASM_H
#define TASM_H

#include <stddef.h>
#include <stdint.h>

#include "jni.h"

/* The Java classes the engine calls into / looks static methods up on. */
#define TASM_BASE      "com/gameloft/android/GAND/GloftAMHP"
#define TASM_CLS_GAME  TASM_BASE "/Game"               /* the activity */
#define TASM_CLS_REND  TASM_BASE "/GameRenderer"    /* the GLSurfaceView renderer */
#define TASM_CLS_VIEW  TASM_BASE "/GameGLSurfaceView"
#define TASM_CLS_RES    TASM_BASE "/GLResLoader"
#define TASM_CLS_MEDIA  TASM_BASE "/GLMediaPlayer"

/* ---------------------------------------------------------------- tasm_gl.c */
/* The EGL display, config, window surface and a GLES 2 context: what Java's
 * GLSurfaceView made. Idempotent; 1 when the context is current here. Call it
 * before GameRenderer_nativeInit (appInit creates GL objects). */
int tasm_egl_ensure(void);
void tasm_egl_view_settings(int pixel, int depth, int stencil, int csaa);
int tasm_egl_set_current(int id);
/* eglSwapBuffers: the engine asks for it through GameRenderer.swapEGLBuffers(). */
void tasm_egl_swap(void);
void tasm_crosshair_draw(void);
/* Menu vs gameplay as the wrapper sees it (crosshair only; 9mm: always menu). */
void tasm_zone_note(const char *path);
int tasm_zone_is_menu(void);

/* ---------------------------------------------------------------- tasm_audio.c */
/* android.media.AudioTrack over audout; the handlers are in tasm_java.c's table. */
JNI_H_DECL(tasm_at_init);
JNI_H_DECL(tasm_at_min_buffer);
JNI_H_DECL(tasm_at_native_rate);
JNI_H_DECL(tasm_at_play);
JNI_H_DECL(tasm_at_pause);
JNI_H_DECL(tasm_at_stop);
JNI_H_DECL(tasm_at_release);
JNI_H_DECL(tasm_at_write);
JNI_H_DECL(tasm_at_state);
void tasm_audio_pause(int paused);

/* ---------------------------------------------------------------- tasm_input.c */
void tasm_input_init(void);
void tasm_input_poll(void); /* once per frame, before render */

/* ---------------------------------------------------------------- the natives */
/* libSpiderMan.so's exports, resolved by tasm_main.c (see docs: argument
 * meaning read from the ARM code, not from names).
 *   GameRenderer_nativeInit(env, cls, a, b, c): first call -> appInit(a, b, c);
 *       later calls only set mbOGLLostContext. a,b are most likely the screen
 *       size; what c is is not settled yet.
 *   GameRenderer_nativeResize / nativeDestroy only log.
 *   GameRenderer_nativeRender ignores its arguments.
 *   TouchPressed/Moved/Released(env, cls, i1, i2, i3): three ints each.
 *   Orientation / Accelerometer(env, cls, x, y, z): three 32-bit floats, passed
 *       as raw words (softfp: two in r2/r3, the third on the stack). */
typedef struct GmvNative {
  void (*game_init)(void *env, void *cls);
  void (*rend_init)(void *env, void *cls, int a, int b, int c, void *d);
  void (*rend_resize)(void *env, void *cls, int w, int h);
  void (*rend_render)(void *env, void *cls);
  void (*rend_destroy)(void *env, void *cls);
  void (*touch_pressed)(void *env, void *cls, int i1, int i2, int i3);
  void (*touch_moved)(void *env, void *cls, int i1, int i2, int i3);
  void (*touch_released)(void *env, void *cls, int i1, int i2, int i3);
  void (*touch_canceled)(void *env, void *cls, int i1, int i2, int i3);
  void (*key_down)(void *env, void *cls, int keycode);
  void (*key_up)(void *env, void *cls, int keycode);
  void (*accelerometer)(void *env, void *cls, uint32_t x, uint32_t y, uint32_t z);
  void (*orientation)(void *env, void *cls, uint32_t x, uint32_t y, uint32_t z);
  void (*view_pause)(void *env, void *cls);
  void (*view_resume)(void *env, void *cls);
  void (*view_set_focus)(void *env, void *cls, int focus);
  /* Arguments not read yet (GLUtils_Device_nativeInit 0x280c18,
   * GLResLoader_nativeInit 0x2832c0, GLMediaPlayer_nativeInit 0x281ba8):
   * called as (env, cls) only after their disassembly is checked. */
  void *device_init, *resloader_init, *mediaplayer_init;
} GmvNative;
extern GmvNative g_nat;
extern void *g_game_cls; /* the Game class object, as the natives take it */
extern void *g_rend_cls; /* the GameRenderer class object */
extern void *g_view_cls; /* the GameGLSurfaceView class object */

/* After jni_init(): MonitorEnter/Exit lock for real (the runtime's are
 * no-ops; loading threads would read each other's shared buffers). */
void tasm_java_patch_monitors(void);

/* ---------------------------------------------------------------- tasm_gpu.c */
void tasm_gpu_boost_apply(void);  /* once, when the game is up */
void tasm_gpu_boost_tick(void);   /* dock/undock and option changes */
void tasm_gpu_boost_remove(void); /* back to the saved rate */

/* ---------------------------------------------------------------- tasm_free.c */
void tasm_free_report(void); /* the delayed-free queue, one log line */

/* The game's screen size (what the engine is told it is drawing into). */
extern int tasm_game_w, tasm_game_h;

/* ---------------------------------------------------------------- tasm_pvr.c */
uintptr_t tasm_pvr_wrap(const char *name, uintptr_t real);

#endif /* TASM_H */
