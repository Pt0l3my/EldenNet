# Voices

Characters can say their answers aloud, each with the voice your game gave them, through a speech server of your own.
This page takes you from nothing to the first spoken answer, and says what to do when nobody is heard. Without a speech
server nothing is sent and nobody speaks.

## What you need

- **A speech server**, on this PC or on another PC at home. EldenNet has none of its own. Voice › Text-to-speech names
  the kinds it can speak with.
- **Nothing else** for most characters: EldenNet finds their recordings in your own game. For somebody the game gives no
  voice, or to have another one, you can add a sound file of your own. You can have a voice too.

## The first voice

1. Start your speech server, and wait until its window says that it is ready.
2. Press F5 and open Voice › Text-to-speech. Type the server's address as its window shows it, with its port.
3. Wait some seconds. Your game's recordings are read once for each version of the game, and the page says when they are
   there.
4. Press **Try it**. You hear one sentence in one of the voices there are, or the page says what is in the way.
5. That is all. The next answer is heard from where its speaker stands. **Spoken voices** turns them off again.

## Voices from your game

Voice › Voice samples lists everybody your game has recordings of, and EldenNet's other characters too. Choose
somebody to see each recording with its words and its length, and the one in use.

- EldenNet chooses one by itself: longer than 3 seconds and shorter than 10, the nearest to 8.
- **Hear** plays one, on the PC the game runs on. **Use** has the character speak with it from the next answer on.
- **Try it**, beside the one in use, has your speech server say a sentence with it: you hear how they will sound.
  **Say it** has it say what you write there.
- **Back to EldenNet's choice** undoes yours.
- For a few people the page says that EldenNet isn't sure all of the recordings are theirs. Listen, and choose another
  if the voice is wrong.

The recordings in use are kept in EldenNet's own folder, so that the game's files are not read each time. Turn **Voices
from your game** off, under Text-to-speech, and they are deleted.

## Voice files of your own

You can give a character another voice, or one to somebody who has none. Take only a voice that is yours to use: your
own, or that of somebody who agreed. One voice alone is best: no music, no second speaker and little noise.

1. Open the dashboard in the browser on this PC. In the game's own menu there is no Add file: use the folder instead,
   as below.
2. On Voice › Voice samples, choose the character. You can do so before your game's recordings are read.
3. Drop a file on **Add file**, or press it and pick one. WAV, MP3, XWM and FUZ files work, of 32 MB each at most, and
   several at once. EldenNet turns them into what a speech server takes.
4. The page says that the file is their voice from now on, or why it can't be. The last one you add is in use.
5. Press **Try it**. You hear a sentence as they will say it.

A voice is made from a few seconds, 3 to 10 of them, and EldenNet finds the best by itself: where one person speaks on
with few pauses. Of a long file it keeps the minute around them.

- **Another part**, under The part in use, takes the next best few seconds, if the first don't sound right. **Hear**
  plays the part that is chosen.
- **What it says** may stay empty. Some servers come closer to the voice when they are told the words of that part.
  **Save the words** keeps them.
- **Use** changes between your files, and back to a recording of the game. **Back to EldenNet's choice** undoes all of
  it, and keeps your files.
- **Remove** deletes EldenNet's copy. The file you added stays where it is.
- A file marked **Can't be read** is still yours. Another program may have it open: press **Use** on it to try again.

The files are called File 1, File 2 and so on, for EldenNet keeps no names of them. A character can have 20. XWM and FUZ
files need a part of Windows that a few editions come without: the page says so then, and an MP3 or a WAV works.

**From a folder**, also while you play: each character has a folder for such files.

1. On Voice › Voice samples, choose the character and press **Open the folder**, under Your own voice files.
2. Put the file into it, and leave the character's page open.
3. EldenNet takes it by itself, and the page says so: "From the folder: File 3 is their voice from now on."

The file isn't deleted. Once it is in use it lies in the folder **taken**, beside it. One that can't be used stays where
it is, and the page says why: put a better one there, and EldenNet takes that.

## A voice for yourself

**You** stand first on Voice samples. Give yourself a voice with a file, as above, or take a character's under
**Another's voice**. Until you do, nothing of yours is said aloud.

From then on each line you send in the chat box is said aloud, and the answer shows once it has ended. The answer is
made meanwhile, so you wait little longer. In a fight no answer waits for your voice, and the key that skips a page cuts
it short. **Back to EldenNet's choice** makes you silent again.

## Files in the voices folder

There is one more folder, for all characters together: **Open the folder** under Text-to-speech shows it. Nothing is
taken out of it or changed: a recording there is used just as it is, for as long as it lies there, and has to be right
already. It goes before those from your game, and a file from Voice samples goes before it.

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

A word or two alone are said together with the next sentence. A growl written out, such as "Grrr", is shown and not
spoken, for a speech server would spell it.

- The first sentence after your server starts takes longest, while it loads.
- A server that also runs other work, such as a language model, answers more slowly.

## When nobody is heard

Voice › Text-to-speech says how voices stand, in one sentence at its top. The usual reasons:

- **Spoken voices** is off, or Volume is at 0.
- The character has no voice. Voice samples says whether your game has recordings of them. A file of your own gives
  them one, and `everyone.wav` everybody but you.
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
