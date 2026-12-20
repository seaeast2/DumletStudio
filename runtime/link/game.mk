# Wick Tide deployment. CAANOO_IP overrides the developer's saved address.
export CAANOO_IP
.PHONY: deploy deploy-only redeploy
deploy deploy-only: package
redeploy: dist/wick-tide.zip
deploy deploy-only redeploy:
	python3 "$(STUDIO)/scripts/dumlet_link.py" dist/wick-tide.zip $(if $(filter deploy-only,$@),--no-start)
