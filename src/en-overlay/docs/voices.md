# Voices

Characters can say their answers aloud, each with the voice your game gave them, through a speech server of your own.
This page takes you from nothing to the first spoken answer, and says what to do when nobody is heard. Without a speech
server nothing is sent and nobody speaks.

## What you need

- **A speech server**, on this PC or on another PC at home. EldenNet has none of its own. Voice › Text-to-speech names
  the kinds it can speak with.
- **Nothing else** for most characters: EldenNet finds their recordings in your own game. For somebody the game gives no
  voice, or to have another one, you can add a custom voice. You can have a voice too.

## The first voice

1. Start your speech server, and wait until its window says that it is ready.
2. Press F5 and open Voice › Text-to-speech. Type the server's address as its window shows it, with its port.
3. Wait some seconds. Your game's recordings are read once for each version of the game, and the page says when they are
   there.
4. Press **Try it**. You hear one sentence in one of the voices there are, or the page says what is in the way.
5. That is all. The next answer is heard from where its speaker stands. **Spoken voices** turns them off again.

## Voices from your game

Voice › Voice samples lists everybody your game has recordings of, and EldenNet's other characters too. Choose
somebody to see each recording with its words and its length, and the one in use. Many are listed by the name of a
first meeting, or by how they look, until your game has told you their name: **Find a character** knows that name too.

- EldenNet chooses one by itself: longer than 3 seconds and shorter than 10, near 8, and not said too slowly. From a
  very slow one some speech models miss the end of a sentence, and the voice comes seconds late.
- Where that keeps happening with one it chose, it takes another. What you chose stays.
- **Hear** plays one, on the PC the game runs on. **Use** has the character speak with it from the next answer on.
- **Try it**, beside the one in use, has your speech server say a sentence with it: you hear how they will sound.
  **Say it**, under How it sounds, has it say what you write there.
- **Back to EldenNet's choice** undoes yours.
- For a few people the page says that EldenNet isn't sure all of the recordings are theirs. Listen, and choose another
  if the voice is wrong.

The recordings in use are kept in EldenNet's own folder, so that the game's files are not read each time. Turn **Voices
from your game** off, under Text-to-speech, and they are deleted.

## Custom voices

You can bring voices of your own, and give each to any character, to several, or to yourself. Take only a voice that is
yours to use: your own, or that of somebody who agreed. One voice alone in a file is best: no music, no second speaker
and little noise.

**Add them** on Voice › Custom voice samples:

1. Open the dashboard in the browser on this PC. In the game's own menu there is no Add file: use the folder instead,
   as below.
2. Drop files on **Add file**, or press it and pick them. WAV, MP3, OGG, XWM and FUZ files work, of 32 MB each at most,
   and several at once. EldenNet turns them into what a speech server takes.
3. Each stands in the list by its file's name, with whoever speaks with it, or the page says why it can't be used.

A voice is made from a few seconds, 3 to 10 of them, and EldenNet finds the best by itself: where one person speaks on
with few pauses. Of a long file it keeps the minute around them.

- **Hear** plays the part that is used.
- **Another part** takes the next best few seconds, if the first don't sound right. It is there where the file has more
  than one.
- **Remove** deletes EldenNet's copy from this PC, and whoever spoke with it has their own voice again. The file you
  added stays where it is.

**Give one to a character** on Voice › Voice samples:

1. Choose the character. You can do so before your game's recordings are read.
2. Press **Choose a voice**, under Custom voice sample. Pick one from the list and press OK.
3. Press **Try it**. You hear a sentence as they will say it.

While its switch is on, the custom voice is the only one they speak with. Turn it off, and they have their own again,
with yours still at hand. **Remove** there takes it off this character alone: it stays in your list.

**What it says** may stay empty. Some servers come closer to the voice when they are told the words of the part in use.
**Save the words** keeps them.

Whatever your file is called, your speech server gets it under the character's name, such as `Lantern Keeper.wav`, and
your own voice as `Tarnished.wav`. Some servers keep each voice they were given and go on using that copy. If a
character still speaks with the old voice after you chose another, delete the copy with that name on your server.

A voice marked **Can't be read** is still yours. Another program may have its file open: turn it off and on again to
try once more. EldenNet keeps up to 200 voices. XWM and FUZ files need a part of Windows that a few editions come
without: the page says so then, and an MP3 or a WAV works. An OGG file is read when it holds Vorbis sound, as most do,
not Opus.

**From a folder**, also while you play:

1. On Voice › Custom voice samples, press **Open the folder**.
2. Put the files into it, and leave the page open.
3. EldenNet takes them by itself, one after another, and the page says so: "From the folder: Added as “Old Tam”."

The file isn't deleted. Once its voice is kept it lies in the folder **taken**, beside it. One that can't be used stays
where it is, and the page says why: put a better one there, and EldenNet takes that.

## A voice for yourself

**You** stand first on Voice samples. Give yourself a custom voice, as above, or take a character's under **Another's
voice**. Until you do, nothing of yours is said aloud.

From then on each line you send in the chat box is said aloud, and the answer shows once it has ended. The answer is
made meanwhile, so you wait little longer. An entry you choose from a character's menu is said too, unless it opens
goods or another page of the game's. In a fight no answer waits for your voice, and the key that skips a page cuts it
short. **Back to EldenNet's choice** makes you silent again.

## Files in the voices folder

There is one more folder, for recordings that are ready to use: **Open the folder** under Text-to-speech shows it.
Nothing is taken out of it or changed: a recording there is used just as it is, for as long as it lies there, and has to
be right already. It goes before those from your game, and a custom voice that is on goes before it.

- It is one WAV file of 3 to 30 seconds, best 6 to 10, and 5 MB at most. All of it is used, so choose the part
  yourself.
- Its file bears the character's name. Capitals and accents make no difference, and a space may be written as `_`.
- What it says may go into a text file of the same name, such as `everyone.txt` beside `everyone.wav`.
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
and accents. A line that begins with `#` is a remark, and a new line counts from the next answer on.

To find a spelling that your server says right, choose a character under Voice › Voice samples, write the spelling under
**Or words of your own** and press **Say it**, until you like what you hear. Then write that one into the file.

## When words and voice don't come together

An answer's words wait up to two seconds for its voice, then show without it, and stay until the voice has said them. A
server that needs longer for a sentence always comes after the words. The page says how long a sentence usually takes.

Somebody who speaks up on their own, such as a greeting or a thought, waits for their voice up to twenty seconds, for
nobody knows yet that they are about to. An answer to someone else is never late for the sake of its voice.

When the server fails at a sentence, EldenNet asks it for the same sentence once more.

A word or two alone are said together with the next sentence. A growl written out, such as "Grrr", is shown and not
spoken, for a speech server would spell it.

- The first sentence after your server starts takes longest, while it loads.
- A server that also runs other work, such as a language model, answers more slowly.

## When nobody is heard

Voice › Text-to-speech says how voices stand, in one sentence at its top. The usual reasons:

- **Spoken voices** is off, or Volume is at 0.
- The character has no voice. Voice samples says whether your game has recordings of them. A custom voice gives them
  one, and `everyone.wav` everybody but you.
- The server does not answer, or refuses this PC. After three failures on end EldenNet leaves it alone for half a
  minute, and characters are read meanwhile.
- Windows has no sound device to play on.

Voices keep quiet in the game's menus, on loading screens, in filmed scenes and while the game's own characters speak.
Short lines in a fight have no voice yet.

## What your server gets

The sentences a character says, one at a time, and the few seconds of sound their voice is made from, with the words.
Once you have a voice yourself, the lines you send too. They go to the address you gave and nowhere else, and EldenNet
takes only an address on this PC or in your home network.
[Voices](doc:provider#What voices send) says it in full.

## See also

[What is sent to your provider](doc:provider) · [Privacy](doc:privacy) · [Troubleshooting](doc:troubleshooting)
