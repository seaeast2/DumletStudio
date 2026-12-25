# Native toolchains are confined to the Studio player build.
STUDIO := $(abspath ../../..)
GAME := studio
ENGINE_BUILD := 1
NODES := 1
PHYSICS := 1
PARTICLES := 1
RENDERER := ../../renderer
SOURCES := studio.c ../player.c ../rig.c $(addprefix $(RENDERER)/,renderer.c software.c gles11.c scenery.c scenery_cpu.c scenery_gl.c)
include ../project.mk
PC_AUDIO = -l:libsndfile.so.1
ARM_AUDIO = "$$SYSROOT/usr/lib/libvorbisidec.a" -ldl
PLAYER_FLAGS += -I$(VM)/dvm -DSTUDIO_SHARED -DDVM_LARGE_BLOCK_SIZE=256 -DDVM_FAST_MOV
ifneq ($(GAME_DIR),)
PLAYER_FLAGS += -DSTUDIO_GAME_MODULE -I$(abspath $(GAME_DIR))
endif
arm build/studio-metrics.gpe build/studio-proof.gpe: private PLAYER_FLAGS += -O3 -fomit-frame-pointer
ENGINE_HEADERS := Makefile $(wildcard *.inc ../*.h $(RENDERER)/*.h) $(if $(GAME_DIR),$(wildcard $(GAME_DIR)/*.inc))
build/studio: $(ENGINE_HEADERS)
.PHONY: players
players: build/studio arm
	mkdir -p $(STUDIO)/build/players
	cp build/studio build/studio.gpe build/arm.txt $(STUDIO)/build/players/
players: $(STUDIO)/build/players/lod-probe
$(STUDIO)/build/players/lod-probe: ../lod_probe.c ../iso.c ../rig.c ../rig.h ../iso.h
	mkdir -p $(@D)
	gcc -O3 $(filter %.c,$^) -lm -o $@

# Separate instrumented binaries so a later release build cannot inherit profiling.
.PHONY: metrics proof
proof: build/studio-proof build/studio-proof.gpe
PROOF := $(STUDIO)/tests/renderer-proof.c
build/studio-proof build/studio-proof.gpe: EXTRA := $(PROOF) -Wl,--wrap=glDrawElements,--wrap=glEnable,--wrap=glDisable,--wrap=iso_perspective,--wrap=iso_draw,--wrap=iso_gl_present,--wrap=iso_gl_clear
build/studio-proof build/studio-proof.gpe: $(PROOF)
metrics: build/studio-metrics build/studio-metrics.gpe
build/studio-metrics build/studio-proof: $(PLAYER_DEPS) $(ENGINE_HEADERS) build/nodes-pc.o
	mkdir -p build
	gcc -m32 $(PLAYER_FLAGS) -DSTUDIO_METRICS -I$(STUDIO)/build/pc32/include/SDL -I/usr/include/SDL $(PLAYER_SRC) $(PC_NODES) $(PC_AUDIO) $(EXTRA) -l:libSDL-1.2.so.0 -lGLESv1_CM -lEGL -lm -o $@
build/studio-metrics.gpe build/studio-proof.gpe: $(PLAYER_DEPS) $(ENGINE_HEADERS) build/nodes-arm.o
	mkdir -p build
	bash -ec 'source "$(STUDIO)/env.sh"; "$$CC" --sysroot="$$SYSROOT" -fsigned-char -mcpu=arm926ej-s -msoft-float -D_CAANOO_ -DSTUDIO_METRICS $(PLAYER_FLAGS) -I"$$SYSROOT/usr/include/SDL" $(PLAYER_SRC) $(ARM_NODES) $(ARM_AUDIO) $(EXTRA) -lrt -L"$$SYSROOT/usr/lib" -Wl,-rpath-link,"$$SYSROOT/usr/lib:$$SYSROOT/lib:$$GPH_SDK/lib/target" -lSDL -lopengles_lite -lglport -lstdc++ -lm -s -o $@'
	bash $(STUDIO)/verify.sh $@ >$@.txt
