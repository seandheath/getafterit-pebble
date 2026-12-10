PEBBLE = nix develop --command pebble-env pebble
# Pebble SDK version; installed into ~/.pebble-sdk on first build.
SDK = 4.44

.PHONY: sdk build emu install publish

sdk:
	$(PEBBLE) sdk list | grep -q '^$(SDK) (active)' || $(PEBBLE) sdk install $(SDK) || $(PEBBLE) sdk activate $(SDK)

build: sdk
	$(PEBBLE) build

emu: build
	$(PEBBLE) install --emulator emery --logs

# Needs the Core Devices app's Dev Connection on and the phone reachable by adb.
install: build
	$(PEBBLE) install --adb --logs

# Pebble appstore; run `pebble login` first. The listing's fields only apply when the app is first
# created; later runs upload a new release. Source is given because the default is the git remote.
publish: build
	$(PEBBLE) publish --non-interactive --pbw build/*.pbw --no-gif-all-platforms \
	  --description "$$(cat store/description.txt)" --source https://github.com/seandheath/getafterit-pebble \
	  --icon-small store/icon-small.png --icon-large store/icon-large.png \
	  --screenshots store/emery_*.png --release-notes "$(NOTES)"

