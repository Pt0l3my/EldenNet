# Voices

Characters can say their answers aloud, each with the voice your game gave them, through a speech server of your own.
This page takes you from nothing to the first spoken answer, and says what to do when nobody is heard. Without a speech
server nothing is sent and nobody speaks.

## What you need

- **A speech server**, on this PC or on another PC at home. EldenNet has none of its own. Voice › Text-to-speech names
  the kinds it can speak with.
- **Nothing else** for most characters: EldenNet finds their recordings in your own game. For somebody the game gives no
  voice, or to have another one, you can add a recording of your own.

## The first voice

1. Start your speech server, and wait until its window says that it is ready.
2. Press F5 and open Voice › Text-to-speech. Type the server's address as its window shows it, with its port.
3. Wait some seconds. Your game's recordings are read once for each version of the game, and the page says when they are
   there.
4. Press **Try it**. You hear one sentence in one of the voices there are, or the page says what is in the way.
5. That is all. The next answer is heard from where its speaker stands. **Spoken voices** turns them off again.

## Voices from your game

Voice › Voice samples lists everybody your game has recordings of. Choose somebody to see each recording with its
words and its length, and the one in use.

- EldenNet chooses one by itself: longer than 3 seconds and shorter than 10, the nearest to 8.
- **Hear** plays one. **Use** has the character speak with it from the next answer on.
- **Try it**, beside the one in use, has your speech server say a sentence with it: you hear how they will sound.
- **Back to EldenNet's choice** undoes yours.
- For a few people the page says that EldenNet isn't sure all of the recordings are theirs. Listen, and choose another
  if the voice is wrong.

The recordings in use are kept in EldenNet's own folder, so that the game's files are not read each time. Turn **Voices
from your game** off, under Text-to-speech, and they are deleted.

## Recordings of your own

A file of your own goes before those from your game. Take only a voice that is yours to use: your own, or that of
somebody who agreed. **Open the folder**, under Text-to-speech, shows where it goes.

Each is one WAV file with one voice alone: no music, no second speaker and little noise. A character sounds like the
recording you give them, so a clear one of a real person makes all the difference.

- It lasts 3 to 30 seconds, best 6 to 10, and is 5 MB at most.
- Its file bears the character's name. Capitals and accents make no difference, and a space may be written as `_`.
- What it says may go into a text file of the same name, such as `everyone.txt` beside `everyone.wav`. Some servers then
  come closer to the voice.
- `everyone.wav` is for all who have none of their own. In its place you can name one of your server's own voices, under
  Advanced.

The folder can be changed while you play. The page lists each file with whose voice it is, or what is wrong with it.

## A name said wrong

Speech servers read made-up names as they please. Write the name and how it sounds into `names.txt` in the same folder,
one to a line:

```
Wrenna = REN-ah
Old Tam = Old Tahm
```

Only the voice is told: the words on screen stay as they are. Whole names alone are changed, whatever their capitals
and accents. Try other spellings until your server says it right; a line that begins with `#` is a remark. A new line
counts from the next answer on.

## When words and voice don't come together

An answer's words wait up to two seconds for its voice, then show without it, and stay until the voice has said them. A
server that needs longer for a sentence always comes after the words. The page says how long a sentence usually takes.

A word or two alone are said together with the next sentence. A growl written out, such as "Grrr", is shown and not
spoken, for a speech server would spell it.

- The first sentence after your server starts takes longest, while it loads.
- A server that also runs other work, such as a language model, answers more slowly.

## When nobody is heard

Voice › Text-to-speech says how voices stand, in one sentence at its top. The usual reasons:

- **Spoken voices** is off, or Volume is at 0.
- The character has no voice. Voice samples says whether your game has recordings of them. A file of your own gives
  them one, and `everyone.wav` everybody.
- The server does not answer, or refuses this PC. After three failures on end EldenNet leaves it alone for half a
  minute, and characters are read meanwhile.
- Windows has no sound device to play on.

Voices keep quiet in the game's menus, on loading screens, in filmed scenes and while the game's own characters speak.
Short lines in a fight have no voice yet.

## What your server gets

The sentences a character says, one at a time, and the recording with its words. They go to the address you gave and
nowhere else, and EldenNet takes only an address on this PC or in your home network.
[Voices](doc:provider#What voices send) says it in full.

## See also

[What is sent to your provider](doc:provider) · [Privacy](doc:privacy) · [Troubleshooting](doc:troubleshooting)
