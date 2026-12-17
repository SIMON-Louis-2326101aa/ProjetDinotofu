#!/usr/bin/env bash
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [[ ! -t 0 && "${DINOTOFU_IN_TERMINAL:-0}" != "1" && -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]]; then
    SELF_PATH="$(readlink -f "${BASH_SOURCE[0]}" 2>/dev/null || echo "${BASH_SOURCE[0]}")"
    for term_cmd in konsole kitty alacritty ghostty xfce4-terminal gnome-terminal mate-terminal tilix wezterm foot xterm x-terminal-emulator; do
        command -v "$term_cmd" >/dev/null 2>&1 || continue
        case "$term_cmd" in
            konsole|xfce4-terminal|mate-terminal|tilix|alacritty|xterm|x-terminal-emulator)
                exec "$term_cmd" -e env DINOTOFU_IN_TERMINAL=1 bash "$SELF_PATH" "$@"
                ;;
            gnome-terminal)
                exec "$term_cmd" -- env DINOTOFU_IN_TERMINAL=1 bash "$SELF_PATH" "$@"
                ;;
            kitty|ghostty|foot)
                exec "$term_cmd" env DINOTOFU_IN_TERMINAL=1 bash "$SELF_PATH" "$@"
                ;;
            wezterm)
                exec "$term_cmd" start -- env DINOTOFU_IN_TERMINAL=1 bash "$SELF_PATH" "$@"
                ;;
        esac
    done
fi
trap 'exit 0' INT TERM
"${SCRIPT_DIR}/DinotofuLauncher.sh" "$@" || true
exit 0
