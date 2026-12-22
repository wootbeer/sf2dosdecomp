CC ?= cc
CFLAGS ?= -O3 -flto=auto -Wall -Wextra -Wno-unused-parameter
PYTHON ?= python3
GAME = $(filter-out ../game/lifted.c,$(wildcard ../game/*.c))
SRC = $(wildcard *.c) $(wildcard ../engine/*.c) $(GAME)

rig: $(SRC) $(wildcard *.h ../engine/*.h ../game/*.h) ../tools/gen_lifted.py Makefile
	$(PYTHON) ../tools/gen_lifted.py
	$(CC) $(CFLAGS) -o $@ $(SRC) ../game/lifted.c
clean:
	rm -f rig ../game/lifted.c
