TARGET               := cars_nx
PORT_NPDM_PROGRAM_ID := 0x0100000000001040

include runtime/runtime.mk

CFLAGS  += -DPORT_ABI_DIR=\"lib/armeabi-v7a/\"
CFLAGS  += -O2
LDFLAGS += -Wl,--gc-sections
