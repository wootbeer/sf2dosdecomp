CC ?= cc
CFLAGS ?= -O3 -flto=auto -Wall -Wextra -Wno-unused-parameter
PYTHON ?= python3
GAME = $(filter-out ../game/lifted.c,$(wildcard ../game/*.c ../game/regs/*.c))
SRC = $(wildcard *.c) ../port/state.c ../port/file.c ../port/rewind.c ../port/moment.c ../port/stack.c ../port/swap.S $(wildcard ../engine/*.c) $(GAME)

rig: $(SRC) $(wildcard *.h ../engine/*.h ../game/*.h) ../port/state.h ../port/rewind.h ../port/moment.h ../port/stack.h ../tools/gen_lifted.py Makefile
	$(PYTHON) ../tools/gen_lifted.py
	$(CC) $(CFLAGS) -o $@ $(SRC) ../game/lifted.c
# for tools/calls.py: the game is a library, so calls.c sees the calls inside it
calls: rig
	$(CC) $(subst -flto=auto,,$(CFLAGS)) -fPIC -fsemantic-interposition -shared -Wl,-soname,libgame.so -o libgame.so $(GAME) ../game/lifted.c
	$(CC) $(CFLAGS) -DSEE_C -rdynamic -o $@ $(filter-out $(GAME),$(SRC)) ./libgame.so -Wl,-rpath,'$$ORIGIN' -ldl
clean:
	rm -f rig calls libgame.so ../game/lifted.c
