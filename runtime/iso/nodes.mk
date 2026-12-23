# A second, symbol-local VM build keeps the campaign's active FFI and
# registers intact while its host runs suspended scene classes.
include $(VM)/embed/build.mk
NODE_DIR := $(STUDIO)/runtime/iso
NODE_API := program_load program_release instance_create instance_destroy resume output steps last_error
NODE_LOCAL := $(addprefix --keep-global-symbol=dvm_,$(NODE_API))
# GPH GCC 4.2 emits COMMON for tentative globals by default. objcopy cannot
# localize those, so g_vm and the FFI tables would alias the campaign VM.
NODE_CC = $(EMBED_FLAGS) -fno-common -O2 -nostdlib -r $(EMBED_SRC)
build/nodes-pc.o: $(EMBED_SRC) $(EMBED_HEADERS) $(NODE_DIR)/nodes.mk
	mkdir -p build
	gcc -m32 $(NODE_CC) -o $@.tmp
	objcopy -w --keep-global-symbol='__x86.get_pc_thunk.*' $(NODE_LOCAL) $@.tmp $@
	@if nm -g --defined-only $@ | grep -Eq ' [CBDSG] '; then echo 'Node VM leaked global data'; unlink $@; exit 1; fi
build/nodes-arm.o: $(EMBED_SRC) $(EMBED_HEADERS) $(NODE_DIR)/nodes.mk
	mkdir -p build
	bash -ec 'source "$(STUDIO)/env.sh"; "$$CC" --sysroot="$$SYSROOT" -mcpu=arm926ej-s -msoft-float -fsigned-char $(NODE_CC) -o $@.tmp; arm-gph-linux-gnueabi-objcopy $(NODE_LOCAL) $@.tmp $@'
	@if nm -g --defined-only $@ | grep -Eq ' [CBDSG] '; then echo 'Node VM leaked global data'; unlink $@; exit 1; fi
PLAYER_FLAGS += -I$(VM)/embed
PLAYER_DEPS += build/nodes-pc.o $(NODE_DIR)/nodes.h
build/$(GAME): build/nodes-pc.o $(NODE_DIR)/nodes.h
arm: build/nodes-arm.o
PC_NODES = build/nodes-pc.o
ARM_NODES = build/nodes-arm.o

.PHONY: node-editor
levels-check: node-editor $(VM)/out/dumletc
node-editor:
	$(MAKE) -C "$(STUDIO)" godot-extension
	mkdir -p addons/dumlet .godot
	for f in dumlet.gdextension libdumlet.so; do cmp -s $(STUDIO)/godot/addons/dumlet/$$f addons/dumlet/$$f || cp --remove-destination $(STUDIO)/godot/addons/dumlet/$$f addons/dumlet/; done
	grep -qxF res://addons/dumlet/dumlet.gdextension .godot/extension_list.cfg 2>/dev/null || echo res://addons/dumlet/dumlet.gdextension >>.godot/extension_list.cfg
