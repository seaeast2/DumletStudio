STUDIO := ../..
GAME := cube
SCRIPT := spin.dum
SOURCES := cube.c
include $(STUDIO)/runtime/iso/project.mk

.PHONY: test package
test: pc
	$(PREVIEW) ./build/cube --test
package: arm
	mkdir -p build/sd/game/cube
	cp build/cube.gpe build/game.vm build/sd/game/cube/
	cd build/sd && python3 -m zipfile -c ../cube.zip game
