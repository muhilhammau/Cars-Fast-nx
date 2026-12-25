/* cars.h -- Cars: Fast as Lightning (Gameloft ANMP). DRAFT, replaces tasm.h.
 * Signatures below come from tools/dexinfo.py on the real APK (all natives are static,
 * so the second JNI argument is the jclass). Floats are passed as raw 32-bit words
 * (Android armeabi-v7a is softfp, as in tasm_main.c). */
#ifndef CARS_H
#define CARS_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "jni.h"
#include "port_config.h"

#define CARS_BASE       "com/gameloft/android/ANMP/GloftCAHM"
#define CARS_SYM        "Java_com_gameloft_android_ANMP_GloftCAHM_"
#define CARS_CLS_LIB    CARS_BASE "/GL2JNILib"
#define CARS_CLS_SUTILS CARS_BASE "/GLUtils/SUtils"

typedef uint32_t (*CarsFn)(void *env, void *cls, uint32_t a, uint32_t b, uint32_t c,
                           uint32_t d, uint32_t e, uint32_t f);

typedef struct CarsNative {
  CarsFn set_paths;      /* setPaths(String,String,String)V     */
  CarsFn init, init_gl;  /* init()V  initGL()V                  */
  CarsFn resize;         /* resize(II)V                         */
  CarsFn step;           /* step()V                             */
  CarsFn on_pause, on_resume, destroy;            /* ()V        */
  CarsFn touch_event;    /* touchEvent(IIII)V                   */
  CarsFn key_down, key_up;                        /* (I)V       */
  CarsFn gamepad_key;    /* GamepadKeyEvent(String,String,int,boolean)V */
  CarsFn analog_stick;   /* AnalogicStickEvent(String,String,int,float,float)V */
  CarsFn gyro;           /* gyroscopeEvent(FFF)V                */
  CarsFn state_changed;  /* stateChanged(Z)V                    */
  CarsFn init_view_settings, get_view_settings;   /* ()V        */
  CarsFn remove_device;  /* RemoveDevice(String)V               */
  CarsFn on_video_finished; /* SUtils.onVideoFinished()V        */
  CarsFn kb_send, kb_closed;  /* SUtils.nativeSendKeyboardData(String)V, GL2JNILib.OnKeyboardClosed()V */
} CarsNative;

extern CarsNative g_nat;
extern void *g_lib_cls;
extern int cars_game_w, cars_game_h;

static inline uint32_t cars_f2w(float f) { uint32_t w; memcpy(&w, &f, 4); return w; }

/* SUtils.playVideo is answered "played"; the main loop then sends onVideoFinished. */
void cars_video_request(void);
int  cars_video_take(void);
int  cars_video_calls(void); /* how many playVideo calls so far */

/* From the TASM template (rename tasm_gl.c / tasm_audio.c later): */
int  tasm_egl_ensure(void);
void tasm_egl_swap(void);

/* AudioTrack handlers, defined in tasm_audio.c */
jvalue tasm_at_init(JObj *self, const jvalue *a, const JMethod *m);
jvalue tasm_at_min_buffer(JObj *self, const jvalue *a, const JMethod *m);
jvalue tasm_at_native_rate(JObj *self, const jvalue *a, const JMethod *m);
jvalue tasm_at_play(JObj *self, const jvalue *a, const JMethod *m);
jvalue tasm_at_pause(JObj *self, const jvalue *a, const JMethod *m);
jvalue tasm_at_stop(JObj *self, const jvalue *a, const JMethod *m);
jvalue tasm_at_release(JObj *self, const jvalue *a, const JMethod *m);
jvalue tasm_at_write(JObj *self, const jvalue *a, const JMethod *m);
jvalue tasm_at_state(JObj *self, const jvalue *a, const JMethod *m);
/* cars_glue.c: unpack the base-model aliases the engine asks for */
void cars_prepare_asset_aliases(void);

/* cars_input.c: touchscreen -> GL2JNILib.touchEvent */
void cars_input_init(void);
void cars_input_poll(void);

/* keyboard bridge: ShowKeyboard sets g_kb_pending, cars_kb_poll() runs swkbd */
extern int g_kb_pending, g_kb_maxlen, g_kb_numeric;
extern char g_kb_text[64];
extern int g_kb_visible;

#endif


