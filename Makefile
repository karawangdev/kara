WANGC   ?= wangc
PREFIX  ?= $(HOME)/.local/bin
MODULES  = src/01_parse.wg src/02_emit.wg src/03_main.wg

.PHONY: all build test install clean

all: karac

karac: $(MODULES)
	cat $(MODULES) > /tmp/karac_bundle.wg
	$(WANGC) build /tmp/karac_bundle.wg -o karac --strip
	rm -f /tmp/karac_bundle.wg
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - karac >/dev/null 2>&1 || true

test: all
	sh tests/smoke.sh

install: all
	mkdir -p $(PREFIX)
	cp -f karac $(PREFIX)/karac
	command -v codesign >/dev/null 2>&1 && codesign --force --sign - $(PREFIX)/karac >/dev/null 2>&1 || true
	@echo "Installed pure-Wang karac to $(PREFIX)"

clean:
	rm -f karac irigasi a.out /tmp/karac_bundle.wg
