# New imports require an explicit opt-in to lossy conversion.
.PHONY: material-mesh
material-mesh: export GLB := $(GLB)
export MATERIAL_POLICY
material-mesh: export MATERIAL_FALLBACK := $(MATERIAL_FALLBACK)
material-mesh:
	test -f "$$GLB"
	mkdir -p build
	bash -ec 'project="$$PWD"; input=$$(realpath "$$GLB"); cd "$(STUDIO)"; source scripts/godot-env.sh; exec "$$bin" --headless --path "$$project" --script "$$PWD/runtime/iso/lod_glb.gd" -- "$$input" "$$project/build/import.mesh" "$${MATERIAL_POLICY:-strict}" $${MATERIAL_FALLBACK:+"fallback=$$MATERIAL_FALLBACK"}'
