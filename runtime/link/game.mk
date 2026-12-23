# Wick Tide deployment. CAANOO_IP overrides the developer's saved address.
export CAANOO_IP
WICK_LINK_ZIP ?= dist/wick-tide.zip
.PHONY: deploy deploy-only redeploy
deploy deploy-only: package
redeploy: $(WICK_LINK_ZIP)
deploy deploy-only redeploy:
	python3 "$(STUDIO)/scripts/dumlet_link.py" "$(WICK_LINK_ZIP)" $(if $(filter deploy-only,$@),--no-start)
