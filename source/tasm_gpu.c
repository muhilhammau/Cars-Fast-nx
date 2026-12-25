/* tasm_gpu.c -- the handheld GPU boost, as the Switch recomp ports do it.
 *
 * Handheld stock is GPU 307.2 MHz; 460.8 MHz is an official handheld profile
 * (UnleashedRecomp-NX, sa2-nx: GPU up, MEM staying at 1331.2). CPU and MEM
 * are untouched, and docked needs nothing (768 MHz already). The request
 * lives in a clkrst session held for the run; undocking/docking (or the
 * option) is followed by the frame loop's tick. [performance]
 * gpu_boost_handheld disables it. MIT.
 */
#include <switch.h>

#include "rt_cfg.h"
#include "tasm.h"
#include "util.h"

#define GPU_HANDHELD_BOOST_HZ 460800000u

static ClkrstSession g_clk;
static int g_have, g_inited;
static u32 g_saved;
static int g_saved_ok;

static int want(void) { return rt_config_value("performance.gpu_boost_handheld", 1); }

void tasm_gpu_boost_apply(void) {
  if (!want() || g_have)
    return;
  if (appletGetOperationMode() != AppletOperationMode_Handheld)
    return;
  if (!g_inited) {
    g_inited = 1;
    if (R_FAILED(clkrstInitialize())) {
      debugPrintf("[gpu] no clkrst: stock GPU clocks\n");
      return;
    }
  }
  if (R_FAILED(clkrstOpenSession(&g_clk, PcvModuleId_GPU, 3))) {
    debugPrintf("[gpu] GPU session failed: stock GPU clocks\n");
    return;
  }
  u32 cur = 0;
  if (R_SUCCEEDED(clkrstGetClockRate(&g_clk, &cur)) && cur >= GPU_HANDHELD_BOOST_HZ) {
    debugPrintf("[gpu] handheld GPU already %u MHz: keeping it\n", (unsigned)(cur / 1000000));
    clkrstCloseSession(&g_clk);
    return;
  }
  g_saved = cur;
  g_saved_ok = cur != 0;
  if (R_FAILED(clkrstSetClockRate(&g_clk, GPU_HANDHELD_BOOST_HZ))) {
    debugPrintf("[gpu] GPU 460.8 MHz refused: stock GPU clocks\n");
    clkrstCloseSession(&g_clk);
    return;
  }
  g_have = 1;
  debugPrintf("[gpu] handheld GPU %u -> 460.8 MHz (CPU/MEM stock)\n", (unsigned)(cur / 1000000));
}

void tasm_gpu_boost_remove(void) {
  if (!g_have)
    return;
  g_have = 0;
  if (g_saved_ok)
    clkrstSetClockRate(&g_clk, g_saved);
  clkrstCloseSession(&g_clk);
  debugPrintf("[gpu] GPU boost off\n");
}

/* CPU clock during gameplay: [performance] cpu_gameplay_mhz (0 = stock).
 * Steps: 1020 1224 1428 1581 1785. The loading boost may put the clock back,
 * so the rate is checked every 120 frames. The session closes with the
 * process, which restores the stock clock. */
static ClkrstSession g_cpu;
static int g_cpu_have, g_cpu_tried;
static unsigned g_cpu_n;

static void tasm_cpu_tick(void) {
  int mhz = rt_config_value("performance.cpu_gameplay_mhz", 0);
  if (mhz <= 0)
    return;
  u32 hz = (u32)mhz * 1000000u;
  if (!g_cpu_have) {
    if (g_cpu_tried)
      return;
    g_cpu_tried = 1;
    if (R_FAILED(clkrstInitialize())) {
      debugPrintf("[cpu] no clkrst: stock CPU clocks\n");
      return;
    }
    if (R_FAILED(clkrstOpenSession(&g_cpu, PcvModuleId_CpuBus, 3))) {
      debugPrintf("[cpu] CPU session failed: stock CPU clocks\n");
      return;
    }
    g_cpu_have = 1;
    g_cpu_n = 0;
  }
  if ((g_cpu_n++ % 120u) == 0) {
    u32 cur = 0;
    if (R_SUCCEEDED(clkrstGetClockRate(&g_cpu, &cur)) && cur != hz) {
      if (R_SUCCEEDED(clkrstSetClockRate(&g_cpu, hz)))
        debugPrintf("[cpu] CPU %u -> %d MHz (gameplay)\n", (unsigned)(cur / 1000000), mhz);
      else
        debugPrintf("[cpu] CPU %d MHz refused\n", mhz);
    }
  }
}

void tasm_gpu_boost_tick(void) {
  tasm_cpu_tick();
  if (!want()) {
    tasm_gpu_boost_remove();
    return;
  }
  if (appletGetOperationMode() == AppletOperationMode_Handheld)
    tasm_gpu_boost_apply();
  else
    tasm_gpu_boost_remove();
}
