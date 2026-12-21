#!/usr/bin/env bash
# Standalone Linux companion. The native engine entry point is ./Unreal.sh.
set -eu
cd -- "$(dirname -- "$(readlink -f -- "$0")")"
if [[ ! -x Linux/Tideline ]]; then
    if [[ -f Linux/Tideline ]]; then chmod u+x Linux/Tideline
    else make -j4 Linux/Tideline
    fi
fi
# Do not offload to a GPU whose memory is already occupied by other applications.
if [[ "${TD_GPU:-auto}" == auto && -z "${__NV_PRIME_RENDER_OFFLOAD:-}" && -n "${DISPLAY:-}" ]] && command -v nvidia-smi >/dev/null; then
    available=$(nvidia-smi -i 0 --query-gpu=memory.free --format=csv,noheader,nounits 2>/dev/null || true)
    if [[ "$available" =~ ^[0-9]+$ ]] && (( available > 1450 )); then
        export __NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia
    fi
elif [[ "${TD_GPU:-}" == nvidia ]]; then
    export __NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia
fi
exec ./Linux/Tideline "$@"
