STUDIO := ../..
GAME := cube
SCRIPT := spin.dum
include $(STUDIO)/runtime/iso/project.mk

.PHONY: test package
test: pc
	$(PREVIEW) DUMLET_CAPTURE=6 ./build/cube --frames 48
	python3 verify.py
package: arm
	mkdir -p build/sd/game/cube
	cp build/cube.gpe build/game.vm build/sd/game/cube/
	cd build/sd && python3 -m zipfile -c ../cube.zip game
