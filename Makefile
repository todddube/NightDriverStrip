# NightDriverStrip admin tasks. `make` or `make help` lists them.
# Firmware tasks wrap the PlatformIO CLI; UI tasks wrap npm in site/.

ENV     ?= mesmerizer
HOST    ?= mesmerizer.local
RELEASE ?= $(shell git describe --tags --always --dirty)

PIO  := pio
SITE := cd site &&

.DEFAULT_GOAL := help
.PHONY: help doctor build ota usb monitor flash-monitor ui ui-build lint test check ide size clean \
        deps-check release recover status effects esptool-version backup-device restore-device \
        flash-dump flash-restore publish fetch-release ota-release

help: ## List tasks
	@awk 'BEGIN{FS=":.*## "} /^[a-z-]+:.*## /{printf "  \033[36m%-14s\033[0m %s\n", $$1, $$2}' $(MAKEFILE_LIST)
	@echo "  Variables: ENV=$(ENV) HOST=$(HOST)  (e.g. make ota ENV=office)"

doctor: ## Check tools, config, the board, git, backups and CI (read-only)
	@python3 tools/doctor.py --host $(HOST)

# ---- Firmware --------------------------------------------------------------

build: ## Build firmware (also builds and embeds the web UI)
	$(PIO) run -e $(ENV)

ota: ## Build and upload over Wi-Fi (espota, upload_port from platformio.ini / *.local.ini)
	$(PIO) run -e $(ENV) -t upload

usb: ## Build and upload over USB serial (first flash / recovery)
	$(PIO) run -e mesmerizer_usb -t upload

monitor: ## Serial monitor with exception decoder
	$(PIO) device monitor -e $(ENV)

flash-monitor: usb monitor ## USB upload, then serial monitor

size: ## Flash/RAM usage of the current build
	$(PIO) run -e $(ENV) -t size

ide: ## Generate compile_commands.json for clangd
	$(PIO) run -e $(ENV) -t compiledb

clean: ## Remove firmware and UI build output
	$(PIO) run -e $(ENV) -t clean
	rm -rf site/dist site/dist-preview

# ---- Web UI ----------------------------------------------------------------

ui: ## Vite dev server on :9000 against the board (VITE_DEVICE_IP, default mesmerizer.local)
	$(SITE) npm start

ui-build: ## Production UI bundle only (site/dist)
	$(SITE) npm run build

lint: ## ESLint the UI
	$(SITE) npm run lint

test: ## UI unit tests
	$(SITE) npm test

# ---- Gates and releases ----------------------------------------------------

deps-check: ## Fail if site/package*.json changed without a commit (eslint downgrade guard)
	@git diff --quiet -- site/package.json site/package-lock.json || \
	  { git diff --stat -- site/package.json site/package-lock.json; \
	    echo "site/package*.json changed: check for an accidental 'npm audit fix --force' (docs/archive/REVIEW.md)"; exit 1; }

check: deps-check lint test build ## Pre-commit gate: deps guard, lint, tests, firmware build

release: build ## Copy firmware.bin + merged_image.bin to releases/$(RELEASE)/ (kept outside .pio)
	mkdir -p releases/$(RELEASE)
	cp .pio/build/$(ENV)/firmware.bin .pio/build/$(ENV)/merged_image.bin releases/$(RELEASE)/
	@echo "Saved releases/$(RELEASE)/ (restore with: make recover IMAGE=releases/$(RELEASE)/merged_image.bin)"

# ---- GitHub releases (built by .github/workflows/release.yml) --------------
REPO    := $(shell git remote get-url origin 2>/dev/null | sed -E 's|.*github\.com[:/]||; s|\.git$$||')
# Date tags: vYYYY.MM.DD, then vYYYY.MM.DD.2, .3, ... for later releases the same day (checked on GitHub).
VERSION ?= $(shell d=v$$(date +%Y.%m.%d); t=$$d; n=1; \
             while git ls-remote --exit-code --tags origin "refs/tags/$$t" >/dev/null 2>&1; do n=$$((n+1)); t=$$d.$$n; done; echo $$t)
TAG     ?= $(shell gh release list -R $(REPO) -L 1 --json tagName -q '.[0].tagName' 2>/dev/null)
PIO_PY   = $(shell $(PIO) system info --json-output | python3 -c 'import json,sys; print(json.load(sys.stdin)["python_exe"]["value"])')
ESPOTA   = $(HOME)/.platformio/packages/framework-arduinoespressif32/tools/espota.py

publish: ## Build + publish a GitHub Release of HEAD on GitHub: VERSION=vYYYY.MM.DD (default: today, .2/.3 if taken)
	@git diff --quiet && git diff --cached --quiet || { echo "Commit your changes first."; exit 1; }
	@test "$$(git rev-parse HEAD)" = "$$(git rev-parse @{upstream})" || { echo "Push first: HEAD is not on GitHub."; exit 1; }
	gh workflow run release.yml -R $(REPO) --ref $$(git rev-parse --abbrev-ref HEAD) -f tag=$(VERSION)
	@sleep 6; RID=$$(gh run list -R $(REPO) -w release.yml -L 1 --json databaseId -q '.[0].databaseId'); \
	  gh run watch $$RID -R $(REPO) --exit-status --interval 20 >/dev/null && \
	  echo "Published: https://github.com/$(REPO)/releases/tag/$(VERSION)" || { echo "Release build failed: gh run view $$RID -R $(REPO) --log-failed"; exit 1; }

fetch-release: ## Download a GitHub Release's images to releases/<tag>/ and verify checksums: TAG=... (default: latest)
	@test -n "$(TAG)" || { echo "No releases yet (make publish)"; exit 1; }
	mkdir -p releases/$(TAG)
	gh release download $(TAG) -R $(REPO) -D releases/$(TAG) --clobber
	cd releases/$(TAG) && shasum -a 256 -c SHA256SUMS

ota-release: fetch-release ## Flash a GitHub Release over Wi-Fi without building: TAG=... (keeps settings + Wi-Fi) [AUTH=otapassword]
	$(PIO_PY) $(ESPOTA) -i $$(python3 -c "import socket;print(socket.gethostbyname('$(HOST)'))") -p 3232 $(if $(AUTH),-a $(AUTH),) -r \
	  -f releases/$(TAG)/nightdriverstrip-mesmerizer-$(TAG)-ota.bin

IMAGE ?= .pio/build/$(ENV)/merged_image.bin
# The esptool and Python interpreter PlatformIO's own build uses (merge_image.py, uploads).
ESPTOOL = $(shell $(PIO) system info --json-output | python3 -c 'import json,sys; print(json.load(sys.stdin)["python_exe"]["value"])') \
          $(HOME)/.platformio/packages/tool-esptoolpy/esptool.py
recover: ## Erase flash and write a full merged image over USB (wipes settings!) IMAGE=...
	@test -f "$(IMAGE)" || { echo "No image at $(IMAGE)"; exit 1; }
	@read -p "Erase ALL flash (Wi-Fi config, settings, effects) and write $(IMAGE)? [y/N] " a && [ "$$a" = y ]
	$(ESPTOOL) --chip esp32 erase_flash
	$(ESPTOOL) --chip esp32 write_flash 0x0 $(IMAGE)

# ---- Backups (see docs/BACKUP.md) -----------------------------------------
BACKUP_DIR ?= backups/$(shell date +%Y-%m-%d)
FLASH_SIZE ?= 0x800000
PORT_ARG    = $(if $(PORT),--port $(PORT),)
BAUD       ?= 921600     # lower (460800/230400) if a dump fails with "Corrupt data"

backup-device: ## Export device + effect settings over the API to $(BACKUP_DIR)/device/
	mkdir -p $(BACKUP_DIR)/device
	python3 tools/device_backup.py backup --host $(HOST) --out $(BACKUP_DIR)/device

restore-device: ## Dry-run a settings restore: FILE=... (add APPLY=1 to write)
	@test -f "$(FILE)" || { echo "Usage: make restore-device FILE=backups/.../device-backup-*.json [APPLY=1]"; exit 1; }
	python3 tools/device_backup.py restore "$(FILE)" --host $(HOST) $(if $(APPLY),--apply,)

flash-dump: ## USB: read the WHOLE 8 MB flash (firmware, Wi-Fi/NVS, SPIFFS) to $(BACKUP_DIR)/flash/ [PORT=...]
	mkdir -p $(BACKUP_DIR)/flash
	$(ESPTOOL) --chip esp32 $(PORT_ARG) --baud $(BAUD) read_flash 0 $(FLASH_SIZE) $(BACKUP_DIR)/flash/mesmerizer-flash-$(shell date +%Y%m%d-%H%M%S).bin
	cd $(BACKUP_DIR)/flash && shasum -a 256 *.bin > SHA256SUMS

flash-restore: ## USB: write a full flash dump back, exactly as it was: IMAGE=... [PORT=...]
	@test -f "$(IMAGE)" || { echo "Usage: make flash-restore IMAGE=backups/.../flash/mesmerizer-flash-*.bin"; exit 1; }
	@read -p "Overwrite the ENTIRE flash with $(IMAGE)? [y/N] " a && [ "$$a" = y ]
	$(ESPTOOL) --chip esp32 $(PORT_ARG) --baud $(BAUD) write_flash 0x0 $(IMAGE)

esptool-version: ## Check the esptool that `make recover` would use
	$(ESPTOOL) version

# ---- Device ----------------------------------------------------------------
# curl -4: macOS waits ~5 s for an IPv6 answer that firmware before 2026-12-05 never sends.

status: ## Build info and chip stats from the running board
	@curl -4 -sf -m 5 http://$(HOST)/statistics/static | python3 -m json.tool

effects: ## Current effect and effect list from the running board
	@curl -4 -sf -m 5 http://$(HOST)/effects | python3 -c 'import json,sys; d=json.load(sys.stdin); \
	  [print(("▶ " if i==d["currentEffect"] else "  ")+("  " if e["enabled"] else "✗ ")+e["name"]) for i,e in enumerate(d["Effects"])]'
