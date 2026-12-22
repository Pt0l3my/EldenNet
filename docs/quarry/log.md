# Quarry's draft log entries

Drafts for [docs/REASONING.md](../REASONING.md), written on `docs/quarry` by the devkit's session. The Engine session
numbers and places them when it merges; an entry keeps its draft id here.

### y1.1 A trial of one number as an RSA key takes about 24 µs, so trying every number in the executable is affordable

`2026-12-22` · FACT (the time), LIKELY (the total) · `#devkit` · refs: O74, O102, proposal 0013 §5

- Measured in the cloud container on 20,000 random 2048-bit numbers, with OpenSSL's arithmetic and the usual exponent:
  24.0 µs each. 107 passed the first block's test by chance (one in 187), as they should: a number between half and
  all of 2^2048 passes about once in 185 on average.
- An 80 MB file has about 40 million numbers that are odd and have their top bit set, over both byte orders: about 16
  minutes of one core, before empty stretches are skipped. The owner's PC and our own arithmetic will differ.
- Two changes make it cheaper and wider, measured the same way. The exponents 3, 5, 17, 257 and 65537 share one chain
  of squarings: all five take 30.0 µs, against 22.8 µs for one (537 of 20,000 then pass the first block by chance).
  And a real key's number has no small factor: dropping what divides by a prime below 1,000 leaves 16% (319 of 2,000),
  below 65,536 leaves 10% (194 of 2,000). With the first, about 6.5 million trials, three to four minutes of one core.

### y1.2 The DCX and BND4 layouts are confirmed by DataPiler's jobs; the archives' layouts are leads

`2026-12-22` · FACT · `#devkit` `#datapiler` · refs: WHY§72, WHY§73, WHY§80, DP28, O48

- DataPiler's own reader (0.2.31 on) opened DCX files and their BND4 binders on the owner's PC: the map masks (KRAK,
  with the game's Oodle), the 72 map-information binders and the ground models. The devkit writes its own from those
  facts. Nobody of ours has yet read an archive's index, its path hash or its encrypted ranges.

### y1.3 The quick search for keys finds the ordinary ones in a real program, in a third of a second

`2026-12-22` · FACT · `#devkit` · refs: proposal 0013 §5

- Over a 197 MB browser binary in the container, `en_devkit`'s searches took 0.3 s and found 205 RSA public keys in
  their binary form (195 different ones), as a program that carries certificates should have. So "none found" in the
  game's executable would say something about the game, not about a search that finds nothing anywhere.
- Our own arithmetic takes about 65 µs for the five exponents, against 30 µs with OpenSSL's: twice as slow, and fast
  enough. It agreed with OpenSSL on 15,000 results and with Python on 1,240.

### y1.4 The key check on a file of the game's size takes seconds, not minutes

`2026-12-22` · FACT · `#devkit` · refs: proposal 0013 §5

- The clang-cl build under Wine, on an executable of 85 MB cut from a real program, with three archives of our own whose
  keys lay plainly near its end: the quick searches took 0.2 s, and the trial, on three threads of a busy machine, tried
  every place in 9 s and found all three.
- With no such key in the file, the trial went over it once for each archive, 26 s in all, and said "none" for each.
- About one place in 460 passed the filters, so the time follows how random the file is: the 13 minutes of one core for
  a file of random bytes stay the worst case.

### y1.5 What the clang-cl suite needs before it can be all green in one tree

`2026-12-22` · METHOD, FACT (what was measured) · `#tests` `#devkit` · refs: BUILD.md, O221, K264, K318

- A plain `ctest` in a cross build lists the 11 unit-test programs and fails each in 0.00 s: it hands them to the Linux
  shell. They have to be run under Wine by hand (BUILD.md says so); three at a time, all 11 took a minute and a half.
- `launcher-eldennet-read-foes` needs `EN_PROBE=ON`: only that launcher can take the pictures it checks. With the option
  off it is listed all the same and fails on every rule about pictures. Switching the option on in a tree that is
  already built compiles 9 files, and off again 8, so one tree serves both.
- Two of the reading cases hold a count that chance can move by one. `read-body` wants `spare_waits` of 1 or more (the
  harness says it is bound to timing) and once had 0; it passed when run alone. `read-foes` wants exactly 3 starts told
  for two bars and three episodes, and once had 4: one look fell between the fake game's two writes, and the report has
  the two starts 206 ms apart, one look of five a second.
- The long cases mostly wait: one after another they left the machine's load near 1 on four cores, and took 82 minutes
  before the time limit stopped the run with eight to go. Two at a time, each with a copy of the Wine prefix (690 MB),
  those eight took 10 minutes instead of 15, with no failure but `read-foes` on its pictures.
