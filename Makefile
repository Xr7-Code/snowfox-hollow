CC      ?= cc
CFLAGS  ?= -O2
CFLAGS  += -std=c11 -D_DEFAULT_SOURCE -Wall -Wextra $(shell sdl2-config --cflags)
LDLIBS  += $(shell sdl2-config --libs) -lSDL2_ttf -lm
SRC      = src/main.c src/sim.c src/view.c src/art.c src/gfx.c src/input.c src/audio.c src/fx.c

snowfox-hollow: $(SRC) $(wildcard src/*.h)
	$(CC) $(CFLAGS) -o $@ $(SRC) $(LDFLAGS) $(LDLIBS)

test: snowfox-hollow
	./snowfox-hollow --selftest

clean:
	rm -f snowfox-hollow

.PHONY: test clean
