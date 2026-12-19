#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [[ "$(basename "$SCRIPT_DIR")" == "linux" && "$(basename "$(dirname "$SCRIPT_DIR")")" == "tools" ]]; then
    SCRIPT_DIR="$(cd "${SCRIPT_DIR}/../.." && pwd)"
fi
CONFIG_FILE="${SCRIPT_DIR}/dinotofu-installer.config.json"
REPO="${DINOTOFU_REPO:-}"
ASSET_PATTERN="${DINOTOFU_ASSET_PATTERN:-Dinotofu-Linux-v*.7z}"
INSTALL_DIR="$SCRIPT_DIR"
NO_UPDATE="false"
LAUNCH_MODE="auto"
INSTALL_DIR_FROM_ARG="false"
GUI_PREVIEW_HAS_SERVER="false"

for arg in "$@"; do
    case "$arg" in
        --no-update) NO_UPDATE="true" ;;
        --terminal|--mode=terminal) LAUNCH_MODE="terminal" ;;
        --gui|--mode=gui) LAUNCH_MODE="gui" ;;
        --choose-gui) LAUNCH_MODE="choose-gui" ;;
        --auto|--mode=auto) LAUNCH_MODE="auto" ;;
        --install-dir=*) INSTALL_DIR="${arg#--install-dir=}"; INSTALL_DIR_FROM_ARG="true" ;;
    esac
done

read_config_value() {
    local key="$1"
    [[ -f "$CONFIG_FILE" ]] || return 0
    python3 - "$CONFIG_FILE" "$key" <<'PY' 2>/dev/null || true
import json, sys
with open(sys.argv[1], encoding='utf-8') as f:
    data = json.load(f)
value = data.get(sys.argv[2], '')
print(value if value is not None else '')
PY
}

normalize_project_dir() {
    local path_text="$1"
    path_text="${path_text/#\~/$HOME}"
    path_text="${path_text%/}"
    if [[ "$(basename "$path_text")" == "ProjetDinotofu" ]]; then
        echo "$path_text"
    else
        echo "${path_text}/ProjetDinotofu"
    fi
}

if [[ -z "$REPO" ]]; then REPO="$(read_config_value repo)"; fi
# Legacy packages used a placeholder repo. Treat it as unconfigured so old installs can update again.
if [[ -z "$REPO" || "$REPO" == "TON_COMPTE/TON_REPO" || "$REPO" != */* ]]; then
    REPO="SIMON-Louis-2326101aa/ProjetDinotofu"
fi
configured_pattern="$(read_config_value assetPattern)"
[[ -z "$configured_pattern" ]] || ASSET_PATTERN="$configured_pattern"
if [[ "$INSTALL_DIR_FROM_ARG" == "true" ]]; then
    INSTALL_DIR="$(normalize_project_dir "$INSTALL_DIR")"
else
    INSTALL_DIR="$SCRIPT_DIR"
fi

normalize_version() {
    echo "${1#v}" | tr -d '[:space:]'
}

version_is_older() {
    local local_version_text="$1"
    local remote_version_text="$2"
    python3 - "$local_version_text" "$remote_version_text" <<'PY_VERSION_COMPARE' >/dev/null 2>&1
import re
import sys

def parse(value):
    value = value.strip().lstrip('vV')
    if not re.fullmatch(r'\d+(?:\.\d+){0,2}', value):
        return (0, 0, 0)
    parts = [int(part) for part in value.split('.')]
    while len(parts) < 3:
        parts.append(0)
    return tuple(parts[:3])

sys.exit(0 if parse(sys.argv[1]) < parse(sys.argv[2]) else 1)
PY_VERSION_COMPARE
}

local_version="0.00.00"
if [[ -f "${INSTALL_DIR}/version.txt" ]]; then
    local_version="$(normalize_version "$(cat "${INSTALL_DIR}/version.txt")")"
elif [[ -f "${INSTALL_DIR}/scripts/get_version.sh" ]]; then
    local_version="$(normalize_version "$(bash "${INSTALL_DIR}/scripts/get_version.sh" 2>/dev/null || echo "0.00.00")")"
fi

installed_runnable_exists() {
    local candidates=(
        "${INSTALL_DIR}/DinotofuGUI"
        "${INSTALL_DIR}/DinotofuGui"
        "${INSTALL_DIR}/output/DinotofuGUI"
        "${INSTALL_DIR}/output/DinotofuGui"
        "${INSTALL_DIR}/bin/DinotofuGUI"
        "${INSTALL_DIR}/bin/DinotofuGui"
        "${INSTALL_DIR}/Dinotofu"
        "${INSTALL_DIR}/output/Dinotofu"
        "${INSTALL_DIR}/bin/Dinotofu"
    )

    local candidate
    for candidate in "${candidates[@]}"; do
        if [[ -x "$candidate" || -f "$candidate" ]]; then
            return 0
        fi
    done

    return 1
}

stop_dinotofu_background_processes() {
    unset DINOTOFU_GUI_INPUT_MODE || true
    unset DINOTOFU_GUI_INPUT_FILE || true
    unset DINOTOFU_GUI_INPUT_QUEUE_DIR || true
    local target_dir="${1:-$INSTALL_DIR}"
    target_dir="${target_dir%/}"
    local debug_dir="${target_dir}/gui_debug"
    if [[ -f "${debug_dir}/server.pid" ]]; then
        local spid
        spid="$(cat "${debug_dir}/server.pid" 2>/dev/null || true)"
        if [[ -n "$spid" && "$spid" =~ ^[0-9]+$ && "$spid" != "$$" && "$spid" != "$PPID" ]]; then
            kill -TERM "$spid" 2>/dev/null || true
        fi
        rm -f "${debug_dir}/server.pid"
    fi
    if [[ -f "${debug_dir}/game.pid" ]]; then
        local gpid
        gpid="$(cat "${debug_dir}/game.pid" 2>/dev/null || true)"
        if [[ -n "$gpid" && "$gpid" =~ ^[0-9]+$ && "$gpid" != "$$" && "$gpid" != "$PPID" ]]; then
            kill -TERM "$gpid" 2>/dev/null || true
        fi
        rm -f "${debug_dir}/game.pid"
    fi

    # Arret des serveurs preview associes au repertoire cible
    local pids
    pids="$(pgrep -f "serve_gui_preview.py.*${target_dir}" 2>/dev/null || true)"
    for pid in $pids; do
        if [[ "$pid" != "$$" && "$pid" != "$PPID" ]]; then
            kill -TERM "$pid" 2>/dev/null || true
        fi
    done

    # Arret des binaires de jeu Dinotofu / DinotofuGUI (en excluant strictement le launcher et les scripts shell)
    pids="$(pgrep -f "${target_dir}/(output/)?(Dinotofu|DinotofuGUI)($|[[:space:]])" 2>/dev/null || true)"
    for pid in $pids; do
        if [[ "$pid" != "$$" && "$pid" != "$PPID" ]]; then
            local cmd
            cmd="$(ps -p "$pid" -o args= 2>/dev/null || true)"
            if [[ "$cmd" != *DinotofuLauncher* && "$cmd" != *Lancer-Dinotofu* && "$cmd" != *Installer-Dinotofu* && "$cmd" != *bump_version* && "$cmd" != *make* && "$cmd" != *g++* ]]; then
                kill -TERM "$pid" 2>/dev/null || true
            fi
        fi
    done
}

extract_archive() {
    local archive="$1"
    local dest="$2"
    mkdir -p "$dest"
    if [[ "$archive" == *.7z ]]; then
        if command -v 7z >/dev/null 2>&1; then
            7z x -y -o"$dest" "$archive" >/dev/null
        elif command -v bsdtar >/dev/null 2>&1; then
            bsdtar -xf "$archive" -C "$dest"
        elif command -v tar >/dev/null 2>&1; then
            tar -xf "$archive" -C "$dest"
        else
            echo "Erreur : outil introuvable pour extraire le fichier .7z (7z, bsdtar ou tar)." >&2
            return 1
        fi
    else
        if command -v unzip >/dev/null 2>&1; then
            unzip -q "$archive" -d "$dest"
        elif command -v 7z >/dev/null 2>&1; then
            7z x -y -o"$dest" "$archive" >/dev/null
        elif command -v bsdtar >/dev/null 2>&1; then
            bsdtar -xf "$archive" -C "$dest"
        else
            tar -xf "$archive" -C "$dest"
        fi
    fi
}

apply_launcher_update() {
    local release_json="$1"
    local target_dir="$2"
    local target_version="$3"
    local previous_version="${4:-0.00.00}"

    local asset_info
    mapfile -t asset_info < <(python3 - "$release_json" "$ASSET_PATTERN" <<'PY_ASSET' 2>/dev/null || true
import fnmatch, json, sys
with open(sys.argv[1], encoding='utf-8') as f:
    data = json.load(f)
pattern = sys.argv[2]
patterns = [pattern]
if pattern.endswith('.7z'): patterns.append(pattern[:-3] + '.zip')
elif pattern.endswith('.zip'): patterns.append(pattern[:-4] + '.7z')
patterns.extend(['Dinotofu-Linux-v*.7z', 'Dinotofu-Linux-v*.zip', 'Dinotofu-Linux*.7z', 'Dinotofu-Linux*.zip'])

for p in patterns:
    for asset in data.get('assets', []):
        if fnmatch.fnmatch(asset.get('name', ''), p):
            print(asset.get('name', ''))
            print(asset.get('browser_download_url', ''))
            sys.exit(0)
for asset in data.get('assets', []):
    name = asset.get('name', '')
    if 'Linux' in name and 'Installer' not in name and (name.endswith('.7z') or name.endswith('.zip')):
        print(name)
        print(asset.get('browser_download_url', ''))
        sys.exit(0)
sys.exit(1)
PY_ASSET
)

    local asset_name="${asset_info[0]:-}"
    local asset_url="${asset_info[1]:-}"

    if [[ -z "$asset_url" ]]; then
        echo "Avertissement : aucun fichier de release Linux compatible trouve pour ${ASSET_PATTERN}." >&2
        return 1
    fi

    echo "==> Fichier de mise a jour trouve : ${asset_name}"
    local worker_script
    worker_script="$(mktemp /tmp/dinotofu_updater.XXXXXX.sh)"
    cat <<'WORKER_EOF' > "$worker_script"
#!/usr/bin/env bash
set -euo pipefail

target_dir="$1"
asset_name="$2"
asset_url="$3"
target_version="$4"
launch_mode="$5"
previous_version="${6:-0.00.00}"

update_tmp="$(mktemp -d /tmp/dinotofu_update_pkg.XXXXXX)"
archive_file="${update_tmp}/${asset_name}"
extract_dir="${update_tmp}/extract"
backup_dir="${update_tmp}/save_backup"
mkdir -p "$extract_dir" "$backup_dir"

extract_archive() {
    local archive="$1"
    local dest="$2"
    mkdir -p "$dest"
    if [[ "$archive" == *.7z ]]; then
        if command -v 7z >/dev/null 2>&1; then
            7z x -y -o"$dest" "$archive" >/dev/null
        elif command -v bsdtar >/dev/null 2>&1; then
            bsdtar -xf "$archive" -C "$dest"
        elif command -v tar >/dev/null 2>&1; then
            tar -xf "$archive" -C "$dest"
        else
            echo "Erreur : outil d'extraction .7z introuvable (7z, bsdtar ou tar)." >&2
            exit 1
        fi
    else
        if command -v unzip >/dev/null 2>&1; then
            unzip -q "$archive" -d "$dest"
        elif command -v 7z >/dev/null 2>&1; then
            7z x -y -o"$dest" "$archive" >/dev/null
        elif command -v bsdtar >/dev/null 2>&1; then
            bsdtar -xf "$archive" -C "$dest"
        else
            tar -xf "$archive" -C "$dest"
        fi
    fi
}

echo ""
echo "================================================="
echo " Mise a jour Dinotofu : v${previous_version} -> v${target_version}"
echo "================================================="

echo "[1/4] Sauvegarde des donnees joueur..."
if [[ -d "$target_dir" ]]; then
    for p in assets/saves data/assets/saves saves accounts characters exported_accounts import_accounts; do
        if [[ -e "${target_dir}/${p}" ]]; then
            mkdir -p "${backup_dir}/$(dirname "$p")"
            cp -a "${target_dir}/${p}" "${backup_dir}/${p}"
        fi
    done
fi

echo "[2/4] Telechargement de v${target_version} (${asset_name})..."
if ! curl -L --progress-bar -H "User-Agent: DinotofuLauncher" "$asset_url" -o "$archive_file"; then
    echo "Erreur : echec du telechargement de la mise a jour." >&2
    rm -rf "$update_tmp"
    exit 1
fi

echo "[3/4] Extraction de la mise a jour..."
extract_archive "$archive_file" "$extract_dir"

source_dir="$extract_dir"
sub_cand="$(find "$extract_dir" -mindepth 1 -maxdepth 1 -type d | head -n 1)"
if [[ -n "$sub_cand" && ( -f "${sub_cand}/Dinotofu" || -f "${sub_cand}/output/Dinotofu" || -d "${sub_cand}/assets" || -d "${sub_cand}/data/assets" ) ]]; then
    source_dir="$sub_cand"
fi

echo "[4/4] Application dans ${target_dir} et restauration des sauvegardes..."
mkdir -p "$target_dir"
cp -a "${source_dir}/." "$target_dir/"

if [[ -d "$backup_dir" ]]; then
    cp -a "${backup_dir}/." "$target_dir/" 2>/dev/null || true
fi

echo "$target_version" > "${target_dir}/version.txt"
chmod +x "${target_dir}/Dinotofu" "${target_dir}/output/Dinotofu" \
         "${target_dir}/DinotofuLauncher.sh" "${target_dir}/Lancer-Dinotofu.sh" \
         "${target_dir}/Lancer-Dinotofu-Terminal.sh" "${target_dir}/Installer-Dinotofu.sh" 2>/dev/null || true

rm -rf "$update_tmp"
rm -f "$0" 2>/dev/null || true

echo ""
echo "================================================="
echo " Mise a jour terminee : v${previous_version} -> v${target_version} !"
echo "================================================="
echo ""
if [[ -t 0 ]]; then
    read -r -s -n 1 -p "Appuie sur une touche pour lancer Dinotofu..." _ || true
    echo ""
fi
clear 2>/dev/null || tput clear 2>/dev/null || true

exec "${target_dir}/DinotofuLauncher.sh" --no-update "--mode=${launch_mode}"
WORKER_EOF

    chmod +x "$worker_script"
    stop_dinotofu_background_processes "$target_dir" 2>/dev/null || true
    exec "$worker_script" "$target_dir" "$asset_name" "$asset_url" "$target_version" "$LAUNCH_MODE" "$previous_version"
}

run_installer_repair() {
    if [[ -x "${INSTALL_DIR}/Installer-Dinotofu.sh" ]]; then
        "${INSTALL_DIR}/Installer-Dinotofu.sh" --update --install-dir="${INSTALL_DIR}" --skip-launch --no-prompt
        return 0
    fi
    if [[ -x "${INSTALL_DIR}/DinotofuInstaller.sh" ]]; then
        "${INSTALL_DIR}/DinotofuInstaller.sh" --update --install-dir="${INSTALL_DIR}" --skip-launch --no-prompt
        return 0
    fi
    return 1
}


get_desktop_dirs() {
    local dirs=()
    if command -v xdg-user-dir >/dev/null 2>&1; then
        local xdg_desktop
        xdg_desktop="$(xdg-user-dir DESKTOP 2>/dev/null || true)"
        if [[ -n "$xdg_desktop" && -d "$xdg_desktop" ]]; then
            dirs+=("$xdg_desktop")
        fi
    fi
    if [[ -f "${HOME}/.config/user-dirs.dirs" ]]; then
        local conf_desktop
        conf_desktop="$(sed -n 's/^XDG_DESKTOP_DIR="\(.*\)"/\1/p' "${HOME}/.config/user-dirs.dirs" 2>/dev/null || true)"
        conf_desktop="${conf_desktop/\$HOME/$HOME}"
        if [[ -n "$conf_desktop" && -d "$conf_desktop" ]]; then
            dirs+=("$conf_desktop")
        fi
    fi
    for d in "${HOME}/Desktop" "${HOME}/Bureau" "${HOME}/Escritorio" "${HOME}/Schreibtisch" "${HOME}/Scrivania" "${HOME}/Bureaublad" "${HOME}/Skrivebord" "${HOME}/Рабочий стол"; do
        if [[ -d "$d" ]]; then
            dirs+=("$d")
        fi
    done
    if [[ ${#dirs[@]} -gt 0 ]]; then
        printf '%s\n' "${dirs[@]}" | awk '!seen[$0]++'
    fi
}

repair_linux_desktop_shortcuts() {
    local create_sc
    create_sc="$(read_config_value createDesktopShortcut)"
    if [[ "$create_sc" == "false" || "$create_sc" == "False" ]]; then
        return 0
    fi

    mkdir -p "${HOME}/.local/share/applications"
    local gui_icon="${INSTALL_DIR}/assets/branding/dinotofu_launcher_graphical_512.png"
    local terminal_icon="${INSTALL_DIR}/assets/branding/dinotofu_launcher_terminal_512.png"
    [[ -f "$gui_icon" ]] || gui_icon="${INSTALL_DIR}/data/assets/branding/dinotofu_launcher_graphical_512.png"
    [[ -f "$terminal_icon" ]] || terminal_icon="${INSTALL_DIR}/data/assets/branding/dinotofu_launcher_terminal_512.png"
    [[ -f "$gui_icon" ]] || gui_icon="${INSTALL_DIR}/assets/branding/dinotofu_site_logo_512.png"
    [[ -f "$gui_icon" ]] || gui_icon="${INSTALL_DIR}/data/assets/branding/dinotofu_site_logo_512.png"
    [[ -f "$gui_icon" ]] || gui_icon="${SCRIPT_DIR}/assets/branding/dinotofu_launcher_graphical_512.png"
    [[ -f "$terminal_icon" ]] || terminal_icon="$gui_icon"

    local launch_exec="${INSTALL_DIR}/Lancer-Dinotofu.sh"
    if [[ ! -x "$launch_exec" && -x "${INSTALL_DIR}/tools/linux/Lancer-Dinotofu.sh" ]]; then
        launch_exec="${INSTALL_DIR}/tools/linux/Lancer-Dinotofu.sh"
    elif [[ ! -x "$launch_exec" && -x "${INSTALL_DIR}/DinotofuLauncher.sh" ]]; then
        launch_exec="${INSTALL_DIR}/DinotofuLauncher.sh"
    elif [[ ! -x "$launch_exec" && -x "${INSTALL_DIR}/tools/linux/DinotofuLauncher.sh" ]]; then
        launch_exec="${INSTALL_DIR}/tools/linux/DinotofuLauncher.sh"
    elif [[ ! -x "$launch_exec" && -x "${SCRIPT_DIR}/tools/linux/Lancer-Dinotofu.sh" ]]; then
        launch_exec="${SCRIPT_DIR}/tools/linux/Lancer-Dinotofu.sh"
    elif [[ ! -x "$launch_exec" && -x "${SCRIPT_DIR}/tools/linux/DinotofuLauncher.sh" ]]; then
        launch_exec="${SCRIPT_DIR}/tools/linux/DinotofuLauncher.sh"
    fi

    local run_root="${INSTALL_DIR}"
    if [[ ! -d "$run_root" || "$(basename "$run_root")" == "linux" ]]; then
        run_root="${SCRIPT_DIR}"
    fi

    local gui_app="${HOME}/.local/share/applications/projetdinotofu-launcher.desktop"
    local terminal_app="${HOME}/.local/share/applications/projetdinotofu-launcher-terminal.desktop"

    cat > "$gui_app" <<DESKTOP
[Desktop Entry]
Type=Application
Name=ProjetDinotofu Launcher
Comment=Lancer Dinotofu (Interface Graphique Qt6 ou Mode Terminal)
Exec=${launch_exec}
Path=${run_root}
Icon=${gui_icon}
Terminal=false
Categories=Game;
DESKTOP
    chmod +x "$gui_app" 2>/dev/null || true
    rm -f "$terminal_app" 2>/dev/null || true

    local desktop_dirs=()
    mapfile -t desktop_dirs < <(get_desktop_dirs || true)

    for desktop_dir in "${desktop_dirs[@]}"; do
        [[ -n "$desktop_dir" && -d "$desktop_dir" ]] || continue
        local found_gui="false"
        while IFS= read -r candidate; do
            [[ -n "$candidate" ]] || continue
            base="$(basename "$candidate")"
            if [[ "$base" == "ProjetDinotofu Launcher Terminal version.desktop" || "$base" == *Terminal* || "$base" == *terminal* ]] || grep -qi "Lancer-Dinotofu-Terminal" "$candidate" 2>/dev/null; then
                rm -f "$candidate" 2>/dev/null || true
            elif [[ "$base" == "ProjetDinotofu Launcher.desktop" || ( "$base" == *Dinotofu*Launcher*.desktop && "$base" != *Terminal* ) ]] || grep -qi "Lancer-Dinotofu.sh" "$candidate" 2>/dev/null; then
                cp "$gui_app" "$candidate" || true
                chmod +x "$candidate" 2>/dev/null || true
                found_gui="true"
            fi
        done < <(find "$desktop_dir" -type f -name "*.desktop" 2>/dev/null)

        if [[ "$found_gui" != "true" ]]; then
            cp "$gui_app" "$desktop_dir/ProjetDinotofu Launcher.desktop" || true
            chmod +x "$desktop_dir/ProjetDinotofu Launcher.desktop" 2>/dev/null || true
        fi
    done
}

UPDATE_APPLIED="false"
if [[ "$NO_UPDATE" != "true" && -n "$REPO" && "$REPO" == */* ]] && command -v curl >/dev/null 2>&1 && command -v python3 >/dev/null 2>&1; then
    tmp_json="$(mktemp)"
    if curl -fsSL -H "User-Agent: DinotofuLauncher" "https://api.github.com/repos/${REPO}/releases/latest" -o "$tmp_json"; then
        remote_tag="$(python3 - "$tmp_json" <<'PY'
import json, sys
with open(sys.argv[1], encoding='utf-8') as f:
    print(json.load(f).get('tag_name',''))
PY
)"
        remote_version="$(normalize_version "$remote_tag")"
        if [[ -n "$remote_version" ]] && version_is_older "$local_version" "$remote_version"; then
            echo ""
            echo "================================================="
            echo " Mise a jour disponible : v${local_version} -> v${remote_version}"
            echo "================================================="
            do_update="true"
            if [[ -t 0 ]]; then
                read -r -p "Voulez-vous mettre a jour maintenant ? (O/n) [Defaut: O] : " update_ans || true
                if [[ -n "$update_ans" && ! "$update_ans" =~ ^[oOyY]$ ]]; then
                    do_update="false"
                    echo "Mise a jour ignoree. Lancement de la version locale v${local_version}..."
                fi
            fi
            if [[ "$do_update" == "true" ]]; then
                if apply_launcher_update "$tmp_json" "$INSTALL_DIR" "$remote_version" "$local_version"; then
                    UPDATE_APPLIED="true"
                elif run_installer_repair; then
                    UPDATE_APPLIED="true"
                fi
            fi
        elif [[ -n "$remote_version" ]] && ! installed_runnable_exists; then
            echo "Installation incomplete : aucun executable local trouve malgre une version a jour. Reparation depuis la release GitHub (v${remote_version})."
            if apply_launcher_update "$tmp_json" "$INSTALL_DIR" "$remote_version" "$local_version"; then
                UPDATE_APPLIED="true"
            elif run_installer_repair; then
                UPDATE_APPLIED="true"
            fi
        fi
    fi
    rm -f "$tmp_json"
fi

repair_linux_desktop_shortcuts

if [[ "$UPDATE_APPLIED" == "true" ]]; then
    echo ""
    echo "================================================="
    echo " Mise a jour terminee avec succes !"
    echo "================================================="
    echo ""
    if [[ -t 0 ]]; then
        read -r -s -n 1 -p "Appuie sur une touche pour lancer Dinotofu..." _ || true
        echo ""
    fi
    clear 2>/dev/null || tput clear 2>/dev/null || true
    if [[ -x "${INSTALL_DIR}/DinotofuLauncher.sh" ]]; then
        exec "${INSTALL_DIR}/DinotofuLauncher.sh" --no-update "--mode=${LAUNCH_MODE}"
    fi
fi


find_free_port() {
    local preferred="$1"
    python3 - "$preferred" <<'PYPORT' 2>/dev/null || echo "$preferred"
import socket
import sys
preferred = int(sys.argv[1])
for port in range(preferred, preferred + 20):
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as sock:
        try:
            sock.bind(("127.0.0.1", port))
        except OSError:
            continue
        print(port)
        raise SystemExit(0)
print(preferred)
PYPORT
}

wait_for_gui_server() {
    local port="$1"
    local attempts="${2:-32}"
    local url="http://127.0.0.1:${port}/gui/status"
    for _ in $(seq 1 "$attempts"); do
        if command -v python3 >/dev/null 2>&1; then
            if python3 - "$url" <<'PYWAIT' >/dev/null 2>&1
import sys
from urllib.request import urlopen
try:
    with urlopen(sys.argv[1], timeout=1) as response:
        sys.exit(0 if response.status < 500 else 1)
except Exception:
    sys.exit(1)
PYWAIT
            then
                return 0
            fi
        elif command -v curl >/dev/null 2>&1; then
            if curl -fsS --max-time 1 "$url" >/dev/null 2>&1; then
                return 0
            fi
        fi
        sleep 0.25
    done
    return 1
}

open_url_or_file() {
    local target="$1"
    if command -v xdg-open >/dev/null 2>&1; then
        xdg-open "$target" >/dev/null 2>&1 || true
    elif command -v gio >/dev/null 2>&1; then
        gio open "$target" >/dev/null 2>&1 || true
    elif command -v open >/dev/null 2>&1; then
        open "$target" >/dev/null 2>&1 || true
    else
        echo "Ouvre manuellement : $target"
    fi
}

find_gui_executable() {
    for candidate in \
        "${INSTALL_DIR}/output/DinotofuGUI" \
        "${INSTALL_DIR}/output/DinotofuGui" \
        "${INSTALL_DIR}/DinotofuGUI" \
        "${INSTALL_DIR}/DinotofuGui" \
        "${SCRIPT_DIR}/output/DinotofuGUI" \
        "${SCRIPT_DIR}/DinotofuGUI"; do
        if [[ -x "$candidate" ]]; then
            printf '%s\n' "$candidate"
            return 0
        fi
    done

    if [[ -f "${SCRIPT_DIR}/Makefile" ]] && command -v make >/dev/null 2>&1 && pkg-config --exists Qt6Widgets 2>/dev/null; then
        echo "==> Binaire Qt6 introuvable. Compilation locale de DinotofuGUI via make gui..." >&2
        if make -C "${SCRIPT_DIR}" gui >/dev/null 2>&1 && [[ -x "${SCRIPT_DIR}/output/DinotofuGUI" ]]; then
            printf '%s\n' "${SCRIPT_DIR}/output/DinotofuGUI"
            return 0
        fi
    fi

    return 1
}

find_terminal_executable() {
    if [[ -x "${INSTALL_DIR}/output/Dinotofu" ]]; then
        printf '%s\n' "${INSTALL_DIR}/output/Dinotofu"
        return 0
    fi
    if [[ -x "${INSTALL_DIR}/Dinotofu" ]]; then
        printf '%s\n' "${INSTALL_DIR}/Dinotofu"
        return 0
    fi
    if [[ -x "${SCRIPT_DIR}/output/Dinotofu" ]]; then
        printf '%s\n' "${SCRIPT_DIR}/output/Dinotofu"
        return 0
    fi
    if [[ -x "${SCRIPT_DIR}/Dinotofu" ]]; then
        printf '%s\n' "${SCRIPT_DIR}/Dinotofu"
        return 0
    fi
    if [[ -f "${SCRIPT_DIR}/Makefile" ]] && command -v make >/dev/null 2>&1; then
        echo "==> Binaire introuvable. Compilation locale de Dinotofu via make..." >&2
        if make -C "${SCRIPT_DIR}" >/dev/null 2>&1; then
            if [[ -x "${SCRIPT_DIR}/output/Dinotofu" ]]; then
                printf '%s\n' "${SCRIPT_DIR}/output/Dinotofu"
                return 0
            fi
        fi
    fi
    return 1
}

launch_terminal() {
    unset DINOTOFU_GUI_INPUT_MODE || true
    unset DINOTOFU_GUI_INPUT_FILE || true
    unset DINOTOFU_GUI_INPUT_QUEUE_DIR || true
    local executable
    if executable="$(find_terminal_executable)"; then
        local run_dir="$(dirname "$executable")"
        if [[ "$(basename "$run_dir")" == "output" ]]; then
            run_dir="$(dirname "$run_dir")"
        fi
        cd "$run_dir"
        if [[ ! -t 0 && -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]]; then
            local term_cmd
            for term_cmd in konsole kitty alacritty ghostty xfce4-terminal gnome-terminal mate-terminal tilix wezterm foot xterm x-terminal-emulator; do
                command -v "$term_cmd" >/dev/null 2>&1 || continue
                case "$term_cmd" in
                    konsole)
                        exec "$term_cmd" --workdir "$run_dir" -e "$executable" "$@"
                        ;;
                    xfce4-terminal|mate-terminal|tilix|alacritty|xterm|x-terminal-emulator)
                        exec "$term_cmd" -e "$executable" "$@"
                        ;;
                    gnome-terminal)
                        exec "$term_cmd" --working-directory="$run_dir" -- "$executable" "$@"
                        ;;
                    kitty|ghostty|foot)
                        exec "$term_cmd" "$executable" "$@"
                        ;;
                    wezterm)
                        exec "$term_cmd" start --cwd "$run_dir" -- "$executable" "$@"
                        ;;
                esac
            done
        fi
        trap 'exit 0' INT TERM
        "$executable" "$@" || true
        exit 0
    fi

    echo "Impossible de trouver l'executable terminal Dinotofu." >&2
    echo "Chemins attendus : ${INSTALL_DIR}/output/Dinotofu ou ${INSTALL_DIR}/Dinotofu" >&2
    if [[ -t 0 ]]; then
        read -r -p "Appuie sur Entree pour fermer..." _ || true
    fi
    exit 1
}

select_launch_mode_terminal_interactive() {
    local selected=0
    local options=(
        "1. Mode Terminal (recommande / classique)"
        "2. Interface Graphique Qt6 (Application native)"
    )

    render_selector() {
        printf '\033[H\033[2J'
        echo ""
        echo "================================================="
        echo " Dinotofu - Choix du mode de lancement"
        echo "================================================="
        echo " Utilise les fleches Haut/Bas + Entree (ou 1 / 2)"
        echo ""
        local i
        for i in 0 1; do
            if [[ "$i" -eq "$selected" ]]; then
                printf ' \033[48;5;236m\033[1;96m >> \033[1;97m%s \033[0m\n' "${options[$i]}"
            else
                printf '     %s\n' "${options[$i]}"
            fi
        done
        echo ""
        echo "================================================="
    }

    render_selector
    local key=""
    local seq=""
    while true; do
        IFS= read -rsn1 key || break
        if [[ "$key" == "" ]]; then
            break
        elif [[ "$key" == "1" ]]; then
            selected=0
            break
        elif [[ "$key" == "2" ]]; then
            selected=1
            break
        elif [[ "$key" == $'\x1b' ]]; then
            IFS= read -rsn2 -t 0.08 seq || true
            if [[ "$seq" == "[A" || "$seq" == "OA" ]]; then
                selected=$(( (selected + 1) % 2 ))
                render_selector
            elif [[ "$seq" == "[B" || "$seq" == "OB" ]]; then
                selected=$(( (selected + 1) % 2 ))
                render_selector
            fi
        fi
    done

    echo ""
    if [[ "$selected" -eq 1 ]]; then
        LAUNCH_MODE="gui"
    else
        LAUNCH_MODE="terminal"
    fi
}

if [[ "$LAUNCH_MODE" == "auto" ]]; then
    if [[ -t 0 ]]; then
        select_launch_mode_terminal_interactive
    elif [[ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]]; then
        LAUNCH_MODE="choose-gui"
    else
        LAUNCH_MODE="terminal"
    fi
fi

if [[ "$LAUNCH_MODE" != "terminal" ]]; then
    stop_dinotofu_background_processes "$INSTALL_DIR"
    gui_executable=""
    if gui_executable="$(find_gui_executable)"; then
        gui_run_dir="$(dirname "$gui_executable")"
        if [[ "$(basename "$gui_run_dir")" == "output" ]]; then
            gui_run_dir="$(dirname "$gui_run_dir")"
        fi
        cd "$gui_run_dir"
        echo "==> Lancement de l'application graphique Dinotofu Qt6..."
        # Aucun moteur de jeu n est lance en arriere-plan (execution native directe).
        trap 'exit 0' INT TERM
        gui_exit=0
        if [[ "$LAUNCH_MODE" == "choose-gui" ]]; then
            DINOTOFU_LAUNCHER_HANDOFF=1 "$gui_executable" --choose-mode || gui_exit=$?
        else
            DINOTOFU_LAUNCHER_HANDOFF=1 "$gui_executable" "$@" || gui_exit=$?
        fi
        if [[ "$gui_exit" -eq 42 ]]; then
            echo "==> Bascule vers la version terminale..."
            launch_terminal
        fi
        if [[ "$gui_exit" -ne 0 ]]; then
            echo ""
            echo "================================================="
            echo " Dinotofu - Interface graphique Qt6 interrompue (code ${gui_exit})"
            echo "================================================="
            echo "  L interface graphique Qt6 n a pas pu demarrer (verifie que Qt6 est installe : qt6-base / libqt6widgets6)."
            echo "  Bascule automatique vers la version terminale..."
            echo "================================================="
            if [[ -t 0 ]]; then
                read -r -p "Appuie sur Entree pour continuer en mode Terminal..." _ || true
            fi
            launch_terminal
        fi
        exit 0
    fi

    if [[ "$LAUNCH_MODE" == "gui" ]]; then
        echo ""
        echo "================================================="
        echo " Dinotofu - Interface graphique Qt6 indisponible"
        echo "================================================="
        echo "  L interface graphique Qt6 est encore en production."
        echo "  Aucun moteur de jeu n est lance en arriere-plan."
        echo "  Binaire DinotofuGUI introuvable (compile localement avec : make gui, ou mets a jour vers une release incluant DinotofuGUI)."
        echo "  Bascule automatique vers la version terminale..."
        echo "================================================="
        if [[ -t 0 ]]; then
            read -r -p "Appuie sur Entree pour continuer en mode Terminal..." _ || true
        fi
    fi
fi

launch_terminal
