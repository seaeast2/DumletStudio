# A content build consumes the prebuilt Studio tools and players.
STUDIO ?= $(HOME)/works/caanoo
export STUDIO
STUDIO3D := python3 "$(STUDIO)/scripts/studio3d.py"
MESA32 := $(abspath $(STUDIO))/build/mesa22/usr/lib/i386-linux-gnu
ifneq ($(wildcard $(MESA32)/dri/swrast_dri.so),)
PREVIEW := env LD_LIBRARY_PATH=$(MESA32) LIBGL_DRIVERS_PATH=$(MESA32)/dri EGL_PLATFORM=surfaceless
endif
.PHONY: pc arm run package editor editor-check levels-check level-run level-debug light-preview
pc levels-check:
	$(STUDIO3D) pc
arm package:
	$(STUDIO3D) package
run: pc
	$(PREVIEW) ./build/$(GAME)
level-run: pc
	$(PREVIEW) ./build/$(GAME) --stage "$(STAGE)"
level-debug: export STUDIO_COLLIDERS=1
level-debug: level-run
light-preview: export STUDIO_LIGHT_PREVIEW=1
light-preview: level-run
editor editor-check: pc
	bash -ec 'project="$$PWD"; cd "$(STUDIO)"; source scripts/godot-env.sh; if test "$@" = editor-check; then exec "$$bin" --headless --path "$$project" --import; else exec "$$bin" --editor --path "$$project"; fi'

include $(STUDIO)/runtime/iso/material.mk
