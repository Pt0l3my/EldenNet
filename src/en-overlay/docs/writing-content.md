# Writing content

EldenNet's characters speak from content: their profiles, the instructions to the model, the word lists its checks
use. You can add your own notes on a character, turn characters off, and replace EldenNet's files with your own. This
page gives the file names, keys and limits this version reads. Its examples are invented.

## Where your files go

Your files go in the overrides folder, `%APPDATA%\EldenNet\overrides`. Make it if it is not there. Inside it, a file
takes the same path as EldenNet's own file of the same kind:

- a file of yours replaces EldenNet's file of the same path whole: nothing of EldenNet's version is kept, so a
  replacement must be complete;
- a file of a path EldenNet does not have is added;
- `disable.toml`, at the folder's top, turns EldenNet's own content off.

In this version EldenNet's own content is built into `eldennet.dll`.

| What | Limit |
|---|---|
| Files read | .toml, .md and .j2 files; others are passed over |
| Size of a file | 64 KB; a character's profile or knowledge file 16 KB; your notes on a character 8 KB |
| Number of files | 256; any more are not read |
| Folders | Up to four levels inside the overrides folder |
| Links to other folders or files | Never followed |

## When EldenNet reads them

EldenNet reads the overrides folder when the game starts, and again each time something in it changes while the game
runs, whether you wrote the file by hand or the profile editor did. It waits half a second after the last change, so
that a program has time to finish writing, and takes the files once no conversation is open: the next one uses them.
Content packs lists each load under **Reloads**.

## Checking your files

Every file is read strictly: a key EldenNet does not know, a value of the wrong kind, or one past its limit is an
error. What happens then depends on the file:

- An error in your notes on a character refuses that file alone. The character keeps EldenNet's profile. So does an
  error in a character of your own, or in your words on yourself: that file alone is left out. If the file loaded
  earlier in the session, that earlier version stays in use until the file is mended.
- An error in any other file refuses the whole load. If EldenNet had loaded its content earlier in the session, that
  stays in use; at the start of the game, no content is in use, and no character speaks.
- A warning loads the file, and names what to improve.

**Content packs** shows each of your files as Loaded, Refused, "Refused: the earlier version stays in use", "Not loaded:
another file was refused" or "Not read", with a row for each problem, its line and its words. In game, the first problem
shows as a notice naming its file, key and line. Neither ever shows a value of your file.

## Your notes on a character

Your notes are a layer over EldenNet's profile of a character: four fields, each of which you may leave to EldenNet.

| Field | What it is | Limit |
|---|---|---|
| instructions | Notes on how the character speaks and behaves, last in their voice | 35 words and 210 characters |
| subjects | What they like to talk about, in place of EldenNet's list | 8 at most, each 10 words and 50 characters |
| register | Their way of speaking: one of the five below | One choice |
| reply_words_max | A limit of their own on the longest reply, in words. Left out, everybody's counts | 10 to 80 |

The five ways of speaking, as the editor names them: `archaic-regal` (Old and stately), `formal` (Formal and
measured), `colloquial` (Everyday, old idiom), `broken` (Broken, in fragments) and `chant` (Chanting, in
refrains).

### In the profile editor

On **Characters › Named NPCs**, choose a character, then fill in **Your notes**. **Check** shows any problem, and
**Save** writes the file. Each save keeps the previous file beside it, ending `.bak`: **Restore** brings it back, and
**Reset** returns the character to EldenNet's profile. **Draft with AI** turns rough notes of yours, up to 400
characters, into a draft beside your fields, on your click alone and at most 20 times a session; nothing is saved
until you save. A draft goes to your provider: see
[What a profile draft sends](doc:provider#What a profile draft sends).

A type of fighter takes notes too: on **Characters › NPC types**, choose the type, then the tab **Your notes**. A
model reads them when it writes lines for that type, so what they say changes as new lines are written; the lines
EldenNet ships for them stay as they are. In place of the longest reply, a type has its longest line, 6 to 12 words.

If EldenNet's profile of the character has changed since you saved, the editor says so. A file written by a newer
EldenNet is shown, and locked.

### A character of your own

Once you have met somebody whom EldenNet has no profile for, they are in the same list, under **People you have met**,
by the name the game gives them, with "Not written yet" beside it. A soldier has no name there, and somebody you only
ever fought is not offered. Under **Your notes**, write who they are, said to them: "You cut reeds by the lake, as
your mother did." That field alone must be there; the others are how they look, what others call them, their temper,
the rhythm of their speech, the words they choose, what they know, what they learn later and what they like to talk
about. **Save**, and you can talk with them. [Writing your own character](doc:writing-character) goes through them one
by one, with an example.

They are recognised by where and as whom you met them. If you find the same person somewhere else, the page says so:
save again, and they keep your profile there too. **Reset** takes your character away, and the file with it.

### Yourself, as others see you

**You, the Tarnished** stand first in the same list. Under **Your notes**, write who you appear to be, in up to 60
words, and how you look, in up to 40: "A wanderer who talks little and pays in full." Write only what a stranger would
see, for everyone you talk with sees you so, from the first meeting on. It is no place for your name, your past or your
deeds: people learn those from you, or from the news. While both fields are empty, nobody is told how you look.

### By hand

The editor writes `layers/persona-<id>.toml` in the overrides folder, where `<id>` is the character's id; you may
write the same file yourself. An invented example:

```
schema = 1
target = "persona:example"
rev = 1
instructions = "Speaks slowly and kindly, and laughs at her own jokes before she reaches the end of them."
subjects = ["the river in flood", "knots, and the rope that holds them", "travellers who never pay the toll"]
register = "colloquial"
reply_words_max = 30
```

Everybody's limit is Longest reply under Behaviour › Conversation, 60 words as shipped. On the page, `reply_words_max`
is the number beside the switch "A limit of their own", which is off until you turn it on.

For a type of fighter, the file is `layers/card-<id>.toml`, its target is `card:<id>`, and `bark_words_max` stands in
`reply_words_max`'s place.

A character of your own is `characters/<id>.toml`, and holds the whole of them. Its `id` and its `seen` are the game's
own numbers for somebody, which only a meeting gives you, so let the editor write the first one. What they learn later
stands at its end, a `[[knows_when]]` for each truth, with its `text` and its `when`. The editor writes the `when`: a
turn that EldenNet does not have leaves that one truth out, and the rest of the character stays.

Your words on yourself are in `tarnished.toml`, at the overrides folder's top:

```
schema = 1
rev = 1

[public]
summary = "A wanderer who talks little and pays in full."
appearance = "Tall, in a patched grey cloak."
```

`schema` is 1, `target` names the character's id, and `rev` is a number the editor raises at each save. The editor
also writes `base_hash`, which tells it whether EldenNet's profile has changed since, and `drafted`, once you have
taken a draft.

## Turning content off

`disable.toml`, at the top of the overrides folder, turns EldenNet's own characters and types of fighter off by id. A
character turned off says nothing. Fighters of a type turned off count as the next type that fits them, if there is
one. An invented example:

```
personas = ["example"]
```

`personas` turns off a character with a story of their own, `characters` one who has a profile alone, and `cards` a type
of fighter. An id that names nobody draws a warning, and nothing else. The lists `kb`, `triggers` and `rules` are
accepted too, but in this version they turn nothing off and draw a warning. An id has at most 64 characters. Content
packs lists what the file turned off under **Turned off**.

## What characters know

What a character knows beyond their profile is in knowledge files: a file of their own, `knowledge/npcs/<id>.toml`,
and the library, `knowledge/lore/<category>/<subcategory>.toml`, whose entries reach a character only where their own
file links to them. The library's categories are `places`, `peoples`, `figures`, `history`, `powers`, `beasts`,
`things` and `customs`. A knowledge file in your overrides folder is read like any other file of yours:

- it replaces EldenNet's file of the same path whole, or is added beside EldenNet's;
- it is checked as strictly as EldenNet's own files are when they load, and an error in it refuses the whole load;
- a character's own file is not read if EldenNet has no profile of the character, or if `disable.toml` turned them
  off, and nothing says so.

Before a release, EldenNet's own knowledge files also pass checks of their wording and their spoilers, and each is
reviewed. Yours are not put through those checks and need no review. This page does not describe the files' keys.

## Writing well

- Write in your own words, never the game's text.
- Describe what a character does, not the effect: "answers a question with a question" rather than "mysterious".
- Never quote a sample line in your notes: a model tends to repeat it word for word. Describe the manner instead.
- Write each subject as a short phrase, not a sentence, a question or an instruction.
- Keep notes short. A character's voice has a fixed room in each request, and long notes are warned about.
- Never write `{{`, `{%` or `{#` in a field: they are errors.

## Not in this version

- **Cards of your own** for new kinds of fighter: EldenNet reads your notes on the kinds it has, and no new ones.
- **Event rules**: EldenNet's rules for what happens in the game are built in, and none is read from your overrides
  folder.

## See also

[Spoilers: how EldenNet keeps them](doc:spoilers) · [What is sent to your provider](doc:provider) ·
[Troubleshooting](doc:troubleshooting)
