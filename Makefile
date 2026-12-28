# LiteWorks — app externe NumWorks (.nwa) + simulateur PC (SDL2)
#
#   make             -> output/device/liteworks.nwa   (calculatrice)
#   make run         -> installe l'app (+ thèmes) sur la calculatrice branchée en USB
#                       ATTENTION : remplace les autres apps externes installées
#   make themes      -> output/themes.bin (thèmes perso et fonds d'écran)
#   make sim         -> output/sim/liteworks          (simulateur PC)
#   make run-sim     -> lance le simulateur
#   make clean
#
# À lancer depuis WSL Ubuntu (voir scripts/setup-wsl.sh).

Q ?= @
# nwlink 1.0.0 : les versions 0.0.x plantent avec Node 22.
NWLINK = npx --yes -- nwlink@1.0.0
LINK_GC = 1
LTO = 1
# Release obfusqué (make release) : strip des symboles locaux/debug du .nwa.
# Les symboles exigés par nwlink sont conservés (-K), les imports eadk_*
# (symboles indéfinis) ne sont jamais strippés. À VÉRIFIER avec `make verify-nwa`.
OBFUSCATE ?= 0

SRC = $(addprefix src/,\
  main.cpp \
  core/battery.cpp \
  core/canvas.cpp \
  core/clock.cpp \
  core/font.cpp \
  core/home_layout.cpp \
  core/input.cpp \
  core/library.cpp \
  core/package.cpp \
  core/persistence.cpp \
  core/record_store.cpp \
  core/renderer.cpp \
  core/theme.cpp \
  core/timers.cpp \
  core/wallpaper.cpp \
  script/compiler.cpp \
  script/console_builtins.cpp \
  script/console_help.cpp \
  script/display_list.cpp \
  script/repl.cpp \
  script/vm.cpp \
  ui/backdrop.cpp \
  ui/chess_pieces.cpp \
  ui/clock_face.cpp \
  ui/first_run.cpp \
  ui/folder_app.cpp \
  ui/home_organizer.cpp \
  ui/launcher.cpp \
  ui/math_editor.cpp \
  ui/screensaver.cpp \
  ui/settings_list.cpp \
  ui/shell.cpp \
  ui/time_editor.cpp \
  apps/about_app.cpp \
  apps/app_arena.cpp \
  apps/arena_app.cpp \
  apps/chess_app.cpp \
  apps/connect4_app.cpp \
  apps/g2048_app.cpp \
  apps/mines_app.cpp \
  games/chess.cpp \
  apps/clock_app.cpp \
  apps/exit_app.cpp \
  apps/maths_app.cpp \
  apps/maths_console.cpp \
  apps/plugin_app.cpp \
  apps/python_app.cpp \
  apps/notes_app.cpp \
  apps/flashcards_app.cpp \
  apps/converter_app.cpp \
  apps/settings_app.cpp \
  apps/snake_app.cpp \
  apps/themes_app.cpp \
  apps/utility_apps.cpp \
  apps/maths_phase3_ui.cpp \
  apps/maths_phase4_ui.cpp \
)
# Moteur de l'app Maths (calcul pas à pas, src/math/).
SRC += $(sort $(wildcard src/math/*.cpp))
# Tuile Mini-jeux (src/apps/minigames/).
SRC += $(sort $(wildcard src/apps/minigames/*.cpp))

# Thèmes perso et fonds d'écran : themes/<dossier>/theme.ini (+ image),
# empaquetés dans output/themes.bin, installé comme données externes de l'app.
THEMES_BIN = output/themes.bin
THEME_FILES = $(wildcard themes/*/*)

COMMON_FLAGS = -std=c++17 -Isrc -Wall -Wextra -MMD -MP
COMMON_FLAGS += -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-math-errno

# ---------------------------------------------------------------- calculatrice

DEVICE_DIR = output/device
DEVICE_CC = arm-none-eabi-gcc
DEVICE_CXX = arm-none-eabi-g++
DEVICE_STRIP = arm-none-eabi-strip
DEVICE_OBJ = $(addprefix $(DEVICE_DIR)/,$(patsubst %.cpp,%.o,$(SRC) src/platform/platform_eadk.cpp))

# nwlink n'est interrogé qu'une fois, et seulement pour la cible calculatrice.
EADK_CFLAGS = $(eval EADK_CFLAGS := $$(shell $(NWLINK) eadk-cflags-device))$(EADK_CFLAGS)
EADK_LDFLAGS = $(eval EADK_LDFLAGS := $$(shell $(NWLINK) eadk-ldflags-device))$(EADK_LDFLAGS)

DEVICE_FLAGS = $(COMMON_FLAGS) -Os $(EADK_CFLAGS)
DEVICE_LDFLAGS = $(EADK_LDFLAGS) --specs=nano.specs

# Obfuscation : retire l'empreinte du toolchain (.comment) à la compilation.
ifeq ($(OBFUSCATE),1)
DEVICE_FLAGS += -fno-ident
endif

ifeq ($(LINK_GC),1)
DEVICE_FLAGS += -fdata-sections -ffunction-sections
DEVICE_LDFLAGS += -Wl,-e,main -Wl,-u,eadk_app_name -Wl,-u,eadk_app_icon -Wl,-u,eadk_api_level
DEVICE_LDFLAGS += -Wl,--gc-sections
endif

ifeq ($(LTO),1)
DEVICE_FLAGS += -flto -fno-fat-lto-objects -fwhole-program -fvisibility=internal
DEVICE_LDFLAGS += -flinker-output=nolto-rel
endif

.PHONY: build
build: $(DEVICE_DIR)/liteworks.nwa

.PHONY: run
run: $(DEVICE_DIR)/liteworks.nwa $(THEMES_BIN)
	@echo "INSTALL $< (+ $(THEMES_BIN))"
	$(Q) $(NWLINK) install-nwa --external-data $(THEMES_BIN) $<

.PHONY: themes
themes: $(THEMES_BIN)

$(THEMES_BIN): scripts/pack-themes.js web/js/lib/lwpk.js web/js/lib/image565.js $(THEME_FILES)
	@echo "THEMES  $@"
	@mkdir -p $(@D)
	$(Q) node scripts/pack-themes.js themes $@

$(DEVICE_DIR)/liteworks.nwa: $(DEVICE_OBJ) $(DEVICE_DIR)/icon.o
	@echo "LD      $@"
	$(Q) $(DEVICE_CC) $(DEVICE_FLAGS) $(DEVICE_LDFLAGS) $^ -o $@
ifeq ($(OBFUSCATE),1)
	@echo "OBFUSC  $@"
	$(Q) NM=arm-none-eabi-nm OBJCOPY=arm-none-eabi-objcopy STRIP=$(DEVICE_STRIP) \
	  bash scripts/obfuscate-nwa.sh $@
endif

# Release obfusqué : relink + strip du .nwa (sans recompiler tous les objets).
.PHONY: release
release: themes
	$(Q) rm -f $(DEVICE_DIR)/liteworks.nwa
	$(Q) $(MAKE) OBFUSCATE=1 $(DEVICE_DIR)/liteworks.nwa
	@echo "RELEASE $(DEVICE_DIR)/liteworks.nwa (obfusqué)"

# Vérifie que le .nwa strippé linke toujours contre les symboles du firmware
# (édition de liens à blanc par nwlink, sans rien installer).
.PHONY: verify-nwa
verify-nwa: $(DEVICE_DIR)/liteworks.nwa $(THEMES_BIN)
	@echo "VERIFY  $<"
	$(Q) $(NWLINK) nwa-elf --external-data $(THEMES_BIN) $< $(DEVICE_DIR)/verify.elf
	@echo "OK : le .nwa linke contre le firmware."

$(DEVICE_DIR)/%.o: %.cpp
	@echo "CXX     $<"
	@mkdir -p $(@D)
	$(Q) $(DEVICE_CXX) $(DEVICE_FLAGS) -c $< -o $@

$(DEVICE_DIR)/icon.o: assets/icon.png
	@echo "ICON    $<"
	@mkdir -p $(@D)
	$(Q) $(NWLINK) png-icon-o $< $@

# ---------------------------------------------------------------- simulateur

SIM_DIR = output/sim
SIM_CXX ?= g++
SIM_OBJ = $(addprefix $(SIM_DIR)/,$(patsubst %.cpp,%.o,$(SRC) src/platform/platform_sdl.cpp))
SDL_CFLAGS = $(eval SDL_CFLAGS := $$(shell sdl2-config --cflags))$(SDL_CFLAGS)
SDL_LIBS = $(eval SDL_LIBS := $$(shell sdl2-config --libs))$(SDL_LIBS)
SIM_FLAGS = $(COMMON_FLAGS) -O2 -g

.PHONY: sim
sim: $(SIM_DIR)/liteworks $(THEMES_BIN)

.PHONY: run-sim
run-sim: $(SIM_DIR)/liteworks $(THEMES_BIN)
	$(Q) ./$<

$(SIM_DIR)/liteworks: $(SIM_OBJ)
	@echo "LD      $@"
	$(Q) $(SIM_CXX) $^ -o $@ $(SDL_LIBS)

$(SIM_DIR)/%.o: %.cpp
	@echo "CXX     $<"
	@mkdir -p $(@D)
	$(Q) $(SIM_CXX) $(SIM_FLAGS) $(SDL_CFLAGS) -c $< -o $@

-include $(SIM_OBJ:.o=.d) $(DEVICE_OBJ:.o=.d)

# ----------------------------------------------------------------

.PHONY: clean
clean:
	@echo "CLEAN"
	$(Q) rm -rf output

# ---------------------------------------------------------------- site web

# Bibliothèque LiteWorks (web/) : prépare web/dist/ (app, catalogue, aperçus).
# Puis, côté Windows : node scripts/serve-web.js -> http://localhost:8080
.PHONY: web
web: $(DEVICE_DIR)/liteworks.nwa
	@echo "WEB     web/dist"
	$(Q) node scripts/build-web.js
