#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${ROOT_DIR}"

detect_repo_name() {
    if [[ -n "${DINOTOFU_REPO:-}" ]]; then
        echo "${DINOTOFU_REPO}"
        return
    fi

    local origin_url
    origin_url="$(git config --get remote.origin.url 2>/dev/null || true)"
    if [[ -n "${origin_url}" ]]; then
        local parsed
        parsed="$(echo "${origin_url}" | sed -E 's/.*github\.com[:\/]//; s/\.git$//')"
        if [[ "${parsed}" =~ ^[^/]+/[^/]+$ ]]; then
            echo "${parsed}"
            return
        fi
    fi

    echo "SIMON-Louis-2326101aa/ProjetDinotofu"
}

VERSION="$(bash ./scripts/get_version.sh)"
REPO_NAME="$(detect_repo_name)"
PACKAGE_DIR="release_packages"
STAGING_DIR="${PACKAGE_DIR}/Dinotofu-Windows-v${VERSION}"
PACKAGE_PATH="${PACKAGE_DIR}/Dinotofu-Windows-v${VERSION}-TECHNICAL-PAYLOAD.zip"
INSTALLER_STAGING_DIR="${PACKAGE_DIR}/INSTALLER-DINOTOFU-WINDOWS-v${VERSION}"
INSTALLER_PACKAGE_PATH="${PACKAGE_DIR}/INSTALLER-DINOTOFU-WINDOWS-v${VERSION}.zip"

IS_WINDOWS_HOST="false"
case "$(uname -s 2>/dev/null || true)" in
    MINGW*|MSYS*|CYGWIN*) IS_WINDOWS_HOST="true" ;;
esac

if [[ -z "${CXX:-}" ]]; then
    if [[ "${IS_WINDOWS_HOST}" == "true" ]] && command -v g++ >/dev/null 2>&1; then
        CROSS_CXX="g++"
    else
        CROSS_CXX="x86_64-w64-mingw32-g++"
    fi
else
    CROSS_CXX="${CXX}"
fi

write_installer_config_json() {
    local target_file="$1"
    python3 - "$target_file" "$REPO_NAME" <<'PY_JSON'
import json
import sys

path = sys.argv[1]
repo = sys.argv[2]
config = {
    "repo": repo,
    "assetPattern": "Dinotofu-Windows-v*.zip",
    "installDir": r"%USERPROFILE%\ProjetDinotofu",
}
with open(path, "w", encoding="utf-8") as handle:
    json.dump(config, handle, ensure_ascii=False, indent=2)
    handle.write("\n")
PY_JSON
}

mkdir -p "${PACKAGE_DIR}"
rm -rf "${STAGING_DIR}" "${PACKAGE_PATH}" "${INSTALLER_STAGING_DIR}" "${INSTALLER_PACKAGE_PATH}"

if ! command -v "${CROSS_CXX}" >/dev/null 2>&1; then
    echo "Compilateur Windows introuvable : ${CROSS_CXX}" >&2
    echo "Sur Ubuntu/GitHub Actions : sudo apt-get install -y mingw-w64" >&2
    echo "Sur Arch/CachyOS : sudo pacman -S mingw-w64-gcc" >&2
    exit 1
fi

CXX_STD_FLAG="$(bash ./scripts/detect_cpp23_flag.sh "$CROSS_CXX")"
MAKE_CXX="${CROSS_CXX}"
if command -v ccache >/dev/null 2>&1; then
    MAKE_CXX="ccache ${CROSS_CXX}"
fi

make clean >/dev/null 2>&1 || true
make -j"$(nproc 2>/dev/null || echo 2)" \
    CXX="${MAKE_CXX}" \
    APP_NAME="Dinotofu.exe" \
    TARGET_ARCH="${TARGET_ARCH:-x86-64}" \
    OPT_LEVEL="${OPT_LEVEL:--O2}" \
    CXXFLAGS="${CXX_STD_FLAG} ${OPT_LEVEL:--O2} -march=${TARGET_ARCH:-x86-64} -pipe -Wall -Wextra -Iinclude -MMD -MP -finput-charset=UTF-8 -fexec-charset=UTF-8" \
    LDFLAGS="-s -static -static-libgcc -static-libstdc++"

GUI_BUILT="false"
if [[ "${IS_WINDOWS_HOST}" == "true" ]] && command -v pkg-config >/dev/null 2>&1 && pkg-config --exists Qt6Widgets 2>/dev/null; then
    echo "==> Qt6Widgets Windows detecte : compilation de DinotofuGUI.exe..."
    make -j"$(nproc 2>/dev/null || echo 2)" \
        gui \
        CXX="${MAKE_CXX}" \
        GUI_APP_NAME="DinotofuGUI.exe" \
        TARGET_ARCH="${TARGET_ARCH:-x86-64}" \
        OPT_LEVEL="${OPT_LEVEL:--O2}" \
        CXXFLAGS="${CXX_STD_FLAG} ${OPT_LEVEL:--O2} -march=${TARGET_ARCH:-x86-64} -pipe -Wall -Wextra -Iinclude -MMD -MP -finput-charset=UTF-8 -fexec-charset=UTF-8" \
        LDFLAGS="-s" \
        GUI_LDFLAGS="-mwindows"
    if [[ -f "output/DinotofuGUI.exe" ]]; then
        GUI_BUILT="true"
    fi
else
    echo "==> Compilation cross-Linux ou Qt6 Windows absent : packaging Dinotofu.exe seul."
fi

# -----------------------------------------------------------------------------
# Technical game payload. The historical Dinotofu-<OS>-v* prefix is preserved for old launcher/updater wildcard compatibility; the visible suffix marks it as technical.
# -----------------------------------------------------------------------------
mkdir -p "${STAGING_DIR}"
cp -r assets "${STAGING_DIR}/" 2>/dev/null || true
cp -r styles "${STAGING_DIR}/" 2>/dev/null || true
mkdir -p "${STAGING_DIR}/Documentation"
bash ./scripts/stage_release_documentation.sh "${STAGING_DIR}/Documentation" "Windows"
rm -rf "${STAGING_DIR}/assets/saves"
cp output/Dinotofu.exe "${STAGING_DIR}/Dinotofu.exe"
local_strip="${CROSS_CXX%g++}strip"
if command -v "${local_strip}" >/dev/null 2>&1; then
    "${local_strip}" --strip-all "${STAGING_DIR}/Dinotofu.exe" 2>/dev/null || true
elif command -v strip >/dev/null 2>&1; then
    strip --strip-all "${STAGING_DIR}/Dinotofu.exe" 2>/dev/null || true
fi
if [[ "${GUI_BUILT}" == "true" ]]; then
    cp output/DinotofuGUI.exe "${STAGING_DIR}/DinotofuGUI.exe"
    if command -v "${local_strip}" >/dev/null 2>&1; then
        "${local_strip}" --strip-all "${STAGING_DIR}/DinotofuGUI.exe" 2>/dev/null || true
    elif command -v strip >/dev/null 2>&1; then
        strip --strip-all "${STAGING_DIR}/DinotofuGUI.exe" 2>/dev/null || true
    fi
    WINDEPLOYQT="$(command -v windeployqt-qt6 2>/dev/null || command -v windeployqt6 2>/dev/null || command -v windeployqt 2>/dev/null || true)"
    if [[ -n "${WINDEPLOYQT}" ]]; then
        echo "==> Deploiement des DLL Qt6 pour DinotofuGUI.exe via ${WINDEPLOYQT}..."
        "${WINDEPLOYQT}" --release --no-translations --no-opengl-sw --no-system-d3d-compiler "${STAGING_DIR}/DinotofuGUI.exe"
    fi
    # Bundle MSYS2/MinGW runtime DLL dependencies referenced by DinotofuGUI.exe and deployed Qt6 DLLs
    if command -v ldd >/dev/null 2>&1; then
        echo "==> Copie des DLL runtime MinGW/UCRT64 pour DinotofuGUI.exe..."
        for scan_round in 1 2; do
            while IFS= read -r dll_path; do
                [[ -f "${dll_path}" ]] || continue
                dll_base="$(basename "${dll_path}")"
                if [[ ! -f "${STAGING_DIR}/${dll_base}" ]]; then
                    cp -f "${dll_path}" "${STAGING_DIR}/${dll_base}"
                fi
            done < <(
                ldd "${STAGING_DIR}/DinotofuGUI.exe" "${STAGING_DIR}"/*.dll 2>/dev/null \
                    | awk '/=> \/ucrt64\/|=> \/mingw64\// {print $3}' \
                    | sort -u
            )
        done
    fi
fi
cp tools/windows/DinotofuInstaller.ps1 "${STAGING_DIR}/DinotofuInstaller.ps1"
cp tools/windows/Installer-Dinotofu.cmd "${STAGING_DIR}/Installer-Dinotofu.cmd"
cp tools/windows/DinotofuLauncher.ps1 "${STAGING_DIR}/DinotofuLauncher.ps1"
cp tools/windows/Lancer-Dinotofu.cmd "${STAGING_DIR}/Lancer-Dinotofu.cmd"
cp tools/windows/Lancer-Dinotofu-Terminal.cmd "${STAGING_DIR}/Lancer-Dinotofu-Terminal.cmd"
write_installer_config_json "${STAGING_DIR}/dinotofu-installer.config.json"
echo "${VERSION}" > "${STAGING_DIR}/version.txt"

(
    cd "${PACKAGE_DIR}"
    7z a -tzip -mx=5 -mmt=on "$(basename "${PACKAGE_PATH}")" "$(basename "${STAGING_DIR}")" \
        -xr!saves -xr!accounts -xr!characters -xr!exported_accounts -xr!import_accounts \
        -xr!*.o -xr!*.d -xr!*.log -xr!*.tmp
)

rm -rf "${STAGING_DIR}"

# -----------------------------------------------------------------------------
# Player-facing installer pack: installer only + text documentation.
# The game payload stays separate so existing updaters keep their historical name.
# -----------------------------------------------------------------------------
mkdir -p "${INSTALLER_STAGING_DIR}/Documentation"
bash ./scripts/stage_release_documentation.sh "${INSTALLER_STAGING_DIR}/Documentation" "Windows" "installer"
cat > "${INSTALLER_STAGING_DIR}/INSTALLER-DINOTOFU.cmd" <<EOF_INSTALLER
@echo off
chcp 65001 >nul
setlocal
set "DINOTOFU_TMP_PS1=%TEMP%\DinotofuInstaller-%RANDOM%-%RANDOM%.ps1"
echo Recuperation de l'installateur Dinotofu...
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "\$ErrorActionPreference='Stop'; try { Invoke-WebRequest -UseBasicParsing -Uri 'https://raw.githubusercontent.com/${REPO_NAME}/v${VERSION}/tools/windows/DinotofuInstaller.ps1' -OutFile '%DINOTOFU_TMP_PS1%' } catch { Invoke-WebRequest -UseBasicParsing -Uri 'https://raw.githubusercontent.com/${REPO_NAME}/main/tools/windows/DinotofuInstaller.ps1' -OutFile '%DINOTOFU_TMP_PS1%' }"
if errorlevel 1 goto download_error
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%DINOTOFU_TMP_PS1%" -Repo "${REPO_NAME}" -AssetPattern "Dinotofu-Windows-v*.zip"
set "DINOTOFU_EXIT=%ERRORLEVEL%"
del /q "%DINOTOFU_TMP_PS1%" >nul 2>&1
if not "%DINOTOFU_EXIT%"=="0" goto install_error
exit /b 0
:download_error
echo Impossible de recuperer le moteur d'installation. Verifie la connexion Internet et la release GitHub.
pause
exit /b 1
:install_error
echo L'installation Dinotofu a echoue. Code : %DINOTOFU_EXIT%
pause
exit /b %DINOTOFU_EXIT%
EOF_INSTALLER

if find "${INSTALLER_STAGING_DIR}/Documentation" -type f ! -name '*.txt' | grep -q .; then
    echo "Erreur : le dossier Documentation du pack installateur Windows contient autre chose que des .txt" >&2
    exit 1
fi
if [[ "$(find "${INSTALLER_STAGING_DIR}" -mindepth 1 -maxdepth 1 | wc -l)" -ne 2 ]]; then
    echo "Erreur : le pack installateur Windows doit contenir exactement INSTALLER-DINOTOFU.cmd + Documentation/" >&2
    exit 1
fi
(
    cd "${INSTALLER_STAGING_DIR}"
    7z a -tzip -mx=5 -mmt=on "../$(basename "${INSTALLER_PACKAGE_PATH}")" INSTALLER-DINOTOFU.cmd Documentation >/dev/null
)
rm -rf "${INSTALLER_STAGING_DIR}"

make clean >/dev/null 2>&1 || true

echo "Payload Windows créé : ${PACKAGE_PATH}"
echo "Pack installateur Windows créé : ${INSTALLER_PACKAGE_PATH}"
