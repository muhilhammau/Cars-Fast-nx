/* cars_input.c -- touchscreen -> GL2JNILib.touchEvent(action, x, y, pointerId).
 * Signature from the disasm of libCars.so+0xab9638: action 0 = down, 1 = up, 2 = move
 * (Android MotionEvent codes, others ignored); x and y are ints in game pixels. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <switch.h>
#include "cars.h"
#include "rt_cfg.h"
#include "util.h"

#define TOUCH_SLOTS 10

typedef struct { int used; u32 finger; int x, y; } TouchSlot;
static TouchSlot g_slot[TOUCH_SLOTS];
static int g_touch_ready;

static void send_touch(int action, int x, int y, int ptr) {
  if (!g_nat.touch_event) return;
  g_nat.touch_event(g_jni_env, g_lib_cls, (uint32_t)action, (uint32_t)x, (uint32_t)y, (uint32_t)ptr, 0, 0);
}

/* ---- gamepad -> GL2JNILib.GamepadKeyEvent / AnalogicStickEvent ---- */
static PadState g_pad;
static int g_pad_ready;
static uint32_t g_pad_s1, g_pad_s2;
static int g_pad_lx, g_pad_ly;   /* nilai terkirim terakhir, per mil */
static int g_pad_log;

static const struct { uint64_t mask; int code; } k_map[] = {
  {HidNpadButton_A, 96},  {HidNpadButton_B, 97},  {HidNpadButton_X, 99},  {HidNpadButton_Y, 100},
  {HidNpadButton_L, 102}, {HidNpadButton_R, 103}, {HidNpadButton_ZL, 104}, {HidNpadButton_ZR, 105},
  {HidNpadButton_StickL, 106}, {HidNpadButton_StickR, 107},
  {HidNpadButton_Plus, 108}, {HidNpadButton_Minus, 109},
  {HidNpadButton_Up, 19}, {HidNpadButton_Down, 20}, {HidNpadButton_Left, 21}, {HidNpadButton_Right, 22},
};

static void pad_strings(void) {
  if (g_pad_s1) return;
  g_pad_s1 = (uint32_t)(uintptr_t)jni_str("Nintendo Switch Controller");
  g_pad_s2 = (uint32_t)(uintptr_t)jni_str("switch-pad-0");
}

static void pad_key(int code, int pressed) {
  if (!g_nat.gamepad_key) return;
  pad_strings();
  if (g_pad_log < 40) { g_pad_log++; debugPrintf("[pad] key %d %s\n", code, pressed ? "down" : "up"); }
  g_nat.gamepad_key(g_jni_env, g_lib_cls, g_pad_s1, g_pad_s2, (uint32_t)code, (uint32_t)pressed, 0, 0);
}

static int pad_axis(int v) {                 /* -32767..32767 -> -1000..1000 dengan deadzone */
  int a = v < 0 ? -v : v;
  if (a < 5000) return 0;
  int r = (int)(((int64_t)(a - 5000) * 1000) / (32767 - 5000));
  if (r > 1000) r = 1000;
  return v < 0 ? -r : r;
}

static void pad_stick(int id, int *lastx, int *lasty, int rawx, int rawy) {
  int x = pad_axis(rawx), y = -pad_axis(rawy);   /* Android: atas = negatif */
  if (x == *lastx && y == *lasty) return;
  *lastx = x; *lasty = y;
  if (!g_nat.analog_stick) return;
  pad_strings();
  if (g_pad_log < 40) { g_pad_log++; debugPrintf("[pad] stick %d %d %d\n", id, x, y); }
  g_nat.analog_stick(g_jni_env, g_lib_cls, g_pad_s1, g_pad_s2, (uint32_t)id,
                     cars_f2w(x / 1000.0f), cars_f2w(y / 1000.0f), 0);
}

/* ---- gamepad -> virtual touch fingers ----
 * The pad sends the same touchEvent() the touchscreen does, so it drives the
 * game's own on-screen controls:
 *   A / ZL       hold the pedal (bottom right)              -> accelerate
 *   + (Start)    tap the pause button (top left)
 *   right stick  one finger at the middle of the screen: push = finger down,
 *                tilt = slide (swipe), back to the middle = finger up. That is
 *                the race QTE touch ("tap / swipe on the screen").
 * Points are game pixels (1280x720); config.ini [controls] touch_* tunes them. */
enum { VF_PEDAL = 0, VF_PAUSE = 1, VF_QTE = 2 };
static int g_tx_pedal_x = 1150, g_tx_pedal_y = 628;
static int g_tx_pause_x = 98, g_tx_pause_y = 75;
static int g_tx_qte_x = 640, g_tx_qte_y = 360, g_tx_qte_r = 160;
static int g_tx_cfg_read;
static int g_tx_pedal, g_tx_pause_frames, g_tx_qte, g_tx_qte_px, g_tx_qte_py, g_tx_log;

static void tx_cfg(void) {
  if (g_tx_cfg_read) return;
  g_tx_cfg_read = 1;
  const char *s;
  if ((s = rt_config_get("controls", "touch_pedal_x")) && s[0]) g_tx_pedal_x = atoi(s);
  if ((s = rt_config_get("controls", "touch_pedal_y")) && s[0]) g_tx_pedal_y = atoi(s);
  if ((s = rt_config_get("controls", "touch_pause_x")) && s[0]) g_tx_pause_x = atoi(s);
  if ((s = rt_config_get("controls", "touch_pause_y")) && s[0]) g_tx_pause_y = atoi(s);
  if ((s = rt_config_get("controls", "touch_qte_x")) && s[0]) g_tx_qte_x = atoi(s);
  if ((s = rt_config_get("controls", "touch_qte_y")) && s[0]) g_tx_qte_y = atoi(s);
  if ((s = rt_config_get("controls", "touch_qte_r")) && s[0]) g_tx_qte_r = atoi(s);
}

static void tx_finger(int action, int x, int y, int id) {
  if (g_tx_log < 60) {
    g_tx_log++;
    debugPrintf("[pad] touch %d at %d,%d (finger %d)\n", action, x, y, id);
  }
  send_touch(action, x, y, id);
}

static void cars_pad_touch(HidAnalogStickState r, u64 held, u64 down) {
  tx_cfg();
  /* pedal: held while A or ZL is down */
  int ped = (held & (HidNpadButton_A | HidNpadButton_ZL)) != 0;
  if (ped != g_tx_pedal) {
    g_tx_pedal = ped;
    tx_finger(ped ? 0 : 1, g_tx_pedal_x, g_tx_pedal_y, VF_PEDAL);
  }
  /* pause: a short tap on + */
  if (!g_tx_pause_frames && (down & HidNpadButton_Plus)) {
    g_tx_pause_frames = 4;
    tx_finger(0, g_tx_pause_x, g_tx_pause_y, VF_PAUSE);
  } else if (g_tx_pause_frames && --g_tx_pause_frames == 0) {
    tx_finger(1, g_tx_pause_x, g_tx_pause_y, VF_PAUSE);
  }
  /* right stick: the QTE finger */
  int ax = pad_axis(r.x), ay = -pad_axis(r.y);   /* screen: x right, y down */
  int len2 = ax * ax + ay * ay;
  if (len2 >= 300 * 300) {
    if (!g_tx_qte) {
      g_tx_qte = 1;
      g_tx_qte_px = g_tx_qte_x;
      g_tx_qte_py = g_tx_qte_y;
      tx_finger(0, g_tx_qte_px, g_tx_qte_py, VF_QTE);
    }
    float len = sqrtf((float)len2);
    float t = (len - 300.0f) / 700.0f;
    if (t > 1.0f) t = 1.0f;
    int px = g_tx_qte_x + (int)((float)ax / len * t * (float)g_tx_qte_r);
    int py = g_tx_qte_y + (int)((float)ay / len * t * (float)g_tx_qte_r);
    if (px != g_tx_qte_px || py != g_tx_qte_py) {
      g_tx_qte_px = px;
      g_tx_qte_py = py;
      tx_finger(2, px, py, VF_QTE);
    }
  } else if (g_tx_qte) {
    g_tx_qte = 0;
    tx_finger(1, g_tx_qte_px, g_tx_qte_py, VF_QTE);
  }
}

static void cars_pad_init(void) {
  padConfigureInput(1, HidNpadStyleSet_NpadStandard);
  padInitializeDefault(&g_pad);
  g_pad_ready = 1;
  debugPrintf("[input] gamepad ready\n");
}

static void cars_pad_poll(void) {
  if (!g_pad_ready) return;
  padUpdate(&g_pad);
  u64 down = padGetButtonsDown(&g_pad), up = padGetButtonsUp(&g_pad);
  for (unsigned i = 0; i < sizeof k_map / sizeof k_map[0]; i++) {
    if (down & k_map[i].mask) pad_key(k_map[i].code, 1);
    if (up   & k_map[i].mask) pad_key(k_map[i].code, 0);
  }
  HidAnalogStickState l = padGetStickPos(&g_pad, 0), r = padGetStickPos(&g_pad, 1);
  pad_stick(0, &g_pad_lx, &g_pad_ly, l.x, l.y);
  cars_pad_touch(r, padGetButtons(&g_pad), down);
}
void cars_input_init(void) {
  hidInitializeTouchScreen();
  g_touch_ready = 1;
  cars_pad_init();
  debugPrintf("[input] touchscreen ready\n");
}

static void cars_touch_poll(void) {
  if (!g_touch_ready) return;
  HidTouchScreenState st;
  memset(&st, 0, sizeof st);
  if (hidGetTouchScreenStates(&st, 1) < 1) return;

  int seen[TOUCH_SLOTS];
  memset(seen, 0, sizeof seen);

  for (s32 i = 0; i < st.count && i < 16; i++) {
    u32 fid = st.touches[i].finger_id;
    int x = (int)((uint64_t)st.touches[i].x * (uint32_t)cars_game_w / 1280u);
    int y = (int)((uint64_t)st.touches[i].y * (uint32_t)cars_game_h / 720u);
    int s = -1;
    for (int k = 0; k < TOUCH_SLOTS; k++)
      if (g_slot[k].used && g_slot[k].finger == fid) { s = k; break; }
    if (s < 0) {
      for (int k = 0; k < TOUCH_SLOTS; k++)
        if (!g_slot[k].used) { s = k; break; }
      if (s < 0) continue;
      g_slot[s].used = 1; g_slot[s].finger = fid; g_slot[s].x = x; g_slot[s].y = y;
      seen[s] = 1;
      send_touch(0, x, y, s);
    } else {
      seen[s] = 1;
      if (x != g_slot[s].x || y != g_slot[s].y) {
        g_slot[s].x = x; g_slot[s].y = y;
        send_touch(2, x, y, s);
      }
    }
  }
  for (int k = 0; k < TOUCH_SLOTS; k++)
    if (g_slot[k].used && !seen[k]) {
      send_touch(1, g_slot[k].x, g_slot[k].y, k);
      g_slot[k].used = 0;
    }
}

/* ---- keyboard bridge: SUtils.ShowKeyboard -> swkbd -> SUtils.nativeSendKeyboardData + OnKeyboardClosed ---- */
#define CARS_SWKBD 1   /* 0 = tanpa swkbd: teks umur otomatis "18" (cadangan kalau swkbd tidak bisa dibuka) */
int g_kb_pending, g_kb_maxlen, g_kb_numeric;
int g_kb_visible;
static int g_kb_close_in;
char g_kb_text[64];

static void cars_kb_poll(void) {
  if (g_kb_close_in && --g_kb_close_in == 0) {
    g_kb_visible = 0;
    debugPrintf("[kb] closed (OnKeyboardClosed)\n");
    if (g_nat.kb_closed)
      g_nat.kb_closed(g_jni_env, g_lib_cls, 0, 0, 0, 0, 0, 0);
  }
  if (!g_kb_pending) return;
  g_kb_pending = 0;
  g_kb_text[0] = 0;
#if CARS_SWKBD
  SwkbdConfig kbd;
  Result rc = swkbdCreate(&kbd, 0);
  if (R_SUCCEEDED(rc)) {
    swkbdConfigMakePresetDefault(&kbd);
    swkbdConfigSetType(&kbd, g_kb_numeric ? SwkbdType_NumPad : SwkbdType_Normal);
    swkbdConfigSetStringLenMax(&kbd, (g_kb_maxlen > 0 && g_kb_maxlen < 63) ? g_kb_maxlen : 3);
    swkbdConfigSetHeaderText(&kbd, "Enter text");
    rc = swkbdShow(&kbd, g_kb_text, sizeof g_kb_text);
    swkbdClose(&kbd);
    debugPrintf("[kb] swkbdShow rc=0x%x text='%s'\n", (unsigned)rc, g_kb_text);
    if (R_FAILED(rc)) g_kb_text[0] = 0;          /* dibatalkan */
  } else {
    debugPrintf("[kb] swkbdCreate failed rc=0x%x, memakai teks cadangan\n", (unsigned)rc);
    strcpy(g_kb_text, "18");
  }
#else
  strcpy(g_kb_text, "18");
  debugPrintf("[kb] tanpa swkbd, teks cadangan '%s'\n", g_kb_text);
#endif
  /* sentuhan yang terbuka sebelum keyboard tidak akan pernah dilepas: reset */
  memset(g_slot, 0, sizeof g_slot);
  if (g_nat.kb_send)
    g_nat.kb_send(g_jni_env, jni_class(CARS_CLS_SUTILS)->obj, (uint32_t)(uintptr_t)jni_str(g_kb_text), 0, 0, 0, 0, 0);
  g_kb_close_in = 3;
  debugPrintf("[kb] text sent, closing in 3 frames\n");
}
static void cars_gyro_poll(void) {
  if (!g_nat.gyro) return;
  static int gyro_log;
  if (gyro_log < 5) { gyro_log++; debugPrintf("[gyro] sending zero angular velocity\n"); }
  /* Send zero angular velocity (no rotation). JNI signature: (env, class, x, y, z) */
  g_nat.gyro(g_jni_env, g_lib_cls, 0, 0, 0, 0, 0, 0);
}

void cars_input_poll(void) {
  cars_touch_poll();
  cars_pad_poll();
  cars_gyro_poll();
  cars_kb_poll();
}
