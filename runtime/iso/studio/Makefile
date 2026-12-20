# Native toolchains are confined to the Studio player build.
STUDIO := $(abspath ../../..)
GAME := studio
ENGINE_BUILD := 1
NODES := 1
PHYSICS := 1
PARTICLES := 1
SOURCES := studio.c ../player.c ../rig.c
include ../project.mk
PLAYER_FLAGS += -I$(VM)/dvm -DSTUDIO_SHARED -DDVM_LARGE_BLOCK_SIZE=256 -DDVM_FAST_MOV
ENGINE_HEADERS := $(wildcard *.inc ../*.h)
build/studio: $(ENGINE_HEADERS)
.PHONY: players
players: build/studio arm
	mkdir -p $(STUDIO)/build/players
	cp build/studio build/studio.gpe build/arm.txt $(STUDIO)/build/players/
players: $(STUDIO)/build/players/lod-probe
$(STUDIO)/build/players/lod-probe: ../lod_probe.c ../iso.c ../rig.c ../rig.h ../iso.h
	mkdir -p $(@D)
	gcc -O3 $(filter %.c,$^) -o $@
