# Converting Routines to C

Each routine is rewritten in C in `game/`, stands in for the original at its address, and is checked
against it in the [rig](../rig/README.md).

```c
// @lift 7F49 near
/* the next random number in ax */
void rand_next(void)
```
- The marker gives the offset in the code segment and how the routine returns: `near`, `far` or
  `iret`. Add `nocheck` if it cannot be checked, for example because it waits for a key.
- `game/x86.h` has the registers (`ax`, `bl`), the flags (`set_cf`, `set_zf`), variables at their
  addresses (`V8`, `V16`), memory (`M8`, `SET8`), ports, and `call_asm` for routines not in C yet.
- `game/lifted.c` is made from the markers by the build. Do not edit it.

## What is Checked
For each checked call the original runs, everything is put back, the C runs, and the two are compared:
all memory, every register, the carry and zero flags, and what was sent to the ports, in order.
- The stack below the return is not compared.
- A byte the original writes with the value it already had is changed, and the C is run again, so
  leaving out a write is caught.
- Afterwards everything goes back again and the original runs on, so a run with checks plays exactly
  as one without.
- Every other call of a routine is checked, so the routines it calls get checked by themselves too.
- Only calls that the scripts make are checked. `verify.py` lists the routines that are never called.

If a register or flag differs but no caller uses it, set it in the C anyway. That is simpler than
proving it.

## Not Done
The C takes no emulated time, so a run with `-c` drifts from one without: the same script gives a
slightly different fight.
