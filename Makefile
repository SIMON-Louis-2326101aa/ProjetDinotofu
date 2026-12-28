# =========================================================
# DINOTOFU - LINUX MAKEFILE
# DINOTOFU - MAKEFILE LINUX
# =========================================================
#
# Available commands:
# Commandes disponibles :
#
#   make                 Build the project / Compiler le projet
#   make run             Build and run / Compiler et lancer
#   make clean           Remove generated files / Supprimer les fichiers générés
#   make test            Build and run lightweight project checks / Compiler et tester les invariants
#   make check           Clean, validate tree, branding and run tests / Contrôles complets avant commit
#   make rebuild         Clean then rebuild / Nettoyer puis recompiler
#   make strip           Strip debug symbols from binary / Retirer les symboles de debug
#   make launch          Build then launch / Compiler puis lancer
#   make help            Display help with all available commands / Afficher l'aide
#   make install-desktop Create a Linux desktop launcher / Créer un lanceur Linux
#   make desktop         Alias for install-desktop / Alias de install-desktop
#   make remove-desktop  Remove the Linux desktop launcher / Supprimer le lanceur Linux
#   make package-source  Create clean source ZIP / Créer ZIP source propre
#   make package-linux-release Build and package Linux release / Créer release Linux
#   make package-windows-release Build and package Windows release / Créer release Windows
#   make bump-patch      Increase patch version / Augmenter la version patch
#   make release-push    Bump patch, commit and push / Publier un patch
#   make release-check   Verify source tree before sharing / Vérifier le projet avant ZIP
#   make pre-push        Full source validation before Git push / Validation complète avant push Git
#   make gui             Build the Qt6 graphical interface / Compiler l'interface graphique Qt6
#   make run-gui         Build and launch the Qt6 GUI / Compiler et lancer l'interface Qt6
#
#
# Direct launch after build:
# Lancement direct après compilation :
#
#   ./output/Dinotofu
#
# =========================================================


# =========================================================
# CONFIGURATION
# CONFIGURATION
.DEFAULT_GOAL := all

# Compilation parallèle automatique sur tous les cœurs disponibles
ifeq ($(filter -j%,$(MAKEFLAGS)),)
  NPROCS ?= $(shell nproc 2>/dev/null || getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)
  MAKEFLAGS += -j$(NPROCS)
endif

# Sélection automatique du compilateur le plus performant (clang++ > g++)
ifneq ($(filter undefined default,$(origin CXX)),)
  ifneq ($(shell command -v clang++ 2>/dev/null),)
    CXX := clang++
  else
    CXX := g++
  endif
endif

AR          ?= ar
TARGET_ARCH ?= native
OPT_LEVEL   ?= -Og

# Détection et intégration automatique de ccache
ifneq ($(shell command -v ccache 2>/dev/null),)
  ifeq ($(findstring ccache,$(CXX)),)
    override CXX := ccache $(CXX)
  endif
endif

# Sélection automatique du linker le plus rapide (mold > lld > ld, hors macOS Apple ld et MinGW Windows)
UNAME_S := $(shell uname -s 2>/dev/null || echo Linux)
ifeq ($(filter -fuse-ld=%,$(LDFLAGS)),)
  ifeq ($(findstring Darwin,$(UNAME_S))$(findstring MINGW,$(UNAME_S))$(findstring MSYS,$(UNAME_S)),)
    ifneq ($(shell command -v mold 2>/dev/null),)
      LDFLAGS += -fuse-ld=mold
    else ifneq ($(shell command -v lld 2>/dev/null),)
      LDFLAGS += -fuse-ld=lld
    endif
  endif
endif

# Détection des paquets optionnels recommandés pour l'accélération
MISSING_SPEED_TOOLS :=
ifeq ($(shell command -v ccache 2>/dev/null),)
  MISSING_SPEED_TOOLS += ccache
endif
ifeq ($(shell command -v mold 2>/dev/null),)
  ifeq ($(shell command -v lld 2>/dev/null),)
    MISSING_SPEED_TOOLS += mold
  endif
endif

CXX_STD_FLAG ?= $(shell bash ./scripts/detect_cpp23_flag.sh "$(CXX)")
COMMON_FLAGS := $(CXX_STD_FLAG) -march=$(TARGET_ARCH) -pipe -Wall -Wextra -Iinclude -MMD -MP -finput-charset=UTF-8 -fexec-charset=UTF-8
CXXFLAGS      = $(COMMON_FLAGS) $(OPT_LEVEL)
LDFLAGS      ?=

SRC_DIR  := src
OBJ_DIR  := build
BIN_DIR  := output

APP_NAME := Dinotofu
TARGET   := $(BIN_DIR)/$(APP_NAME)
STATIC_LIB := $(OBJ_DIR)/libdinotofu.a


# =========================================================
# SOURCES / OBJECT FILES
# SOURCES / FICHIERS OBJETS
# =========================================================

ALL_SRCS := $(shell find $(SRC_DIR) -type f -name "*.cpp")
QT_SRCS  := $(filter $(SRC_DIR)/gui_main.cpp $(SRC_DIR)/interface/qt/%,$(ALL_SRCS))
SRCS     := $(filter-out $(QT_SRCS),$(ALL_SRCS))
OBJS     := $(patsubst $(SRC_DIR)/%.cpp,$(OBJ_DIR)/%.o,$(SRCS))
DEPS     := $(OBJS:.o=.d)
LIB_OBJS := $(filter-out $(OBJ_DIR)/main.o,$(OBJS))

# =========================================================
# QT6 GRAPHICAL INTERFACE (OPTIONAL TARGET: make gui)
# INTERFACE GRAPHIQUE QT6 (CIBLE OPTIONNELLE : make gui)
# =========================================================

GUI_APP_NAME ?= DinotofuGUI
GUI_TARGET   := $(BIN_DIR)/$(GUI_APP_NAME)
GUI_LDFLAGS  ?=
QT_CXXFLAGS   = $(shell \
	flags="$$(pkg-config --cflags Qt6Widgets 2>/dev/null || true)"; \
	if [ -n "$$flags" ]; then echo "$$flags"; \
	else \
		inc="$$(command -v qmake6 >/dev/null 2>&1 && qmake6 -query QT_INSTALL_HEADERS 2>/dev/null || true)"; \
		if [ -z "$$inc" ] && [ -d /usr/include/x86_64-linux-gnu/qt6 ]; then inc="/usr/include/x86_64-linux-gnu/qt6"; fi; \
		if [ -n "$$inc" ] && [ -d "$$inc/QtWidgets" ]; then \
			echo "-fPIC -I$$inc -I$$inc/QtCore -I$$inc/QtGui -I$$inc/QtWidgets"; \
		fi; \
	fi)
QT_LIBS       = $(shell \
	libs="$$(pkg-config --libs Qt6Widgets 2>/dev/null || true)"; \
	if [ -n "$$libs" ]; then echo "$$libs"; \
	else \
		libdir="$$(command -v qmake6 >/dev/null 2>&1 && qmake6 -query QT_INSTALL_LIBS 2>/dev/null || true)"; \
		if [ -z "$$libdir" ] && [ -d /usr/lib/x86_64-linux-gnu ]; then libdir="/usr/lib/x86_64-linux-gnu"; fi; \
		if [ -n "$$libdir" ] && ( [ -e "$$libdir/libQt6Widgets.so" ] || [ -e "$$libdir/libQt6Widgets.so.6" ] ); then \
			echo "-L$$libdir -lQt6Widgets -lQt6Gui -lQt6Core"; \
		fi; \
	fi)
QT_MOC        = $(shell for cand in \
	"$$(pkg-config --variable=libexecdir Qt6Core 2>/dev/null)/moc" \
	"$$(pkg-config --variable=libexecdir Qt6Core 2>/dev/null)/moc.exe" \
	"$$(command -v qmake6 >/dev/null 2>&1 && qmake6 -query QT_HOST_LIBEXECS 2>/dev/null)/moc" \
	"$$(command -v qmake6 >/dev/null 2>&1 && qmake6 -query QT_HOST_LIBEXECS 2>/dev/null)/moc.exe" \
	/usr/lib/qt6/moc /usr/lib/qt6/libexec/moc /usr/libexec/qt6/moc \
	/ucrt64/share/qt6/bin/moc.exe /ucrt64/share/qt6/bin/moc \
	/opt/homebrew/share/qt/libexec/moc /usr/local/share/qt/libexec/moc \
	"$$(command -v moc-qt6 2>/dev/null)" "$$(command -v moc 2>/dev/null)"; do \
	if [ -x "$$cand" ]; then echo "$$cand"; break; fi; done)

QT_HEADERS   := $(shell find $(SRC_DIR)/interface/qt -type f \( -name "*.hpp" -o -name "*.h" \) -exec grep -l "Q_OBJECT" {} + 2>/dev/null)
MOC_SRCS     := $(patsubst $(SRC_DIR)/interface/qt/%.hpp,$(OBJ_DIR)/interface/qt/moc_%.cpp,$(filter %.hpp,$(QT_HEADERS)))
MOC_OBJS     := $(MOC_SRCS:.cpp=.o)
MOC_DEPS     := $(MOC_OBJS:.o=.d)
QT_OBJS      := $(patsubst $(SRC_DIR)/%.cpp,$(OBJ_DIR)/%.o,$(QT_SRCS))
QT_DEPS      := $(QT_OBJS:.o=.d)


# =========================================================
# MAIN RULES
# RÈGLES PRINCIPALES
# =========================================================

all: show-speed-hints $(TARGET) $(STATIC_LIB)
	@echo ""
	@echo "Build terminé avec succès."
	@echo "Exécutable : $(TARGET)"
	@echo "Pour lancer : make run"
	@echo ""

dev: all

opt: OPT_LEVEL := -O3
opt: all

release: OPT_LEVEL := -O3
release: all

show-speed-hints:
ifneq ($(strip $(MISSING_SPEED_TOOLS)),)
	@echo "---------------------------------------------------------"
	@echo " [ASTUCE] Des outils d'accélération ne sont pas installés : $(MISSING_SPEED_TOOLS)"
	@echo "          Pour accélérer la compilation x10 sur votre système :"
	@echo "            Arch / CachyOS : sudo pacman -S ccache mold"
	@echo "            Debian / Ubuntu: sudo apt install ccache mold"
	@echo "            Fedora         : sudo dnf install ccache mold"
	@echo "            macOS          : brew install ccache"
	@echo "---------------------------------------------------------"
	@echo ""
endif

$(TARGET): $(OBJS)
	@mkdir -p $(BIN_DIR)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)
	@chmod u+x $@

$(STATIC_LIB): $(LIB_OBJS)
	@mkdir -p $(dir $@)
	@$(AR) rcs $@ $^

$(OBJ_DIR)/gui_main.o: $(SRC_DIR)/gui_main.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(QT_CXXFLAGS) -c $< -o $@

$(OBJ_DIR)/interface/qt/moc_%.cpp: $(SRC_DIR)/interface/qt/%.hpp
	@mkdir -p $(dir $@)
	@test -n "$(QT_MOC)" || { echo "Erreur : outil Qt6 'moc' introuvable (installe qt6-base / qt6-base-dev)." >&2; exit 1; }
	$(QT_MOC) $< -o $@

$(OBJ_DIR)/interface/qt/moc_%.o: $(OBJ_DIR)/interface/qt/moc_%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(QT_CXXFLAGS) -c $< -o $@

$(OBJ_DIR)/interface/qt/%.o: $(SRC_DIR)/interface/qt/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(QT_CXXFLAGS) -c $< -o $@

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(GUI_TARGET): $(STATIC_LIB) $(QT_OBJS) $(MOC_OBJS)
	@test -n "$(QT_LIBS)" || { echo "Erreur : bibliothèques Qt6Widgets introuvables (pkg-config Qt6Widgets)." >&2; exit 1; }
	@mkdir -p $(BIN_DIR)
	$(CXX) $(CXXFLAGS) -o $@ $(QT_OBJS) $(MOC_OBJS) $(STATIC_LIB) $(LDFLAGS) $(GUI_LDFLAGS) $(QT_LIBS)
	@chmod u+x $@

-include $(DEPS)
-include $(QT_DEPS)
-include $(MOC_DEPS)


# =========================================================
# USEFUL COMMANDS
# COMMANDES UTILES
# =========================================================


test: all $(STATIC_LIB)
	@CXX="$(CXX)" LDFLAGS="$(LDFLAGS)" bash ./scripts/test_project.sh

check: clean
	@echo "=== [1/3] Validation de l'arborescence et des conventions ==="
	@chmod +x ./scripts/validate_release_tree.sh
	@./scripts/validate_release_tree.sh
	@echo ""
	@echo "=== [2/3] Validation des assets de branding ==="
	@chmod +x ./scripts/validate_branding_assets.sh
	@./scripts/validate_branding_assets.sh
	@echo ""
	@echo "=== [3/3] Compilation et exécution de la suite de tests ==="
	@$(MAKE) test
	@echo ""
	@echo "========================================================="
	@echo " Tous les contrôles ont réussi avec succès !"
	@echo "========================================================="

help:
	@echo "========================================================="
	@echo " DINOTOFU - AIDE MAKEFILE"
	@echo "========================================================="
	@echo ""
	@echo " Compilation & Exécution locale :"
	@echo "   make                     Compiler rapidement (-Og) en parallèle (output/$(APP_NAME))"
	@echo "   make dev                 Alias de make (compilation dev rapide -Og)"
	@echo "   make release / opt       Compiler avec optimisation maximale (-O3) pour le jeu"
	@echo "   make run [ARGS=...]      Compiler puis lancer le jeu dans le terminal"
	@echo "   make launch [ARGS=...]   Compiler, effacer l'écran puis lancer"
	@echo "   make clean               Supprimer les objets, binaires et dossiers de debug"
	@echo "   make rebuild             Nettoyer puis recompiler de zéro"
	@echo "   make strip               Retirer les symboles de débogage du binaire"
	@echo "   make CXX=clang++ / g++   Forcer un compilateur (auto-détecté : clang++ puis g++)"
	@echo ""
	@echo " Tests & Qualité de code :"
	@echo "   make test                Exécuter la suite de tests du projet"
	@echo "   make check               Nettoyer, valider l'arborescence, branding et tests"
	@echo "   make release-check       Vérifier l'arborescence avant création d'archive"
	@echo "   make pre-push            Nettoyer, auditer, valider les JSON, compiler et exécuter tous les tests avant Git"
	@echo ""
	@echo " Interface Graphique Qt6 (en développement) :"
	@echo "   make gui                 Compiler l'interface graphique Qt6 (output/DinotofuGUI)"
	@echo "   make run-gui             Compiler et lancer l'interface graphique Qt6"
	@echo ""
	@echo " Raccourcis Système (Linux Desktop) :"
	@echo "   make install-desktop     Créer le raccourci (.desktop) sur le bureau"
	@echo "   make remove-desktop      Supprimer le raccourci (.desktop)"
	@echo ""
	@echo " Distribution & Packaging :"
	@echo "   make package-linux-release   Compiler et créer l'archive 7z Linux"
	@echo "   make package-windows-release Compiler et créer l'archive 7z Windows"
	@echo "   make package-source          Créer l'archive 7z des sources propres"
	@echo "   make bump-patch / minor      Incrémenter la version (patch/minor)"
	@echo "   make release-push            Incrémenter le patch, commiter et pusher"
	@echo "   make help                Afficher ce message d'aide"
	@echo "========================================================="

run: all
	@echo "Lancement de $(APP_NAME)..."
	@./$(TARGET) $(ARGS)

launch: all
	@clear 2>/dev/null || true
	@./$(TARGET) $(ARGS)

clean:
	@rm -rf $(OBJ_DIR) $(BIN_DIR) gui_debug
	@echo "Nettoyage terminé."

rebuild: clean
	@$(MAKE) all

strip: $(TARGET)
	@strip --strip-all $(TARGET) 2>/dev/null || true
	@echo "Symboles de debug retirés de $(TARGET)."


# =========================================================
# CLICKABLE LINUX LAUNCHER
# LANCEUR CLIQUABLE LINUX
# =========================================================

install-desktop: all
	@mkdir -p ~/.local/share/applications
	@echo "[Desktop Entry]" > ~/.local/share/applications/$(APP_NAME).desktop
	@echo "Type=Application" >> ~/.local/share/applications/$(APP_NAME).desktop
	@echo "Name=$(APP_NAME)" >> ~/.local/share/applications/$(APP_NAME).desktop
	@echo "Comment=Jeu RPG terminal Dinotofu" >> ~/.local/share/applications/$(APP_NAME).desktop
	@echo "Exec=bash -lc 'cd $(CURDIR) && ./output/Dinotofu'" >> ~/.local/share/applications/$(APP_NAME).desktop
	@echo "Terminal=true" >> ~/.local/share/applications/$(APP_NAME).desktop
	@echo "Categories=Game;" >> ~/.local/share/applications/$(APP_NAME).desktop
	@chmod +x ~/.local/share/applications/$(APP_NAME).desktop
	@DESK_DIR=$$(command -v xdg-user-dir >/dev/null 2>&1 && xdg-user-dir DESKTOP 2>/dev/null || true); \
	for d in "$$DESK_DIR" "$$HOME/Desktop" "$$HOME/Bureau" "$$HOME/Escritorio" "$$HOME/Schreibtisch"; do \
		if [ -n "$$d" ] && [ -d "$$d" ]; then \
			cp ~/.local/share/applications/$(APP_NAME).desktop "$$d/$(APP_NAME).desktop"; \
			chmod +x "$$d/$(APP_NAME).desktop"; \
		fi; \
	done
	@echo "Lanceur installé : ~/.local/share/applications/$(APP_NAME).desktop"

desktop: install-desktop

remove-desktop:
	@rm -f ~/.local/share/applications/$(APP_NAME).desktop
	@DESK_DIR=$$(command -v xdg-user-dir >/dev/null 2>&1 && xdg-user-dir DESKTOP 2>/dev/null || true); \
	for d in "$$DESK_DIR" "$$HOME/Desktop" "$$HOME/Bureau" "$$HOME/Escritorio" "$$HOME/Schreibtisch"; do \
		if [ -n "$$d" ] && [ -d "$$d" ]; then \
			rm -f "$$d/$(APP_NAME).desktop"; \
		fi; \
	done
	@echo "Lanceur supprimé."



# =========================================================
# RELEASE PACKAGING
# PACKAGING DE RELEASE
# =========================================================

package-source: clean
	@chmod +x ./scripts/package_source_clean.sh
	@./scripts/package_source_clean.sh

package-linux-release:
	@chmod +x ./scripts/package_linux_release.sh
	@./scripts/package_linux_release.sh

package-windows-release:
	@chmod +x ./scripts/package_windows_release.sh
	@./scripts/package_windows_release.sh

bump-patch:
	@python3 ./scripts/bump_version.py patch

bump-minor:
	@python3 ./scripts/bump_version.py minor

bump-major:
	@python3 ./scripts/bump_version.py major

release-push:
	@chmod +x ./scripts/release_push.sh
	@./scripts/release_push.sh patch

release-trigger:
	@chmod +x ./scripts/trigger_release.sh
	@./scripts/trigger_release.sh

release-check: clean
	@chmod +x ./scripts/validate_release_tree.sh
	@./scripts/validate_release_tree.sh

pre-push:
	@chmod +x ./scripts/pre_push_check.sh
	@./scripts/pre_push_check.sh

gui: show-speed-hints $(GUI_TARGET)
	@echo ""
	@echo "Interface Qt6 compilée avec succès."
	@echo "Exécutable : $(GUI_TARGET)"
	@echo "Pour lancer : ./$(GUI_TARGET)"
	@echo ""

run-gui: gui all
	@echo "Lancement de DinotofuGUI..."
	@./$(GUI_TARGET) $(ARGS)

.PHONY: all dev opt release show-speed-hints test check run launch clean rebuild strip help install-desktop desktop remove-desktop package-source package-linux-release package-windows-release bump-patch bump-minor bump-major release-push release-trigger release-check pre-push gui run-gui
