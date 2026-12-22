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
