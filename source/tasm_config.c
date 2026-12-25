/* tasm_config.c -- Cars: Fast as Lightning: config.ini's options, on the
 * runtime's INI engine. MIT. */
#include <stddef.h>

#include "rt_cfg.h"

static const CfgOpt k_opts[] = {
    CFG_ROW_RESOLUTION("720", CFG_HELP_RESOLUTION),
    {"display", "frame_rate", "60",
     "Frames per second: 60, or 30 (the Switch's GPU and battery work half as hard,\n"
     "# which helps in handheld mode; the game's own timing does not change).",
     CFG_CHOICE, "60,30", NULL},
    {"display", "crosshair", "true", "A small centring crosshair in the middle of the screen (gameplay).",
     CFG_BOOL, NULL, NULL},
    {"performance", "boost_cpu_when_loading", "true",
     "CPU at 1785 MHz inside loading frames (the launch, the race loads): a frame\n"
     "# past 50 ms boosts until it ends. Gameplay frames never boost, so the\n"
     "# Switch keeps stock clocks while playing.",
     CFG_BOOL, NULL, NULL},
    {"performance", "gpu_boost_handheld", "true",
     "Handheld GPU at 460.8 MHz instead of 307.2 (an official handheld\n"
     "# profile). CPU and MEM stay stock. Docked is untouched (768 MHz already).",
     CFG_BOOL, NULL, NULL},
    {"performance", "cpu_gameplay_mhz", "0",
     "CPU MHz during gameplay (0 = stock 1020; 1224, 1428, 1581, 1785).\n"
     "# Hotter and shorter battery in handheld.",
     CFG_CHOICE, "0,1020,1224,1428,1581,1785", NULL},
    {"controls", "touch_pedal_x", "1150",
     "Pedal point X, game pixels of 1280x720. A and ZL hold the pedal there;\n"
     "# A also taps the SKIP button of a dialog, which sits at the same place.",
     CFG_INT, NULL, NULL, 0, 0, 0, 0},
    {"controls", "touch_pedal_y", "628", "Pedal point Y.", CFG_INT, NULL, NULL, 0, 0, 0, 0},
    {"controls", "touch_pause_x", "98",
     "Pause button point X (+ taps it during a race).", CFG_INT, NULL, NULL, 0, 0, 0, 0},
    {"controls", "touch_pause_y", "75", "Pause button point Y.", CFG_INT, NULL, NULL, 0, 0, 0, 0},
    {"controls", "touch_qte_x", "640",
     "QTE finger start X: the right stick puts a finger on the screen there.\n"
     "# Push = touch, tilt = swipe, back to the centre = lift.",
     CFG_INT, NULL, NULL, 0, 0, 0, 0},
    {"controls", "touch_qte_y", "360", "QTE finger start Y.", CFG_INT, NULL, NULL, 0, 0, 0, 0},
    {"controls", "touch_qte_r", "160", "QTE finger travel at full right-stick tilt, pixels.",
     CFG_INT, NULL, NULL, 0, 0, 0, 0},
    CFG_ROW_GL_SELFTEST(NULL),
    {"debug", "gl_trace", "false",
     "Log what the engine hands the renderer: the matrices it uploads, its\n"
     "# viewports and every uniform of a shader the first time it is used.\n"
     "# Verbose (a few hundred lines per run); for chasing a broken render.",
     CFG_BOOL, NULL, NULL},
    CFG_ROW_BOOT_LOG(CFG_HELP_BOOT_LOG, NULL),
    CFG_ROW_LOG_JNI(CFG_HELP_LOG_JNI, NULL),
};

static const CfgTable k_table = {
    .opts = k_opts,
    .nopts = CFG_COUNT(k_opts),
    .version = 1,
};

void dcr_config_load(void) { rt_config_load(&k_table); }
