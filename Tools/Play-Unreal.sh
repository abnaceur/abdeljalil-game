#!/usr/bin/env bash
# Run the cooked game from its own folder, including through a desktop symlink.
set -euo pipefail
cd -- "$(dirname -- "$(readlink -f -- "$0")")"
if [[ ! -x ./Tideline.sh ]]; then
    echo "The packaged Tideline.sh executable is missing from $PWD" >&2
    exit 1
fi
args=()
# Keep the swap chain's image count stable when the saved VSync setting
# takes effect. FIFO also works with X11 software Vulkan and hybrid laptops.
case " ${*,,} " in
    *" -vulkanpresentmode="*) ;;
    *) args+=(-vulkanpresentmode=2) ;;
esac
gpu="${TD_GPU:-auto}"
free_mb=""
if [[ "$gpu" == auto && -z "${VK_DRIVER_FILES:-}${VK_ICD_FILENAMES:-}" ]] && command -v nvidia-smi >/dev/null; then
    free_mb=$(nvidia-smi -i 0 --query-gpu=memory.free --format=csv,noheader,nounits 2>/dev/null || true)
    if [[ "$free_mb" =~ ^[0-9]+$ ]]; then gpu=nvidia; fi
fi
if [[ "$gpu" == integrated ]]; then
    for icd in /usr/share/vulkan/icd.d/intel_icd{,.x86_64}.json; do
        if [[ -r "$icd" ]]; then
            export VK_DRIVER_FILES="$icd" VK_ICD_FILENAMES="$icd"
            unset __VK_LAYER_NV_optimus __NV_PRIME_RENDER_OFFLOAD
            args+=(-TidePerformance)
            break
        fi
    done
elif [[ "$gpu" == nvidia ]]; then
    export __NV_PRIME_RENDER_OFFLOAD=1 __VK_LAYER_NV_optimus=NVIDIA_only
    for icd in /usr/share/vulkan/icd.d/nvidia_icd{,.x86_64}.json; do
        if [[ -r "$icd" ]]; then
            export VK_DRIVER_FILES="$icd" VK_ICD_FILENAMES="$icd"
            break
        fi
    done
    if [[ -n "$free_mb" ]] && (( free_mb < 1800 )); then
        echo "NVIDIA has $free_mb MiB available. Close other GPU applications if needed, or run the OpenGL companion with tideline." >&2
        args+=(-TidePerformance)
    fi
fi
if [[ "$gpu" == integrated || ( "$gpu" == nvidia && -n "$free_mb" && "$free_mb" -lt 3400 ) ]]; then
    case " ${*,,} " in
        *" -resx="*|*" -resy="*|*" -fullscreen "*|*" -windowed "*) ;;
        *) args+=(-Windowed -ResX=1280 -ResY=720) ;;
    esac
fi
if [[ ! -f Tideline/Content/Splash/Splash.bmp ]]; then args=(-NoSplash "${args[@]}"); fi
# Invoke Shipping directly so desktop window/exit signals reach the game.
binary=./Tideline/Binaries/Linux/Tideline-Linux-Shipping
if [[ -x "$binary" ]]; then
    exec "$binary" Tideline -sm5 -NoCrashReports "${args[@]}" "$@"
fi
exec ./Tideline.sh -sm5 -NoCrashReports "${args[@]}" "$@"
