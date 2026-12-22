CC ?= cc
CFLAGS ?= -O3 -flto=auto -Wall -Wextra -Wno-unused-parameter
PYTHON ?= python3
GAME = $(filter-out ../game/lifted.c,$(wildcard ../game/*.c ../game/regs/*.c))
SRC = $(wildcard *.c) ../port/state.c $(wildcard ../engine/*.c) $(GAME)

rig: $(SRC) $(wildcard *.h ../engine/*.h ../game/*.h) ../port/state.h ../tools/gen_lifted.py Makefile
	$(PYTHON) ../tools/gen_lifted.py
	$(CC) $(CFLAGS) -o $@ $(SRC) ../game/lifted.c
# for tools/calls.py: the C reports each of its functions as it is entered
calls: rig
	$(CC) $(subst -flto=auto,,$(CFLAGS)) -finstrument-functions -finstrument-functions-exclude-file-list=../engine/,x86.h,main.c,verify.c,cpu.c,calls.c -o $@ $(SRC) ../game/lifted.c
clean:
	rm -f rig calls ../game/lifted.c
