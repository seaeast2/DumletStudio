VM := vendor/dumlet
ifeq ($(wildcard $(VM)/vm.mk),)
$(error Dumlet submodule missing. Run git submodule update --init --recursive)
endif
include $(VM)/vm.mk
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
export: samples
	bash scripts/export.sh
.PHONY: sanitize
sanitize: samples
	gcc $(DVM_FLAGS) -g -O1 -DOFFLINE -fsanitize=address,undefined -fno-sanitize-recover=all $(SRC) -lm -o build/cloud/sanitized
	@set -e; for scene in dawn flight moonwake starcatch; do \
	  folder=build/cloud/offline-$$scene; cp build/cloud/sanitized $$folder/; \
	  ASAN_OPTIONS=detect_leaks=0 $$folder/sanitized 180 sanitized.ppm; \
	done
