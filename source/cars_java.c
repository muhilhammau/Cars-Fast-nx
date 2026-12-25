/* cars_java.c -- DRAFT JNI table. Owners and signatures from tools/dexinfo.py.
 * The Java statics libCars.so calls are the names in method_pairs.txt; the runtime logs
 * every call that is not listed here, so extend from debug.log. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <switch.h>
#include <miniz/miniz.h>
#include "cars.h"
#include "rt_applet.h"
#include "util.h"
#include "dcr_path.h"

static jvalue h_play_video(JObj *s, const jvalue *a, const JMethod *m) {
  debugPrintf("[video] SUtils.playVideo requested (skipped)\n"); cars_video_request(); /* skipped: the main loop sends SUtils.onVideoFinished next frame */
  return jv_i(1);
}
static jvalue h_game_name(JObj *s, const jvalue *a, const JMethod *m) { return jv_l(jni_str("Cars")); }
static jvalue h_package(JObj *s, const jvalue *a, const JMethod *m)   { return jv_l(jni_str(PORT_PACKAGE)); }
static jvalue h_sd(JObj *s, const jvalue *a, const JMethod *m)        { return jv_l(jni_str("/sdcard/Android/data/" PORT_PACKAGE "/files")); }
static jvalue h_ctx(JObj *s, const jvalue *a, const JMethod *m)       { return jv_l(jni_singleton("android/content/Context")); }
static jvalue h_res_x(JObj *s, const jvalue *a, const JMethod *m)     { return jv_i(1280); }
static jvalue h_res_y(JObj *s, const jvalue *a, const JMethod *m)     { return jv_i(720); }
static jvalue h_model(JObj *s, const jvalue *a, const JMethod *m)     { return jv_l(jni_str("SHIELD Android TV")); }
static jvalue h_maker(JObj *s, const jvalue *a, const JMethod *m)     { return jv_l(jni_str("NVIDIA")); }
static jvalue h_lang(JObj *s, const jvalue *a, const JMethod *m)      { return jv_l(jni_str("en")); }
static jvalue h_hdidfv(JObj *s, const jvalue *a, const JMethod *m)    { return jv_l(jni_str("00000000-0000-0000-0000-00000000cafe")); }
static jvalue h_ints(JObj *s, const jvalue *a, const JMethod *m)      { return jv_l(jni_array('I', 4)); } /* getGLUID, retrieveBarrels */
/* SUtils.getAssetAsString(String): an asset packed in the APK's assets/ folder.
 * The engine reads GameOptions.json this way (the camera, skinning and sound
 * options); with NULL it kept every option at zero: the race camera came out
 * NaN (black gameplay), DebugEnableSkinning stayed off (no character animation)
 * and the engine/sound volumes were 0 (only the ambient loop was heard). */
static jvalue h_asset(JObj *s, const jvalue *a, const JMethod *m) {
  static int logged;
  const char *name = jni_utf(a[0].l);
  if (!name || !name[0])
    return jv_l(NULL);
  char entry[256];
  if (!strncmp(name, "assets/", 7))
    snprintf(entry, sizeof entry, "%s", name);
  else
    snprintf(entry, sizeof entry, "assets/%s", name);
  void *data = NULL;
  size_t len = 0;
  mz_zip_archive zip;
  memset(&zip, 0, sizeof zip);
  if (dcr_apk_path()[0] && mz_zip_reader_init_file(&zip, dcr_apk_path(), 0)) {
    int idx = mz_zip_reader_locate_file(&zip, entry, NULL, 0);
    if (idx >= 0)
      data = mz_zip_reader_extract_to_heap(&zip, (mz_uint)idx, &len, 0);
    mz_zip_reader_end(&zip);
  }
  if (!data || !len) {
    if (logged++ < 20)
      debugPrintf("[asset] getAssetAsString('%s') -> not in the APK (%s)\n", name, entry);
    free(data);
    return jv_l(NULL);
  }
  JObj *arr = jni_array('B', (jsize)len);
  if (arr && arr->a.data)
    memcpy(arr->a.data, data, len);
  free(data);
  if (logged++ < 20)
    debugPrintf("[asset] getAssetAsString('%s') -> %u bytes\n", name, (unsigned)len);
  return jv_l(arr);
}

/* --- jawaban untuk static Java yang diminta game (dari debug.log) --- */
#define CARS_STR_H(fn, text) \
  static jvalue fn(JObj *s, const jvalue *a, const JMethod *m) { return jv_l(jni_str(text)); }
CARS_STR_H(h_android_id, "0123456789abcdef")
CARS_STR_H(h_serial,     "NXFOSTER0001")
CARS_STR_H(h_firmware,   "6.0.1")
CARS_STR_H(h_mac,        "02:00:00:00:00:00")
CARS_STR_H(h_imei,       "000000000000000")
CARS_STR_H(h_cpu_serial, "0000000000000000")
CARS_STR_H(h_foster,     "foster")
CARS_STR_H(h_carrier,    "Switch")
CARS_STR_H(h_country,    "US")
static jvalue h_apk(JObj *s, const jvalue *a, const JMethod *m) { return jv_l(jni_str(dcr_apk_path())); }
static jvalue h_cpu_mhz(JObj *s, const jvalue *a, const JMethod *m) { return jv_f(1785.0f); }
static jvalue h_ram_mb(JObj *s, const jvalue *a, const JMethod *m)  { return jv_f(1024.0f); }
static jvalue h_free_space(JObj *s, const jvalue *a, const JMethod *m) { return jv_j(8LL * 1024 * 1024 * 1024); }
static jvalue h_uptime(JObj *s, const jvalue *a, const JMethod *m)     { return jv_j((long long)(armGetSystemTick() / 19200ULL)); }

/* --- keyboard: ShowKeyboard(String initial, boolean, int maxLen, boolean) only queues the request --- */
static jvalue h_show_kb(JObj *s, const jvalue *a, const JMethod *m) {
  g_kb_maxlen = a[2].i;
  g_kb_numeric = 1;
  g_kb_visible = 1;
  g_kb_pending = 1;
  debugPrintf("[kb] ShowKeyboard requested: z1=%d maxLen=%d z2=%d\n", (int)a[1].z, (int)a[2].i, (int)a[3].z);
  return jv_none();
}
static jvalue h_kb_vis(JObj *s, const jvalue *a, const JMethod *m) {
  static int n;
  jvalue r; r.j = 0; r.z = g_kb_visible ? 1 : 0;
  if (n < 30) { n++; debugPrintf("[kb] IsKeyboardVisible -> %d\n", g_kb_visible); }
  return r;
}
static jvalue h_kb_text(JObj *s, const jvalue *a, const JMethod *m) {
  static int n;
  if (n < 30) { n++; debugPrintf("[kb] GetVirtualKeyboardText -> '%s'\n", g_kb_text); }
  return jv_l(jni_str(g_kb_text));
}
#define L CARS_BASE "/GL2JNILib"
#define S CARS_BASE "/GLUtils/SUtils"
#define D CARS_BASE "/GLUtils/Device"
#define I CARS_BASE "/SendInfo"
const JMethodDef jni_method_defs[] = {
  /* SUtils */
  {S, "playVideo", "(Ljava/lang/String;Z)Z", h_play_video},
  {S, "stopVideo", NULL, jni_h_void},
  {S, "inGameVideoSetSkipEnabled", NULL, jni_h_void},
  {S, "inGameVideoOnPause", NULL, jni_h_void},
  {S, "inGameVideoOnResume", NULL, jni_h_void},
  {S, "getContext", NULL, h_ctx},
  {S, "getGameName", NULL, h_game_name},
  {S, "getPackage", NULL, h_package},
  {S, "getSDFolder", NULL, h_sd},
  {S, "getSaveFolder", NULL, h_sd},
  {S, "getAssetAsString", "(Ljava/lang/String;)[B", h_asset},
  {S, "getMetaDataValue", NULL, jni_h_empty_string},
  {S, "getPreferenceString", NULL, jni_h_empty_string},
  {S, "getOverriddenSetting", NULL, jni_h_empty_string},
  {S, "getOverriddenSettingBoolean", NULL, jni_h_false},
  {S, "getPreferenceBoolean", NULL, jni_h_false},
  {S, "getPreferenceInt", NULL, jni_h_zero},
  {S, "setPreference", NULL, jni_h_void},
  {S, "removePreference", NULL, jni_h_void},
  {S, "genericUnzipArchive", NULL, jni_h_false},
  {S, "removeDirectoryRecursively", NULL, jni_h_false},
  {S, "ShowKeyboard", NULL, h_show_kb},
  {S, "HideKeyboard", NULL, jni_h_void},
  {S, "IsKeyboardVisible", NULL, h_kb_vis},
  {S, "GetVirtualKeyboardText", NULL, h_kb_text},
  {S, "shareInfo", NULL, jni_h_void},
  {S, "showCantGoBackPopup", NULL, jni_h_void},
  {S, "GetBrowserHistory", NULL, jni_h_empty_string},
  {S, "getGLUID", NULL, h_ints},
  {S, "retrieveBarrels", NULL, h_ints},
  {S, "hasConnectivity", NULL, jni_h_true},
  {S, "CheckConnectionType", NULL, jni_h_true},
  {S, "isAirplaneModeOn", NULL, jni_h_false},
  /* GL2JNILib (Java side) */
  {L, "setViewSettings", "(IIIII)V", jni_h_void},
  {L, "setCurrentContext", "(I)Z", jni_h_true},
  {L, "enableGyroscope", "(ZF)Z", jni_h_false},
  {L, "GetWindowWidth", NULL, h_res_x},
  {L, "GetWindowHeight", NULL, h_res_y},
  {L, "GetDeviceName", NULL, h_model},
  {L, "GetManufacturer", NULL, h_maker},
  {L, "GetMainObbName", NULL, jni_h_empty_string},   /* Cars has no OBB */
  {L, "GetPatchObbName", NULL, jni_h_empty_string},
  {L, "GetExtraObbName", NULL, jni_h_empty_string},
  {L, "GetObbPath", NULL, h_sd},
  {L, "GetExternalObbPath", NULL, h_sd},
  {L, "getSDFolder", NULL, h_sd},
  {L, "GetTemporaryObbPath", NULL, h_sd},
  {L, "getInternalFilesFolder", NULL, h_sd},
  {L, "getGPUName", NULL, jni_h_empty_string},
  /* Device, SendInfo, DeviceOptions */
  {D, "getHDIDFV", NULL, h_hdidfv},   /* replaces libgenerator.so (HDIDFV only) */
  {D, "getHDIDFVVersion", NULL, jni_h_empty_string},
  {D, "getPhoneModel", NULL, h_model},
  {D, "getDeviceName", NULL, h_model},
  {D, "getPhoneManufacturer", NULL, h_maker},
  {D, "getLanguage", NULL, h_lang},
  {D, "retrieveDeviceLanguage", NULL, h_lang},
  {D, "getGLDID", NULL, jni_h_empty_string},
  {D, "IsConnectionReady", NULL, jni_h_false},
  {I, "getInstalledPackages", NULL, jni_h_null},
  {I, "getGLUID", NULL, h_ints},
  {I, "getLocaleLanguage", NULL, h_lang},
  {"com/gameloft/gameoptions/DeviceOptions", "getResolutionX", NULL, h_res_x},
  {"com/gameloft/gameoptions/DeviceOptions", "getResolutionY", NULL, h_res_y},
  {"com/gameloft/glads/GLAds", NULL, NULL, jni_h_void}, /* NULL name = wildcard (C_jni.md) */
  /* AudioTrack: from tasm_audio.c */
  {"android/media/AudioTrack", "<init>", "(IIIIII)V", tasm_at_init},
  {"android/media/AudioTrack", "getMinBufferSize", NULL, tasm_at_min_buffer},
  {"android/media/AudioTrack", "getNativeOutputSampleRate", NULL, tasm_at_native_rate},
  {"android/media/AudioTrack", "play", NULL, tasm_at_play},
  {"android/media/AudioTrack", "pause", NULL, tasm_at_pause},
  {"android/media/AudioTrack", "stop", NULL, tasm_at_stop},
  {"android/media/AudioTrack", "release", NULL, tasm_at_release},
  {"android/media/AudioTrack", "write", NULL, tasm_at_write},
  {"android/media/AudioTrack", "getPlayState", NULL, tasm_at_state},
  /* Device */
  {D, "d1", NULL, h_serial},
  {D, "getAndroidId", NULL, h_android_id},
  {D, "getSerial", NULL, h_serial},
  {D, "getSerialNo", NULL, h_serial},
  {D, "getDeviceFirmware", NULL, h_firmware},
  {D, "getMacAddress", NULL, h_mac},
  {D, "getDeviceIMEI", NULL, h_imei},
  {D, "retrieveCPUSerial", NULL, h_cpu_serial},
  {D, "getPhoneDevice", NULL, h_foster},
  {D, "getPhoneProduct", NULL, h_foster},
  {D, "getGoogleAdId", NULL, h_hdidfv},
  {D, "getGoogleAdIdStatus", NULL, jni_h_zero},
  {D, "retrieveDeviceCarrier", NULL, h_carrier},
  {D, "retrieveDeviceCountry", NULL, h_country},
  /* SUtils */
  {S, "GetApkPath", NULL, h_apk},
  {S, "initCheckConnectionType", NULL, jni_h_zero},
  {S, "getInjectedIGP", NULL, jni_h_empty_string},
  {S, "getInjectedSerialKey", NULL, jni_h_empty_string},
  /* SendInfo */
  {I, "getSDFolder", NULL, h_sd},
  {I, "getSaveFolder", NULL, h_sd},
  {I, "getPhoneCarrier", NULL, h_carrier},
  {I, "getLocaleCountry", NULL, h_country},
  {I, "getManufacturerModel", NULL, h_model},
  {I, "getGLDID", NULL, h_hdidfv},
  {I, "getMacAddress", NULL, h_mac},
  /* GL2JNILib, OLSLib, GL2JNIActivity, Process */
  {L, "createView", NULL, jni_h_void},
  {L, "GetDeviceFirmware", NULL, h_firmware},
  {L, "JGetMaxCPUSpeed", NULL, h_cpu_mhz},
  {L, "JGetMaxAvailableRam", NULL, h_ram_mb},
  {CARS_BASE "/OLSLib", "GetFreeSpace", NULL, h_free_space},
  {CARS_BASE "/OLSLib", "GetNetworkAvailability", "()Z", jni_h_true},
  {CARS_BASE "/OLSLib", "GetSystemUptime", NULL, h_uptime},
  {CARS_BASE "/GL2JNIActivity", "hideLogo", NULL, jni_h_void},
  {CARS_BASE "/GL2JNIActivity", "isOLSLibInit", NULL, jni_h_true},
  {CARS_BASE "/GL2JNIActivity", "initOLSLib", NULL, jni_h_void},
  {CARS_BASE "/GL2JNIActivity", "setBaseUrl", NULL, jni_h_void},
  {"android/os/Process", "setThreadPriority", NULL, jni_h_void},
  {NULL, NULL, NULL, NULL},
};
const JFieldDef jni_field_defs[] = {
  {"android/os/Build", "MANUFACTURER", NULL, 0, "NVIDIA"},
  {"android/os/Build", "MODEL", NULL, 0, "SHIELD Android TV"},
  {"android/os/Build", "DEVICE", NULL, 0, "foster"},
  {"android/os/Build", "PRODUCT", NULL, 0, "foster"},
  {"android/os/Build", "CPU_ABI", NULL, 0, "armeabi-v7a"},
  {"android/os/Build$VERSION", "RELEASE", NULL, 0, "6.0.1"},
  {NULL, NULL, NULL, 0, NULL},
};
const char *const jni_class_supers[][2] = {{NULL, NULL}};
const char *const jni_missing_classes[] = {"com/google/android/gms/*", "com/amazon/*", NULL};

