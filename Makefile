VM := vendor/dumlet
ifeq ($(wildcard $(VM)/vm.mk),)
$(error Dumlet submodule missing. Run git submodule update --init --recursive)
endif
include $(VM)/vm.mk
include $(VM)/embed/build.mk
SRC := runtime/player.c runtime/render.c $(DVM_SRC)
HEADERS := runtime/render.h $(wildcard $(VM)/dvm/include/*.h $(VM)/dvm/*.inc $(VM)/dvm/*.h $(VM)/dvm_ffi/include/*.h)
COMMON := $(DVM_FLAGS) -Os
.PHONY: samples tools check export arm pc32
samples: tools build/cloud/offline
	bash scripts/package.sh offline
tools:
	$(MAKE) -C $(VM) out/dumletc out/dvm
build/cloud/offline: $(SRC) $(HEADERS) Makefile $(VM)/vm.mk
	mkdir -p $(@D)
	gcc $(COMMON) -DOFFLINE $(SRC) -lm -o $@
build/cloud/pc32: $(SRC) $(HEADERS) Makefile $(VM)/vm.mk
	mkdir -p $(@D)
	gcc -m32 -msse2 -mfpmath=sse $(COMMON) -Ibuild/pc32/include/SDL -I/usr/include/SDL $(SRC) -l:libSDL-1.2.so.0 -lm -o $@
pc32: tools build/cloud/pc32
	bash scripts/package.sh pc32
build/cloud/arm: $(SRC) $(HEADERS) Makefile $(VM)/vm.mk
	mkdir -p $(@D)
	$(CC) --sysroot="$(SYSROOT)" -fsigned-char -mcpu=arm926ej-s -msoft-float -D_CAANOO_ $(COMMON) -I"$(SYSROOT)/usr/include/SDL" $(SRC) -L"$(SYSROOT)/usr/lib" -Wl,-rpath-link,"$(SYSROOT)/usr/lib:$(SYSROOT)/lib:$(GPH_SDK)/lib/target" -lSDL -lm -s -o $@
arm: tools
	bash -ec 'source env.sh; $(MAKE) build/cloud/arm; bash verify.sh build/cloud/arm > build/cloud/arm.txt; bash scripts/package.sh arm'
check: samples
	bash scripts/test.sh
export: samples godot-extension
	bash scripts/export.sh
.PHONY: sanitize
sanitize: samples
	gcc $(DVM_FLAGS) -g -O1 -DOFFLINE -fsanitize=address,undefined -fno-sanitize-recover=all $(SRC) -lm -o build/cloud/sanitized
	@set -e; for scene in dawn flight moonwake starcatch; do \
	  folder=build/cloud/offline-$$scene; cp build/cloud/sanitized $$folder/; \
	  ASAN_OPTIONS=detect_leaks=0 $$folder/sanitized 180 sanitized.ppm; \
	done

GCPP := build/godot-cpp-godot-4.4.1-stable
EXT := godot/addons/dumlet/libdumlet.so
.PHONY: godot-extension test-dumlet-godot
godot-extension: tools build/cloud/offline $(EXT)
	@bash scripts/scan-godot.sh
$(GCPP)/bindings.a: extensions/dumlet/profile.json
	mkdir -p build
	@if [ ! -s build/gcpp.tar.gz ]; then \
	  [ "$$CAANOO_OFFLINE" != 1 ] || { echo "Missing build/gcpp.tar.gz" >&2; exit 1; }; \
	  curl --retry 2 -fLsS https://codeload.github.com/godotengine/godot-cpp/tar.gz/refs/tags/godot-4.4.1-stable -o build/gcpp.tar.gz.part && mv build/gcpp.tar.gz.part build/gcpp.tar.gz; \
	fi
	echo '7fccd0ec9299dced91c2772c58b84d35d5b1e544fd7a2bcfd2b0bb02e407aa0c  build/gcpp.tar.gz' | sha256sum -c -
	tar xf build/gcpp.tar.gz -C build
	cd $(GCPP) && python3 build_profile.py ../../$< gdextension/extension_api.json small.json && python3 -c 'import binding_generator as b;b.generate_bindings("small.json",False)'
	cd $(GCPP) && find src gen/src -name '*.cpp' | xargs -P4 -n1 bash -c 'g++ -fPIC -std=c++17 -Iinclude -Igen/include -Igdextension -c "$$0" -o "$$0.o"'
	cd $(GCPP) && ar rcs bindings.a $$(find src gen/src -name '*.cpp.o')
EMBED_OBJ := $(patsubst $(VM)/%.c,build/embed/%.o,$(EMBED_SRC))
build/embed/%.o: $(VM)/%.c $(EMBED_HEADERS) $(VM)/embed/build.mk
	@mkdir -p $(@D)
	$(CC) $(EMBED_FLAGS) -O2 -c $< -o $@
$(EXT): extensions/dumlet/extension.cpp $(wildcard extensions/dumlet/*.h) $(EMBED_OBJ) $(GCPP)/bindings.a
	g++ -std=c++17 -fPIC -O2 -shared -I$(VM)/embed -I$(GCPP)/include -I$(GCPP)/gen/include -I$(GCPP)/gdextension $(filter %.cpp %.o %.a,$^) -Wl,-z,defs -o $@.tmp
	mv $@.tmp $@
test-dumlet-godot: godot-extension samples
	bash tests/dumlet-godot.sh

.PHONY: bench-dumlet-godot test-dvm-embed
bench-dumlet-godot: godot-extension
	bash -ec 'source scripts/godot-env.sh; python3 tests/bench_dumlet.py "$$bin"'
test-dvm-embed:
	$(MAKE) -C $(VM) -f embed/test.mk test

.PHONY: test-dumlet-editor
test-dumlet-editor: godot-extension
	bash tests/dumlet-editor.sh

.PHONY: installer test-installer
installer:
	bash scripts/make-installer.sh
test-installer:
	bash tests/installer.sh

.PHONY: link link-sd test-link
build/link/sodium/lib/libsodium.a: scripts/build-link-sodium.sh
	bash scripts/build-link-sodium.sh
build/link/DumletLink.gpe: runtime/link/link.c runtime/link/apps.inc runtime/link/debug.inc runtime/link/files.inc build/link/sodium/lib/libsodium.a
	bash -ec 'source env.sh; "$$CC" --sysroot="$$SYSROOT" -std=gnu99 -mcpu=arm926ej-s -msoft-float -Os -Wall -Wextra -fsigned-char -Ibuild/link/sodium/include -I"$$SYSROOT/usr/include/SDL" $< build/link/sodium/lib/libsodium.a "$$SYSROOT/usr/lib/libSDL_gfx.a" -Wl,--gc-sections,-rpath-link,"$$SYSROOT/usr/lib:$$SYSROOT/lib" -lSDL -lm -lpthread -s -o $@'
	bash verify.sh $@ >build/link/arm.txt
link: build/link/DumletLink.gpe
link-sd: link
	bash -ec 'source env.sh; python3 scripts/link-sd.py'
test-link: link
	python3 tests/link.py

.PHONY: install-link test-link-windows
install-link test-link-windows: link-sd
	powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "$$(wslpath -w "$(CURDIR)/scripts/install-link.ps1")" -Archive "$$(wslpath -w "$(CURDIR)/build/link/private/DumletLink-SD.zip")" $(if $(filter test-link-windows,$@),-SelfTest,-Drive "$(DRIVE)" $(if $(filter 1,$(CREATE_GAME)),-CreateGame))

.PHONY: test-arm-vm-alignment
test-arm-vm-alignment:
	bash tests/arm-vm-alignment.sh $(DVM_FLAGS)

.PHONY: studio-players new-3d test-studio-player
studio-players: godot-extension tools
	$(MAKE) -C runtime/iso/studio players
new-3d:
	python3 scripts/studio3d.py new "$(PROJECT)"
test-studio-player:
	python3 tests/studio-player.py

.PHONY: studio-content-kit
studio-content-kit:
	python3 scripts/studio3d-kit.py

.PHONY: test-mesh-limits
test-mesh-limits:
	mkdir -p build
	gcc -m32 -O2 -Wall -Iruntime/iso tests/mesh-limits.c runtime/iso/iso.c runtime/iso/gles.c -lGLESv1_CM -lEGL -o build/mesh-limits
	EGL_PLATFORM=surfaceless $(if $(wildcard build/mesa22/usr/lib/i386-linux-gnu/dri/swrast_dri.so),LD_LIBRARY_PATH=$(CURDIR)/build/mesa22/usr/lib/i386-linux-gnu LIBGL_DRIVERS_PATH=$(CURDIR)/build/mesa22/usr/lib/i386-linux-gnu/dri) ./build/mesh-limits

.PHONY: link-probe
link-probe: build/link/gles-probe.gpe
build/link/gles-probe.gpe: examples/gles-probe/main.c
	mkdir -p build/link
	bash -ec 'source env.sh; "$$CC" --sysroot="$$SYSROOT" -std=gnu99 -mcpu=arm926ej-s -msoft-float -Os -Wall -Wextra -fsigned-char $< -L"$$SYSROOT/usr/lib" -Wl,-rpath-link,"$$SYSROOT/usr/lib:$$SYSROOT/lib" -lopengles_lite -lglport -lstdc++ -lrt -lm -s -o $@'

.PHONY: update-link
update-link: link link-probe
	powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "$$(wslpath -w "$(CURDIR)/scripts/update-link.ps1")" -Drive "$(DRIVE)" -Build "$$(wslpath -w "$(CURDIR)/build/link")" -Key "$$(wslpath -w "$$HOME/.config/dumlet-studio/link.key")" $(if $(filter 1,$(PROBE)),-Probe)

.PHONY: test-renderer test-materials
test-renderer:
	mkdir -p build
	gcc -m32 -O2 -Wall -Wextra -Iruntime/renderer tests/renderer.c runtime/renderer/*.c runtime/iso/iso.c runtime/iso/fx.c runtime/iso/gles.c -lGLESv1_CM -lEGL -lm -o build/test-renderer
	EGL_PLATFORM=surfaceless $(if $(wildcard build/mesa22/usr/lib/i386-linux-gnu/dri/swrast_dri.so),LD_LIBRARY_PATH=$(CURDIR)/build/mesa22/usr/lib/i386-linux-gnu LIBGL_DRIVERS_PATH=$(CURDIR)/build/mesa22/usr/lib/i386-linux-gnu/dri) ./build/test-renderer
test-materials:
	bash -ec 'source scripts/godot-env.sh; GODOT="$$bin" python3 tests/materials.py'
