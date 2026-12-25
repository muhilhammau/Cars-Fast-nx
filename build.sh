#!/bin/sh
# Builds cars_nx in the android32 toolchain container (runtime/tools/docker_build.sh).
#   ./build.sh nro   -> cars_nx.nro (32-bit NRO for sphaira 1.1.3+)
#   ./build.sh       -> cars_nx.nsp (32-bit ExeFS for Ryujinx; old way)
# MSYS_NO_PATHCONV: Git Bash would otherwise turn Docker's -w /work into a Windows path.
MSYS_NO_PATHCONV=1 exec "$(dirname "$0")/runtime/tools/docker_build.sh" "$@"
