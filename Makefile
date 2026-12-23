CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra
PREFIX  ?= $(HOME)/.local/bin

.PHONY: all test install clean

all: karac

karac: src/karac.c
	$(CC) $(CFLAGS) src/karac.c -lm -o karac

test: all
	sh tests/smoke.sh

install: all
	mkdir -p $(PREFIX)
	cp karac $(PREFIX)/karac
	@echo "Installed karac to $(PREFIX)"

clean:
	rm -f karac irigasi a.out
