# The cost of the start of an entry on CMS (#853)

A REXX interpreter built with cc370 and LIBC/370 for CMS, loaded as a resident
program (`RESLIB LOAD`), was compared with the same program built with GCC and
GCCLIB, on the same guest image. Its own compute time was equal or better, but
starting an entry cost 1.5 to 2.7 times as much (CP time included), and
`RESLIB LOAD` took twice as long. This note measures where the time goes. The
method comes first, then what each candidate costs, then what the change in
this repository makes of it.

## Method

- **Guest.** VM/370 Community Edition (`vm370-target`), a throwaway guest for
  every series, 15360 KB of storage, taken down afterwards. The comparison
  program is the original built with GCC and GCCLIB, loaded the same way, in
  the same guest and visited in turn with the builds under test.
- **Time.** The `T=` of the Ready line (virtual/total CPU seconds); CP time is
  the total minus the virtual. The host that runs the guests is shared and was
  busy (load average 5 to 9 on 4 CPUs), so a single run says little: each
  figure is the **lowest of nine runs** (three rounds of three, the variants
  visited in turn in every round), and what counts is the ratio to the original
  of the same series, not the seconds. Counts that do not depend on the host
  are given where there is one: start-I/Os of the guest (`CP INDICATE USER`,
  `SIO=`), numbers of calls, free storage.
- **Programs.** BENCH4: an EXEC that runs an EXEC that does nothing (`return 0`),
  100 times, as `address command 'EXEC BENCH0'`. BENCH3: variables, stems and
  procedures, 3000 each. The suite: the interpreter's own test runner, 87 tests.
  `RESLIB LOAD` is timed with the program already loaded once, after
  `RESLIB DELETE`.
- **Free storage.** A small program that takes blocks of 32 KB less 16 bytes
  until `malloc()` gives NULL (at most 400) and gives them back; it counts what
  is left of the free storage of the virtual machine, to within 32 KB. Entries
  that lose storage show as a drop.

## What was found

### 1. `malloc()` and `free()` are an SVC each (the main cost)

An empty EXEC makes the interpreter call `malloc()` 338 times, `free()` 317 times,
`realloc()` 23 times and `calloc()` 3 times (a counting shim round the calls):
about 700 SVC 203 and 205 an entry. In a virtual machine every SVC goes through
CP. Measured: 20000 pairs of `malloc(60)` and `free()` in one entry took 0.55 s
virtual and 1.28 s total, 27 and 36 microseconds a pair. 700 calls are 15 to
20 ms an entry; the original's whole entry costs 6 to 7 ms. CP time of 100
entries: 1.0 s against 0.05 s for the original.

A heap under `malloc()` was tried first outside the library, one size class
list on 32 KB chunks that is never given back, as an upper bound: BENCH4
0.44/0.58 against 0.61/0.66 for the original, in the same series.

### 2. A block that an entry loses makes every later entry dearer

BENCH4 repeated on one guest gets slower with every run, while the original does
not (virtual/total seconds, run after run on a fresh guest, the library of
before):

| run | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 |
|---|---|---|---|---|---|---|---|---|---|---|
| interpreter, library of before | 1.16/2.57 | 1.75/3.31 | 2.07/3.65 | 2.90/4.53 | 4.71/6.92 | 4.37/6.16 | 3.90/5.35 | 5.07/6.70 | 5.11/6.62 | 6.00/7.53 |
| original | 0.7 to 1.3 / 0.8 to 1.4 in every run, no trend | | | | | | | | | |

The free storage falls by 768 KB for every 100 entries, the working set of the
guest grows by one page an entry. Two things are lost an entry: the context block
of the interpreter (7584 bytes, kept in `crtapp1` and never freed, a defect of
the program, not of the library), and about 24 small blocks of the interpreter
that it does not free (counted: 341 allocations, 317 frees an entry). The lost
blocks cut the free storage of CMS into pieces, `DMSFREE` walks a longer chain
each time, and the time of an entry grows with the number of entries before it
(still 0.73/1.75 to 2.86/4.13 over nine runs with the context block freed and
nothing else changed). With a heap that is given back at the end of an entry the
small blocks cannot be lost, and the series is flat.

### 3. The stack block: not the 256 KB as such, but what CMS does for a large block

A program that does nothing, started 300 times from another program by
`system()`: 16 KB of stack 0.04/0.07 s, 64 KB 0.08/0.14 s, 256 KB (the default)
0.26/0.40 s, that is 0.23, 0.47 and 1.33 ms an entry in all (0.13, 0.27 and
0.87 ms virtual), of which the `DMSFREE` and `DMSFRET` of the block are nearly
all. They cost,
by size (1000 pairs in one entry, lowest of four runs, virtual/total seconds):

| block | 2 KB | 16 KB | 24 KB | 32 KB | 48 KB | 64 KB | 256 KB |
|---|---|---|---|---|---|---|---|
| 1000 pairs | 0.02/0.05 | 0.02/0.05 | 0.10/0.19 | 0.14/0.28 | 0.17/0.28 | 0.23/0.42 | 0.81/1.26 |

A block of up to 16 KB costs what a small block costs; above that the cost grows
with the size, about 3.3 microseconds virtual and 1.8 CP a KB. The program
touches 13 KB of its 256 KB (stack depth measured). The clearing of the header
by `@@CRTBR` is small (an MVCL of about 600 bytes). With the heap in place the interpreter
in BENCH4: 256 KB 0.46/0.65, 64 KB 0.29/0.35, 16 KB 0.24/0.29 (table 2). The
stack size is a decision of its own (the default is the same as on MVS, and
there is no check against an overflow); it is not changed here.

### 4. What costs little

- The start of the runtime (anchor, frame, exit), measured with a program that
  does nothing, started 300 times by `system()`, 16 KB of stack, the library of
  before: 0.03/0.06 s, 0.2 ms an entry. The same with one `printf()` (the
  console stream opens): 0.08/0.19, 0.6 ms; with a file opened, read and closed:
  0.14/0.27, 0.9 ms; with 40 pairs of `malloc(100)` and `free()`: 0.25/0.59,
  2.0 ms, which is the 22 microseconds an SVC again. What the start of an entry
  asks for is storage; the entry itself costs next to nothing.
- File access at the start: the interpreter reads the EXEC once and reads no
  other file; it needs 404 start-I/Os for 100 entries, as the original does.
- Page faults: `CP INDICATE USER` shows no page reads or writes during a run
  (`READS` and `WRITES` do not move); the working set grows only with the loss
  of 2 above.

### 5. `RESLIB LOAD`

The load of the interpreter reads its TEXT deck and the members of `LIBC TXTLIB`
that its externals need. Start-I/Os of the guest for one `RESLIB LOAD`, which do
not depend on the host (CPU seconds, lowest of nine runs, are 0.06 to 0.11
virtual and 0.10 to 0.19 total for the original, 0.09 to 0.15 and 0.17 to 0.28
for the program on LIBC/370; the ratio is 1.5 to 2):

| variant | start-I/Os |
|---|---|
| original (GCC), its own deck of 5604 cards, GCCLIB already resident | 1128 |
| the program, own objects 5283 cards, 171 members of `LIBC TXTLIB` (2240 cards) found through `GLOBAL TXTLIB` | 2024 |
| the same, the 171 members put into the deck beforehand (7522 cards, no TXTLIB) | 1512 |
| the same with `LIBC TXTLIB` that holds only those 171 members | 1812 |
| the same with the whole `LIBC TXTLIB`, those 171 members first, in the order the loader asks for them | 1832 |
| the whole `LIBC TXTLIB` in the order of the archive (374 members) | 2024 |

So of the 900 start-I/Os more than the original: about 500 are the search of
the TXTLIB (its members are asked for in the order of the call graph, and a
read from another place of a file is another I/O: the same members in that
order cost 200 less; the size of the directory costs about as much), and 380
are the 2240 cards of library code that are part of the deck at all. The
original loads its own code only, GCCLIB being resident for the whole system.
The interpreter's own objects, 5283 cards, are fewer than the original's 5604.
**`RESLIB LOAD` cannot be as cheap as the original's while the library is bound
into the program; that takes the library as resident, loaded once**, which is the
design of the resident library (not part of this change). What this repository
can do for the load without it is the order of the members of `libc.txtlib`
(200 start-I/Os of 2024) and a smaller library (the size of the 171 members).

## What the change does

`@@GETM` and `@@FREEM` of the CMS layer serve blocks of up to 2040 bytes from a
heap of the entry (`src/cms/storage/heap.c`, `internals/cms-target.md`, "The heap
of `malloc()`"): chunks of 16 KB (one `DMSFREE` each, inside the range that costs
what a small block costs), free lists by size, the chunks given back when the
entry ends.

### Table 2: before and after

Two series on two guests. In each the original ran in the same guest, in turn with
the builds. "Before" is the interpreter with the library of before and the context
block freed (a change in the program itself, 7584 bytes an entry, needed with
either library); "after" is the same program with the library of this change, with
the stack of 256 KB (the default), 64 KB and 16 KB. CPU seconds virtual/total,
lowest of nine runs (the suite: lowest of three); in brackets the total over the
original's of the same series.

| | original | before, 256 KB | original | after, 256 KB | after, 64 KB | after, 16 KB |
|---|---|---|---|---|---|---|
| BENCH4, 100 empty EXECs | 0.53/0.58 | 0.73/1.75 (3.0) | 0.64/0.71 | 0.46/0.65 (0.92) | 0.29/0.35 (0.49) | 0.24/0.29 (0.41) |
| BENCH3, stems, procedures | 1.74/1.75 | 2.08/2.92 (1.7) | 2.87/2.87 | 2.22/2.22 (0.77) | 2.10/2.11 (0.74) | 1.97/1.98 (0.69) |
| BENCH1, arithmetic | 0.94/0.94 | 0.86/0.87 (0.93) | 1.31/1.32 | 1.06/1.06 (0.80) | 1.14/1.15 (0.87) | 1.26/1.27 (0.96) |
| BENCH2, strings | 4.61/4.62 | 4.45/4.46 (0.97) | 9.62/9.63 | 4.46/4.47 (0.46) | 5.63/5.64 (0.59) | 5.85/5.85 (0.61) |
| BENCH5, parse, interpret | 1.36/1.36 | 1.36/1.48 (1.09) | 1.84/1.84 | 1.58/1.58 (0.86) | 1.09/1.09 (0.59) | 1.17/1.17 (0.64) |
| suite, 87 tests | 4.70/5.32 | 4.89/8.03 (1.5) | 5.32/5.97 | 4.28/5.31 (0.89) | 3.10/3.74 (0.63) | 4.64/5.66 (0.95) |
| `RESLIB LOAD`, start-I/Os | 1128 | 2024 (1.8) | 1128 | 2046 (1.8) | 2046 | 2046 |

(The suite's "before" is from a third series of the same kind, with the interpreter as it was, the context block not freed. The host was
busier in the second series than in the first, the original took 9.6 s for BENCH2
there against 4.6, which is why the ratios and not the seconds are to be read.
An earlier series of the same code, before the library was brought up to date
with `next`: BENCH4 0.37/0.50 with 256 KB against the original's 0.78/0.84.)

The 100 empty entries run in less than the original's time with the heap alone,
at the default stack size, and in less than half of it with 64 KB. The pure
compute programs were equal or better before and are not slower. The test suite
gives the same results as before the change (the same tests end with the same
return code, the output is the same but for the lines that show the clock); the
free storage is the same after any number of entries (`test/cms/heap`).

`RESLIB LOAD` is 22 start-I/Os more than before (the library has grown by the code
of this change and by what was merged since). It is not at the original's level:
see 5.
