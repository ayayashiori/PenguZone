#!/usr/bin/env bash
set -e

GAME_ROOT="$HOME/Games/WZM-RC65"
BUILD_DIR="$GAME_ROOT/build-rc65"
OUT_LOG="$BUILD_DIR/wzm_stdout.txt"

cd "$BUILD_DIR"

# Environment variable 1:1 dengan tools/launcher/wzm_launcher.c
export WZM_RUN_SECONDS=100000000
export WZM_OFFLINE=0
export WZM_ZONE_SURVIVE=1
export WZM_NET_BLOCK=codefusion
export WZM_APP_TASKS=1
export WZM_NO_EXIT=1
export WZM_UNKNOWN_CALL=skip
export WZM_DUMP_INDEX=0
export WZM_CONSOLE=0

# Fix UAV deadlock bug (skip anti-tamper libzgslppm.so)
# export WZM_PROT_SKIP="24,25,26,27,28,29"

# Driver Linux
export SDL_VIDEODRIVER=x11

if [[ "$1" == "--offline" ]]; then
    export WZM_OFFLINE=1
fi

echo "[LAUNCHER] Menjalankan WZM (mirror wzm_launcher.c + UAV fix, stdout -> wzm_stdout.txt)"
exec ./wzm > "$OUT_LOG" 2>&1
