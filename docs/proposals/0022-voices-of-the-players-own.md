# Proposal 0022: voice files of the player's own, and a voice for the player

*2026-12-26 · Decided by the owner (O277); this is the plan for it. It adds to 0013 §21 and O270. Planned for the
package after prealpha.15. Later: played in 0.1.0-prealpha.16, and in the owner's own shape (§3) in 0.1.0-prealpha.17.*

## 1. What the owner asked for

"1. custom voice sample upload. allow the user to upload voice files, either by dropping files into drop zone, or adding
them with add file button. each NPC will have a custom voice sample button that will access the custom voice folder. the
user can drop verious audio files such as wav or mp3 or fuz (from CE engine) or xml, and EldenNet will automatically
convert it into correct format and sampling for Elden Ring.

2. player TTS, whilst the game does not supply a voice for the player, users could still add their own voice sample as
long as the player is listed on voice samples list, the user can just add and select a custom voice or select from
another NPC."

We read "xml" as xwm, the sound inside a fuz file; the owner was told so.

## 2. What there is today

- A WAV of 3 to 30 seconds in EldenNet's voices folder, named after a character, goes before the game's recordings
  (O260). It has to be made ready, named and put there by hand.
- Voice › Voice samples lists everyone the game has recordings of, each with their recordings, Hear, Use and Try it
  (O270).
- GraceUI takes a file from the browser on this PC (its G28, D226 to D229): a drop zone with a button, one file at a
  time, 32 MiB at most, bound to one command. In the game's own menu the same block is a line that says where to go.
- SkyrimNet has a voice for the player, which also says the choices the player makes in the game's own talks.

## 3. A character's own files

On a character's page, under the game's recordings, **Custom voice**:

- **Add a voice file**: the drop zone and its button, in the browser on this PC. In the game's menu, a line says so.
- The files added so far, each with its length and what it says where that is known; **Hear**, **Use**, **Remove**.
- **Which part**: where the file is longer than a server wants, EldenNet takes the best stretch, and the player can
  move it. The file itself is kept whole.
- **What it says**: a field that may stay empty. Some servers come closer to the voice with it.

The files lie in `voices\custom\<character>\` in EldenNet's own folder, where a file may also be put by hand. Files in
the old place keep working. A character of whom the game has no recording gets a page too, once they are known to speak
at all: O217 and O249 stand, so nobody of whom the game has no voice starts to speak by this alone.

*As built (2026-12-26), where it differs:*

- *EldenNet never learns a file's name, as GraceUI doesn't pass it on: the files are "File 1", "File 2" and so on.*
- *Up to six of a file's best stretches are found, best first, and **Another part** goes to the next: easier than
  moving a mark along a sound that can't be seen. What a stretch says is kept with that stretch.*
- *Of a long file the minute around its best stretches is kept, not the whole: as much as six stretches need.*
- *A file put into the folder by hand goes where it always did, `voices\<character>.wav`, and still counts.*
- *Later the same day: each character also has the button **Open the folder**, which opens `voices\custom\<character>`
  on this PC. While their page is open, the folder is looked at every two seconds. A sound file there that has stopped
  growing is taken as one from the drop zone is, and once it is their voice the original is moved into the folder
  `taken` beside it. Nothing of the player's is deleted, and a file that can't be used stays where it is and is not
  tried again until it changes. This is the way for the menu in the game, which takes no files.*

*The same evening, by the owner's word on prealpha.16 (O277's note, WHY§2042), one collection for everybody:*

- *A page of its own, **Custom voice samples**: the drop zone for several files at once, the button Open the folder, and
  every voice with whoever speaks with it, Hear, Another part and Remove. A voice is called by its file's name; GraceUI
  hands on that name from 0.2.185, without its path.*
- *On a character's page, **Custom voice sample**: **Choose a voice** opens a window with the whole collection;
  the voice they have stands below with a switch, Hear, and a Remove that takes it off them alone.*
- *The files lie in `voices\custom` itself, as `<name> (<number>).wav`. What an earlier EldenNet kept under a character
  is read over and stays where it lies. Two hundred voices are the most.*
- *While the switch is on, this voice is the only one shown as in use, and the only one used (WHY§2043).*

## 4. What a file is turned into

Nothing of it is played by the game: a sample goes to the player's own speech server, and EldenNet plays the answer. So
the right form is the server's: one channel, 24,000 samples a second, 16 bits, a WAV; 6 to 10 seconds of one voice.

| File | How it is read |
|---|---|
| WAV | as today, any rate and channel count that EldenNet's own reader takes |
| MP3 | by a small decoder with a free licence, read before it is taken (O53's rule) |
| XWM | Windows' own decoder for that sound format; Windows alone |
| FUZ | the sound is cut out of it, then as XWM; its lip data is left |

- Reading a stranger's file is risky work, so it is done where the game's recordings are read: in the reader's own
  program, never in the game's (0013 §21.3).
- Quiet at the ends is cut, and the loudness is made even. A file with two voices or music can't be told for sure; Hear
  and Try it are there for that.
- A file that can't be read is not kept, and the page says why.

## 5. The player's voice

- **You** stand first on Voice samples. No voice is chosen at first, and then nothing is said: nobody hears a voice
  they didn't ask for.
- A voice is a file of the player's own, or any character's recording: **Use another's voice** lists them.
- What is said is the line as it was typed. It comes from where the player stands.
- The answer is asked for at once, as today, and its first words wait until the player's line has ended. The speech
  server gets the player's line first. A line said in a fight, and a line that is stopped, wait for nobody.
- With the game's own talks taken over (O267), the choices the player makes there can be said too, as SkyrimNet does.
  A switch of its own, with that feature.

## 6. Limits that stay

- A voice is taken only from who may give it: the player's own, or that of somebody who agreed. The page says so in one
  line, as the guide does.
- The files stay on the PC and go to the player's own speech server alone, never into a log, a report or the log pack;
  not their names either. A server on the internet needs the player's own choice, as today. *(Since that evening the
  pages show the names, on this PC; the speech server isn't told them.)* *(Since 2026-12-27 it is told the
  character's name with each recording, whatever file was chosen, and the player's is the Tarnished's: O277's note,
  WHY§2083.)*
- EldenNet ships no voice.

## 7. The parts, in order

1. The folder for each character, the files listed on the page, Use, Hear and Remove.
2. The drop zone; WAV and MP3.
3. XWM and FUZ, by Windows' decoder. It can't be tried in the stand-in game's Wine, so the owner's PC is its test.
4. The stretch and the words.
5. The player on the list, and their line said, with the answer waiting for its end.
6. The guide on voices, the page on what leaves the PC, cases in the stand-in game.

GraceUI lets a mod have 24 sensitive commands, and EldenNet uses 23. The file command is the twenty-fourth; Remove goes
through one that is there, or Grace is asked for more.
