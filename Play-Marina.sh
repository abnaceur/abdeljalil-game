#!/usr/bin/env bash
# Tideline 1.5 keeps its own profiles so older editions can keep using theirs.
set -euo pipefail
umask 077
here="$(dirname -- "$(readlink -f -- "$0")")"
state="${XDG_STATE_HOME:-$HOME/.local/state}"
if [[ "$state" != /* ]]; then state="$HOME/.local/state"; fi
series="$state/tideline-marina-1.5"
islands="$state/tideline-islands-1.4"
if [[ "${1:-}" == --unreal || ( -x "$here/Play-Unreal.sh" && ! -x "$here/Play.sh" ) ]]; then
    if [[ "${1:-}" == --unreal ]]; then shift; fi
    launcher="$here/Tideline-Unreal/Play-Unreal.sh"
    if [[ ! -x "$launcher" ]]; then launcher="$here/Play-Unreal.sh"; fi
    if [[ ! -x "$launcher" ]]; then launcher="$here/Releases/Unreal/Linux/Play-Unreal.sh"; fi
    previous="$islands/Unreal/Saved/SaveGames"
    normal="$HOME/.config/Epic/Tideline/Saved/SaveGames"
    dest="$series/Unreal/Saved/SaveGames"
    options=(-SaveToUserDir "-UserDir=$series/Unreal")
else
    launcher="$here/Tideline-Companion/Play.sh"
    if [[ ! -x "$launcher" ]]; then launcher="$here/Play.sh"; fi
    previous="$islands/OpenGL"
    normal="$state/tideline"
    dest="$series/OpenGL"
    options=(--profile "$dest/Tideline.tds")
fi
if [[ ! -x "$launcher" ]]; then
    printf 'The unpacked game is missing. Expected %s\n' "$launcher" >&2
    exit 1
fi
for arg in "$@"; do
    case "${arg,,}" in
        --profile|--profile=*|-userdir=*|-savedir=*|-savetouserdir)
            echo 'Use the edition launcher directly to choose a different save location.' >&2
            exit 2 ;;
    esac
done
mkdir -p -- "$dest"
if [[ ! -e "$dest/Tideline.tds" && ! -e "$dest/Tideline.tds.backup" ]]; then
    if [[ ! -f "$previous/Tideline.tds" && ! -f "$previous/Tideline.tds.backup" ]]; then
        previous="$normal"
    fi
    for name in Tideline.tds Tideline.tds.backup; do
        if [[ -f "$previous/$name" ]]; then
            temp="$(mktemp -- "$dest/.copy.XXXXXXXX")"
            trap 'unlink -- "$temp"' EXIT
            cat -- "$previous/$name" > "$temp"
            ln -- "$temp" "$dest/$name"
            unlink -- "$temp"
            trap - EXIT
        fi
    done
fi
exec "$launcher" "${options[@]}" "$@"

