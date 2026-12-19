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
STAGING_DIR="${PACKAGE_DIR}/Dinotofu-Linux-v${VERSION}"
PACKAGE_PATH="${PACKAGE_DIR}/Dinotofu-Linux-v${VERSION}-TECHNICAL-PAYLOAD.7z"
INSTALLER_STAGING_DIR="${PACKAGE_DIR}/INSTALLER-DINOTOFU-LINUX-v${VERSION}"
INSTALLER_PACKAGE_PATH="${PACKAGE_DIR}/INSTALLER-DINOTOFU-LINUX-v${VERSION}.7z"

write_installer_config_json() {
    local target_file="$1"
    python3 - "$target_file" "$REPO_NAME" <<'PY_JSON'
import json
import sys

path = sys.argv[1]
repo = sys.argv[2]
config = {
    "repo": repo,
    "assetPattern": "Dinotofu-Linux-v*.7z",
    "installDir": "~/ProjetDinotofu",
}
with open(path, "w", encoding="utf-8") as handle:
    json.dump(config, handle, ensure_ascii=False, indent=2)
    handle.write("\n")
PY_JSON
}

mkdir -p "${PACKAGE_DIR}"
rm -rf "${STAGING_DIR}" "${PACKAGE_PATH}" "${INSTALLER_STAGING_DIR}" "${INSTALLER_PACKAGE_PATH}"

FAST_LD_FLAG=""
if command -v mold >/dev/null 2>&1; then
    FAST_LD_FLAG="-fuse-ld=mold"
elif command -v lld >/dev/null 2>&1; then
    FAST_LD_FLAG="-fuse-ld=lld"
fi

make clean >/dev/null 2>&1 || true
make -j"$(nproc 2>/dev/null || echo 2)" TARGET_ARCH="${TARGET_ARCH:-x86-64}" OPT_LEVEL="${OPT_LEVEL:--O2}" LDFLAGS="-static-libstdc++ -static-libgcc -s ${FAST_LD_FLAG}"

GUI_BUILT="false"
HAS_QT6="false"
if command -v pkg-config >/dev/null 2>&1 && pkg-config --exists Qt6Widgets 2>/dev/null; then
    HAS_QT6="true"
elif command -v qmake6 >/dev/null 2>&1 && [[ -d "$(qmake6 -query QT_INSTALL_HEADERS 2>/dev/null)/QtWidgets" ]]; then
    HAS_QT6="true"
elif [[ -d "/usr/include/x86_64-linux-gnu/qt6/QtWidgets" ]]; then
    HAS_QT6="true"
fi

if [[ "${HAS_QT6}" == "true" ]]; then
    echo "==> Qt6Widgets detecte : compilation de l'interface graphique DinotofuGUI..."
    make -j"$(nproc 2>/dev/null || echo 2)" gui TARGET_ARCH="${TARGET_ARCH:-x86-64}" OPT_LEVEL="${OPT_LEVEL:--O2}" LDFLAGS="-s ${FAST_LD_FLAG}"
    if [[ -x "output/DinotofuGUI" ]]; then
        GUI_BUILT="true"
    fi
else
    echo "==> Qt6Widgets non detecte : packaging terminal seul (installe qt6-base-dev pour embarquer DinotofuGUI)."
fi

if [[ "${REQUIRE_LINUX_GUI:-0}" == "1" && "${GUI_BUILT}" != "true" ]]; then
    echo "Erreur : REQUIRE_LINUX_GUI=1 mais output/DinotofuGUI n'a pas ete genere !" >&2
    exit 1
fi

# -----------------------------------------------------------------------------
# Technical game payload. The historical Dinotofu-<OS>-v* prefix is preserved for old launcher/updater wildcard compatibility; the visible suffix marks it as technical.
# -----------------------------------------------------------------------------
mkdir -p "${STAGING_DIR}"
cp -r assets "${STAGING_DIR}/" 2>/dev/null || true
cp -r styles "${STAGING_DIR}/" 2>/dev/null || true
mkdir -p "${STAGING_DIR}/Documentation"
bash ./scripts/stage_release_documentation.sh "${STAGING_DIR}/Documentation" "Linux"
rm -rf "${STAGING_DIR}/assets/saves"
cp tools/linux/DinotofuInstaller.sh "${STAGING_DIR}/Installer-Dinotofu.sh" 2>/dev/null || true
cp tools/linux/DinotofuLauncher.sh "${STAGING_DIR}/DinotofuLauncher.sh" 2>/dev/null || true
cp tools/linux/Lancer-Dinotofu.sh "${STAGING_DIR}/Lancer-Dinotofu.sh" 2>/dev/null || true
cp tools/linux/Lancer-Dinotofu-Terminal.sh "${STAGING_DIR}/Lancer-Dinotofu-Terminal.sh" 2>/dev/null || true
write_installer_config_json "${STAGING_DIR}/dinotofu-installer.config.json"
cp output/Dinotofu "${STAGING_DIR}/Dinotofu"
if command -v strip >/dev/null 2>&1; then
    strip --strip-all "${STAGING_DIR}/Dinotofu" 2>/dev/null || true
fi
if [[ "${GUI_BUILT}" == "true" ]]; then
    cp output/DinotofuGUI "${STAGING_DIR}/DinotofuGUI"
    if command -v strip >/dev/null 2>&1; then
        strip --strip-all "${STAGING_DIR}/DinotofuGUI" 2>/dev/null || true
    fi
    chmod +x "${STAGING_DIR}/DinotofuGUI" || true
fi
echo "${VERSION}" > "${STAGING_DIR}/version.txt"
chmod +x "${STAGING_DIR}/Dinotofu" "${STAGING_DIR}/Installer-Dinotofu.sh" "${STAGING_DIR}/DinotofuLauncher.sh" "${STAGING_DIR}/Lancer-Dinotofu.sh" "${STAGING_DIR}/Lancer-Dinotofu-Terminal.sh" || true

(
    cd "${PACKAGE_DIR}"
    7z a -t7z -m0=lzma2 -mx=5 -mmt=on "$(basename "${PACKAGE_PATH}")" "$(basename "${STAGING_DIR}")" \
        -xr!saves -xr!accounts -xr!characters -xr!exported_accounts -xr!import_accounts \
        -xr!*.o -xr!*.d -xr!*.log -xr!*.tmp
)

rm -rf "${STAGING_DIR}"

# -----------------------------------------------------------------------------
# Player-facing installer pack: installer only + text documentation.
# -----------------------------------------------------------------------------
mkdir -p "${INSTALLER_STAGING_DIR}/Documentation"
bash ./scripts/stage_release_documentation.sh "${INSTALLER_STAGING_DIR}/Documentation" "Linux" "installer"
cp tools/linux/DinotofuInstaller.sh "${INSTALLER_STAGING_DIR}/INSTALLER-DINOTOFU.sh"
chmod +x "${INSTALLER_STAGING_DIR}/INSTALLER-DINOTOFU.sh"

if find "${INSTALLER_STAGING_DIR}/Documentation" -type f ! -name '*.txt' | grep -q .; then
    echo "Erreur : le dossier Documentation du pack installateur Linux contient autre chose que des .txt" >&2
    exit 1
fi
if [[ "$(find "${INSTALLER_STAGING_DIR}" -mindepth 1 -maxdepth 1 | wc -l)" -ne 2 ]]; then
    echo "Erreur : le pack installateur Linux doit contenir exactement INSTALLER-DINOTOFU.sh + Documentation/" >&2
    exit 1
fi
(
    cd "${INSTALLER_STAGING_DIR}"
    7z a -t7z -m0=lzma2 -mx=5 -mmt=on "../$(basename "${INSTALLER_PACKAGE_PATH}")" INSTALLER-DINOTOFU.sh Documentation >/dev/null
)
rm -rf "${INSTALLER_STAGING_DIR}"

make clean >/dev/null 2>&1 || true

echo "Payload Linux créé : ${PACKAGE_PATH}"
echo "Pack installateur Linux créé : ${INSTALLER_PACKAGE_PATH}"
