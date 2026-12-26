# The day of a release

What is done from "every criterion is met" to a page that players can download from, in order, with whose step it is.
[release.md](release.md) says how near the criteria are; this page begins where it ends. [patch-drill.md](patch-drill.md)
is the other day, when the game is patched, and [mirror-page.md](mirror-page.md) holds the mirror's page.

## Once, before the first release

| Who | What |
|---|---|
| The owner | Makes the key that signs releases, on their own PC: `minisign -G`. The private half and its password never leave that PC and are never given to a session. The public half, one line, goes into the README and onto the release's page |
| We | Put the public half into the README with the one command that checks a download |

## 1. The candidate

| # | Who | What | It is done when |
|---|---|---|---|
| 1 | We | The branches are in `main`, and nothing more is taken up for this release | One commit is named, and everything below is made from it |
| 2 | We | `tools/verify/verify.py run --work <folder> --label 0.1.0-rc.1`: every build, test and stand-in case | Its last line says so |
| 3 | We | `tools/release/reproduce.py twice --label 0.1.0-rc.1` | All five programs "the same" |
| 4 | We | GraceUI's folder, built from the pinned commit; `tools/release/build.py player`, then `build.py debug`, both from the tree that step 3 left | Two zips. `player` refuses by itself what isn't ready: a text without review, a table that can't hold a conversation, a wrong GraceUI |
| 5 | We | From the unzipped folder: `sha256sum -c SHA256SUMS`, the launcher's `--help` and one stand-in case under Wine; the sweep over both zips | All pass |
| 6 | The owner | One evening with the candidate, unpacked over the version they had, as a player would | Settings, keys and memories are still there; the packed logs show no fault (`tools/calls/play.py`) |

A fault in steps 2 to 6 is mended in `main`, and the next candidate begins at step 1 with the next number.

## 2. The release

| # | Who | What |
|---|---|---|
| 7 | We | Steps 3 to 5 again with the label `0.1.0`, on the candidate's own commit. No other change goes in between |
| 8 | We | `sha256sum EldenNet-0.1.0.zip EldenNet-0.1.0-debug.zip > SHA256SUMS`, and the page's text: what it is, what is new, which game version and GraceUI, what is known not to work, that an AI model writes the lines and AI helped to make it |
| 9 | The owner | `minisign -Sm SHA256SUMS`, which writes `SHA256SUMS.minisig` |
| 10 | The owner | The tag `v0.1.0` and the page on GitHub, with four files: the two zips, `SHA256SUMS` and its signature |
| 11 | The owner | The mirror's page, with the same zip, after a last look at the site's rules ([mirror-page.md](mirror-page.md)) |
| 12 | We | Download the zip from the page as a player would, and check it by the README's own command |

## 3. The days after

- **A crash report.** It names EldenNet's part and a number. With the debug zip beside that release's programs,
  `llvm-symbolizer --obj=eldennet.dll --relative-address <number>` says the function and the line. The debug files fit
  that release alone: each lies beside its program's SHA-256.
- **A patch of the game.** `tools/release/build.py tables --release v0.1.0` packs new tables without new programs, if the
  day's steps show that they are enough.
- **A fault that can't wait.** A branch from the tag with the one mend, then steps 2 to 12 as `0.1.1`. What `main` has
  gathered since doesn't go with it.
- **The two zips and the commit are kept** for as long as anybody may play that release.

## What is not settled

- A certificate for Windows' own signature (K4): without one, Windows warns at the first start, and the README says so.
- Whether testers' builds are signed as well, as DESIGN §16.2 has it. So far they go to the owner alone.
