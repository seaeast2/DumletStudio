# Include from a project root after setting STUDIO, GAME and SCRIPT. SOURCES overrides the built-in player.
SOURCES ?= $(STUDIO)/runtime/iso/player.c
VM := $(STUDIO)/vendor/dumlet
include $(VM)/vm.mk
PLAYER_SRC := $(SOURCES) $(STUDIO)/runtime/iso/iso.c $(STUDIO)/runtime/iso/gles.c $(DVM_SRC)
PLAYER_DEPS := $(PLAYER_SRC) $(STUDIO)/runtime/iso/iso.h $(STUDIO)/runtime/iso/gles.h $(wildcard $(VM)/dvm/include/*.h $(VM)/dvm/*.inc *.h) Makefile $(STUDIO)/runtime/iso/project.mk
PLAYER_FLAGS := $(DVM_FLAGS) -I$(STUDIO)/runtime/iso -O2 -fwrapv
.PHONY: pc arm run
pc: build/$(GAME) build/game.vm
build/game.vm: $(SCRIPT) $(VM)/out/dumletc
	mkdir -p build
	$(VM)/out/dumletc --verify-ir -o $@ $<
$(VM)/out/dumletc:
	$(MAKE) -C $(VM) out/dumletc
run: pc
	env SDL_RENDER_DRIVER=software SDL_FRAMEBUFFER_ACCELERATION=0 SDL12COMPAT_OPENGL_SCALING=0 $(PREVIEW) ./build/$(GAME)
ifeq ($(strip $(ENGINE_BUILD)),)
arm: build/game.vm
endif
ifeq ($(SOURCES),$(STUDIO)/runtime/iso/player.c)
PLAYERS := $(STUDIO)/build/players
arm: build/$(GAME).gpe
$(PLAYERS)/studio $(PLAYERS)/studio.gpe &:
	$(MAKE) -C $(STUDIO)/runtime/iso/studio players
build/$(GAME): $(PLAYERS)/studio Makefile
	mkdir -p build
	cp $< $@
build/$(GAME).gpe: $(PLAYERS)/studio.gpe Makefile
	mkdir -p build
	cp $< $@
	cp $(PLAYERS)/arm.txt build/
else
build/$(GAME): $(PLAYER_DEPS)
	mkdir -p build
	gcc -m32 $(PLAYER_FLAGS) -I$(STUDIO)/build/pc32/include/SDL -I/usr/include/SDL $(PLAYER_SRC) $(PC_NODES) -l:libSDL-1.2.so.0 -lGLESv1_CM -lEGL -lm -o $@
arm:
	bash -ec 'source "$(STUDIO)/env.sh"; "$$CC" --sysroot="$$SYSROOT" -fsigned-char -mcpu=arm926ej-s -msoft-float -D_CAANOO_ $(PLAYER_FLAGS) -I"$$SYSROOT/usr/include/SDL" $(PLAYER_SRC) $(ARM_NODES) $(if $(strip $(NODES)),-lrt) -L"$$SYSROOT/usr/lib" -Wl,-rpath-link,"$$SYSROOT/usr/lib:$$SYSROOT/lib:$$GPH_SDK/lib/target" -lSDL -lopengles_lite -lglport -lstdc++ -lm -s -o build/$(GAME).gpe'
	bash $(STUDIO)/verify.sh build/$(GAME).gpe > build/arm.txt

endif

MESA32 := $(abspath $(STUDIO))/build/mesa22/usr/lib/i386-linux-gnu
ifneq ($(wildcard $(MESA32)/dri/swrast_dri.so),)
PREVIEW := env LD_LIBRARY_PATH=$(MESA32) LIBGL_DRIVERS_PATH=$(MESA32)/dri EGL_PLATFORM=surfaceless
endif

.PHONY: editor editor-check
editor editor-check:
ifeq ($(strip $(NODES)),)
	$(MAKE) -C "$(STUDIO)" godot-extension
	mkdir -p addons/dumlet addons/studio_iso
	cp $(STUDIO)/godot/addons/dumlet/dumlet.gdextension $(STUDIO)/godot/addons/dumlet/libdumlet.so addons/dumlet/
	cp $(STUDIO)/runtime/iso/editor/* addons/studio_iso/
endif
	bash -ec 'project="$$PWD"; cd "$(STUDIO)"; source scripts/godot-env.sh; export STUDIO="$$PWD"; if test "$@" = editor-check; then "$$bin" --headless --path "$$project" --import; else exec "$$bin" --editor --path "$$project"; fi'

# Optional editable Godot layouts for projects with a native model bank.
ifneq ($(strip $(BANK)),)
GODOT_TOOL = bash -ec 'project="$$PWD"; cd "$(STUDIO)"; source scripts/godot-env.sh; "$$bin" --headless --path "$$project" --script "$$PWD/runtime/iso/scene.gd" -- "$$@"' studio
models/m0.res: $(BANK) $(STUDIO)/runtime/iso/scene.gd
	$(GODOT_TOOL) meshes res://$(BANK)
build/layout.bin: $(LAYOUT) models/m0.res $(STUDIO)/runtime/iso/scene.gd
	mkdir -p build
	$(GODOT_TOOL) export res://$(LAYOUT) res://build/layout.tmp
	mv build/layout.tmp $@
editor editor-check: models/m0.res
pc arm: build/layout.bin
endif

ifneq ($(strip $(LEVELS)),)
.PHONY: levels-check level-run
build/$(GAME): $(STUDIO)/runtime/iso/levels.h $(STUDIO)/runtime/iso/light.h
pc arm editor editor-check: levels-check
levels-check:
	mkdir -p addons/studio_iso build
	cp $(STUDIO)/runtime/iso/editor/* addons/studio_iso/
	bash -ec 'project="$$PWD"; cd "$(STUDIO)"; source scripts/godot-env.sh; "$$bin" --headless --path "$$project" --script "$$PWD/runtime/iso/level_export.gd" -- res://$(LEVELS) res://build/levels.tmp $(STAGE_COUNT) $(LEVEL_MODELS)'
ifneq ($(strip $(NODES)),)
	python3 $(STUDIO)/runtime/iso/nodes.py $(VM)/out/dumletc build/levels.tmp build/nodes.bin
endif
	mv build/levels.tmp build/levels.bin
level-run: pc
	env SDL_RENDER_DRIVER=software SDL_FRAMEBUFFER_ACCELERATION=0 SDL12COMPAT_OPENGL_SCALING=0 $(PREVIEW) ./build/$(GAME) --stage $(STAGE)
endif

ifneq ($(strip $(RIG)),)
RIG_SRC := $(STUDIO)/runtime/iso/rig.c
PLAYER_SRC += $(RIG_SRC)
PLAYER_DEPS += $(RIG_SRC) $(STUDIO)/runtime/iso/rig.h
build/$(GAME): $(RIG_SRC) $(STUDIO)/runtime/iso/rig.h
pc arm: build/rig.bin
build/rig.bin: $(RIG) $(BANK) $(STUDIO)/runtime/iso/rig_export.gd
	mkdir -p build
	bash -ec 'project="$$PWD"; cd "$(STUDIO)"; source scripts/godot-env.sh; "$$bin" --headless --path "$$project" --script "$$PWD/runtime/iso/rig_export.gd" -- res://$(RIG) res://$(BANK) res://build/rig.tmp'
	mv build/rig.tmp $@
endif

ifneq ($(strip $(PHYSICS)),)
PHYS_SRC := $(STUDIO)/runtime/iso/physics.c
PLAYER_SRC += $(PHYS_SRC)
PLAYER_DEPS += $(PHYS_SRC) $(STUDIO)/runtime/iso/physics.h
build/$(GAME): $(PHYS_SRC) $(STUDIO)/runtime/iso/physics.h
endif

ifneq ($(strip $(PARTICLES)),)
FX_SRC := $(STUDIO)/runtime/iso/fx.c
PLAYER_SRC += $(FX_SRC)
PLAYER_DEPS += $(FX_SRC) $(STUDIO)/runtime/iso/fx.h
build/$(GAME): $(FX_SRC) $(STUDIO)/runtime/iso/fx.h
endif

.PHONY: light-preview
light-preview: export WICK_LIGHT_PREVIEW=1
light-preview: level-run

ifneq ($(strip $(LOD)),)
LOD_DIR := $(STUDIO)/runtime/iso
LOD_TOOLS := $(addprefix $(LOD_DIR)/,lod_probe.c iso.c rig.c)
build/lod-probe: $(LOD_TOOLS) $(LOD_DIR)/iso.h $(LOD_DIR)/rig.h
	mkdir -p build
	gcc -O3 $(LOD_TOOLS) -o $@
build/lod.bin: $(BANK) $(if $(RIG),build/rig.bin) build/lod-probe $(LOD_DIR)/lod.py
	python3 $(LOD_DIR)/lod.py $(BANK) $@ $(if $(RIG),--rig build/rig.bin) --probe build/lod-probe
pc arm editor editor-check: build/lod.bin
build/$(GAME): $(LOD_DIR)/lod.h
PLAYER_DEPS += $(LOD_DIR)/lod.h
.PHONY: lod-glb
lod-glb: build/lod-probe
	test -f "$(GLB)"
	bash -ec 'project="$$PWD"; cd "$(STUDIO)"; source scripts/godot-env.sh; "$$bin" --headless --path "$$project" --script "$$PWD/runtime/iso/lod_glb.gd" -- "$$1" "$$project/build/import.mesh"' studio "$(abspath $(GLB))"
	python3 $(LOD_DIR)/lod.py build/import.mesh build/import.lod --probe build/lod-probe
	bash -ec 'project="$$PWD"; cd "$(STUDIO)"; source scripts/godot-env.sh; "$$bin" --headless --path "$$project" --script "$$PWD/runtime/iso/lod_compare.gd"'
endif

ifneq ($(strip $(NODES)),)
include $(STUDIO)/runtime/iso/nodes.mk
endif
