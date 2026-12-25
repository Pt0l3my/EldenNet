# How SkyrimNet speaks, and what EldenNet should take over

A read-only study of SkyrimNet 1.5.0-rc1's text files, 2026-12-25, for S17.2.a (O8, O62). No binary was opened, nothing
was run, and no network was used.

**How to read it.** FILE: read in a file, named. INFERRED: my conclusion from files. GENERAL: from general knowledge of
a public protocol or tool, to be checked against its own documents before we build on it. UNKNOWN: the text files don't
say.

**Short names for the files.**

| Name | File |
|---|---|
| FEATURES | `dev/docs/FEATURES.md`, "Speech" |
| engine files | one installation's `config/*.yaml`, one for each engine, read with every value masked, and `defaults_manifest.json` |
| dashboard | the shipped web dashboard's source map: `pages/VoiceTTS/*`, `pages/VoiceSamples*`, `characters/NpcsTab/voice/*`, `voiceeffects/*`, and its English strings |
| library | `library/skyrimnet.base/` (prompts, config, filters, voice effects) |
| API | `dev/CppAPI/PublicAPI.h`, `Source/Scripts/SkyrimNetApi.psc` |
| SN02, SN06, ER03 | our own research documents |

## 0. In short

- SkyrimNet has nine engines behind one common block of settings. The block is the useful part; the calls differ by
  engine and are in its DLL, so they can't be read.
- A line is always spoken **sentence by sentence, in order**. Subtitles go on when the voice fails.
- A voice is a 5 to 15 second recording of the game's own, with a transcript, chosen by the game's voice type.
- Elden Ring gives us better raw material than Skyrim gives SkyrimNet: a record that links each line to its speaker's
  recording and to its text. Our devkit already opens the archives. The missing piece is the sound bank and the codec.
- The voice seam our design describes is not in the code yet. It is small, but it has to be built.
- First slice: the OpenAI-compatible speech call to the player's own server, first with voices the server already has,
  then with voices made from the game's recordings.

## 1. The engines

### 1.1 What there is (FILE: FEATURES, engine files, dashboard)

| Engine | Where it runs | Its own settings, with defaults |
|---|---|---|
| PocketTTS (default) | Inside the game's process, on the CPU, GPU optional; its models download at first use, pinned by SHA-256 | layers 6 or 24, quantisation, temperature 0.7, CPU threads, GPU off, stream off |
| XTTS | A server of the player's: this PC, the home network or a rented GPU | bearer token, live cloning on, timeout 60 s |
| Zonos | The same | pitch variation 45, speaking rate 14.6, guidance 4.5, sampling, seed; timeout 15 s |
| Chatterbox | The same, on a GPU | temperature 0.8, exaggeration 0.55, guidance 0.35, seed; sample sent at 16 kHz; 19 tags with the Turbo model; timeout 30 s |
| Higgs | The same: "Higgs Audio v3 server or Gradio instance" | temperature 0.8, words a segment 60, tags on, tag propagation on, stream off, timeout 30 s |
| OpenAI-compatible | Boson.ai's cloud, or a compatible server of the player's | profile, optional key, model, speed 1, temperature 0.8, top_p 0.8, top_k 30, timeout 600 s, parallel 1 (up to 8), transcribe missing references off, Higgs tags on, freeform tags off |
| ElevenLabs | Cloud | key, model, PCM 16 kHz, voice settings, stream on, parallel 2, a cache of cloned voices |
| Inworld | Cloud | key, workspace, model, 44.1 kHz, stream on, parallel 2, a cache of cloned voices |
| Fateless | Cloud account | model, speed, parallel 6, stream on |

Also: "disabled", and a rented-GPU preset (VastAI) that starts one of three of these servers.

### 1.2 What they have in common (FILE: engine files)

Every engine's file repeats one block:

- address, language, request timeout, connect timeout 5 s, retries 1 ("on server errors"), requests at once;
- `streaming`: words before a first piece (8), words a piece (25), split at sentence ends, buffers a speaker (4),
  buffer timeout 30 s, a ratio of generation to playback (1.2), words a second (5);
- `pronunciation_dictionary`: pairs of a word and how to spell it for the voice;
- `voice_fallback`: a default male and female voice and a table by race and gender (40 rows);
- `narrative`: whether narration is spoken, and in whose voice;
- whether audio tags are on, and which are allowed.

**One interface of ours could cover** (INFERRED):

    make ready(voice: key, sample, transcript, language) -> ready, or why not
    speak(text, voice, style, format, time limit)        -> sound, in pieces or whole, or why not
    what it can do: formats, streaming, voices by name, voices from a sample, tags and their dialect, requests at once

Fallback, pronunciation, timeouts and the queue belong above that interface, once. SkyrimNet keeps them for each engine,
so a change of engine leaves the player's pronunciations behind: a flaw not to copy.

### 1.3 Which protocols can be written from public documents (GENERAL, save where marked)

| Protocol | For our own client |
|---|---|
| OpenAI's speech call (`POST /v1/audio/speech`) | **Yes, the best base.** JSON in (model, input, voice, response_format, speed), sound out, whole or in chunks. `pcm` is 24 kHz, 16-bit, mono; `wav` carries its own rate. It fits our HTTP client. |
| Its cloning | **Not standard.** The call names a voice; how a sample becomes a voice differs by server. SkyrimNet calls its own way "reusable voice registration" (FILE: the engine's description) and publishes no fields for it. UNKNOWN. |
| Gradio | **An envelope, not a speech protocol.** Upload, call, wait for an event, fetch a file; the function's name and the order of its arguments are each app's own, listed by the app itself. Good for one known app, brittle as a base. |
| The usual XTTS server | Small and public (make a voice from a file, then speak). A possible second engine; its model's licence is non-commercial and needs a reading. |
| ElevenLabs, Inworld | Public and complete, but cloud: a sample of the game's cast would leave the PC, which O62 forbids. |

Higgs itself can be reached both ways in SkyrimNet: the "Higgs" engine speaks to a Higgs server or its Gradio page; the
OpenAI-compatible engine speaks to Boson.ai's Higgs 3 or to "compatible self-hosted servers, including the SkyrimNet
audio.cpp Docker and Windows wrappers" (FILE: dashboard). So a player can keep the Higgs voice and use the better
documented door, where their server is, or can be changed to, one of those wrappers.

UNKNOWN: the exact paths and bodies SkyrimNet sends to any engine.

## 2. Voices

### 2.1 How a character gets a voice (FILE: dashboard, engine files)

1. **The character's own recording**, a WAV the player puts in a voices folder or records or uploads, under the name of
   the character's bio. Generic characters can't have one.
2. **Another voice id**, set for the character. A character can also have their own language, engine, engine for fights
   and voice effect.
3. **The game's voice type**, the normal case. Many characters share one, and the chosen sample is the type's: changing
   it changes everyone with that type.
4. **Fallback**, when the voice asked for fails: by race and gender, then the default male or female voice.
   An effect may carry a sample of its own, which replaces the reference while the effect is on (library).

### 2.2 The sample (FILE: `VoiceSamples.yaml`, dashboard; SN06)

- Taken from the game's own voice files, listed by plugin, voice type and file; made into 24 kHz WAV (SN06).
- **5 to 15 seconds** as shipped. PocketTTS uses 29 seconds at most, and its notes warn
  that a long sample can make the model go on with the sample's words.
- Marked usable or filtered, with the reason: its length, or a banned word in it (screams, music, songs, coughs, drunk
  speech). Whole voice types and plugins can be left out.
- One sample is chosen for each voice type, some seventy-five of them. Each can be heard, and tried with a test line.
- An upload is WAV, FUZ or XWM, 1 KB to 10 MB, with an optional **transcript**: required by Boson.ai, optional for the
  player's own server. Without one, speech recognition can write it (up to 20 s of sound).
- Kept: the chosen paths in the settings, custom voices in one folder. Where made voices are kept is UNKNOWN; the cloud
  engines keep a list of cloned voices and drop the least used at the account's limit.
- Two of its bugs: an old clone, kept by name, hid a new sample (issue 665), and a recording saved under one name was
  looked up by another (775). Our own advice from them: name a clone by a hash of its sample (SN06 §7.1).

### 2.3 Designed voices (FILE: dashboard)

A voice can be designed from a description, with three takes to choose from, by the three cloud engines only. A kept
take becomes an ordinary sample. This is the way to the "generated voices" of O62's note, should the owner want them.

### 2.4 The blocklist (FILE: `voice_blocklist/index.json`)

Two blocks, both for a mod with recorded voices: the Serana add-on (9,028 entries) and Ashe (2,890). Each says
`reason: actor` and points to a pack named by its hash. INFERRED: **these are recordings whose voice actors must not be
cloned**, and the packs hold hashes of the sounds, so that the block follows a recording wherever it is copied. The
packs are binary and were not opened. Consent shows in one more place: a player's own voice goes to Fateless's cloud
only after they accept a voice release, and they can withdraw it.

For us: O62 has decided on the game's own cast. Mods that add voices are the parallel case. Our reader takes the
archives only, so a mod's loose files never become samples. But one dub writes into the archives themselves (ER03
§4.2), so samples should be made only from sound archives that look like the game's own.

## 3. The text on its way to the voice

1. **One sentence at a time**, always (FILE: carry-over tags' description). Joining sentences up to a number of words is
   a setting, 0 by default. A table of abbreviations by language stops a split after "Dr." or an initial. A bug taught
   them never to split where a model's token ends (SN06, issue 318).
2. **Rules for the voice's text only** (FILE: `TtsTextFilter.yaml`, `CONTENT_ROOTS.md`): regular expressions in order of
   priority. "Subtitles and the event history keep the original text."
3. **The pronunciation dictionary**, as in "Jarl" to "Yarl", for each engine.
4. **The engine's own tidying** (FILE: PocketTTS's model file): curly quotes and dashes replaced, semicolons removed, a
   full stop added, a capital first.
5. **Audio tags** in square brackets, only where the character's engine takes them; otherwise all square brackets are
   stripped. Thoughts are never spoken.

**What the prompt says about tags** (FILE: library, `prompts/submodules/guidelines/0650_audio_tags.prompt`). It is shown
only when tags are on for this character's engine, and there are five dialects. Common to all: use only listed tags,
since any other "degrades audio or gets read aloud literally"; sparingly; the tag must fit the words; never a tag
without words. Higgs: tags of emotion, style and pace at the very start of a sentence, one of each at most; sounds such
as a laugh inside it, next to the word they colour. The catalogue holds 43 tags; the prompt offers 41, without the two
pauses.

**Carry-over** (FILE: library, `config/carry_tags_*.yaml`, twelve lists). A tag would reach only its own sentence, so
manner tags ("whispers", "angry") carry on until a sentence brings its own. Sounds are left out, so they play once.
Higgs also has a switch of its own for this.

**Not pronunciation:** `phonetic.yaml` maps letters to mouth shapes, for the lips.

## 4. The sound on its way out

| Matter | What SkyrimNet does |
|---|---|
| Streaming | Sentences are sent as they are written. Sound within a sentence arrives whole from local engines, in pieces from the cloud ones, as a setting. |
| Queue | One queue, first in, first out, and played strictly in order. Sending out of order once stalled speech for 10 to 20 s (SN02, issue 669). The next speaker is chosen early, when two items or fewer are left. |
| Where it plays | Through Skyrim's own sound engine by default, with sliders in the game's settings. The other way is "a separate device" with a position of its own: least and greatest distance, fall-off, a volume cap. |
| Loudness | Every line is brought to a target (0.1 RMS, "matched against vanilla voice lines"), with a gain of 4 at most. |
| Silence | The character's own game voice is silenced while they speak, and a generated line waits for a game line under way (SN06 §1.6). |
| Effects | A recipe is a list of stages: pitch, formant, speed, EQ, reverb, echo, chorus, tremolo, distortion, ring modulation, bit crush, whisper, gain. Eight ship. Applied to the finished sound, per character, with a preview. |
| Lips | Timed mouth shapes from two cloud engines, or another mod, or made from the text. |
| Subtitles | In the game's place or a window of its own, at the bottom or over the head. They show without a voice too. How they are timed to the sound is not stated for ordinary lines (UNKNOWN). |
| A turn's record | The API tells a turn that was played, cut after it began, or never heard: silenced, cancelled or failed before any sound. |
| Interruption | Two ways: stop now, or finish the line being spoken and drop the rest. A more urgent line may replace one still being made, before any of it is heard. Stopping when the player starts to talk is off by default. |
| Fights | One setting names another engine for characters in combat; off by default. INFERRED: a faster one, since fight lines go stale. |
| Cache | Lines are cached (dashboard, SN06's log line), but where and how long is UNKNOWN. |

Sources: `game.yaml`, `Conversation.yaml`, dashboard strings, library `voice_effects/`, API; SN02 and SN06 where named.

## 5. Failure and speed

- Timeouts by engine from 15 to 600 s; connect 5 s; one retry, on a server's error only.
- One request at a time for a player's own server, two for a cloud, six for Fateless.
- A failed voice falls back to another voice. I found **no fallback from one engine to another**.
- A line still being made after 60 s is given up, and the next may go.
- A test button sorts failures for the player: the voice, playback, the key, credit, too many requests, not found, no
  connection, timed out, the server, no sound, a bad request, a model still downloading or loading.
- The text goes on in every case.

## 6. What EldenNet should do

### 6.1 Where we stand (FILE: `src/` at 87110fc1)

- The pieces that help are built: whole sentences from the sanitiser, checked before they show; pages that commit when
  shown; cut-offs, walking away, and holding for the game's own talk within 20 m; heads and camera for every frame
  (`RenderFeed`); an HTTP client for bytes with secrets hidden; the rule on where a request may go (`base_url.hpp`); the
  `tts` allowance, which nothing reads yet.
- The voice seam is not: no `SpeechSink`, `PageTiming` or voice key exists.
- **A page is not a sentence.** A page packs several sentences, or part of a long one, and is made only when needed. The
  voice needs whole sentences early. So each page must say which sentences, or which part of one, it holds.
- The sanitiser removes everything in square brackets, so a tag can't reach a voice by that road. It would need a road
  of its own, as the Recall line has.
- The reader of the game's archives is proven: 130,397 files read the same as another tool's, and 19,201 while the game
  ran (S7.11.c, WHY§1525). It looks one folder deep, so it takes in the sound archives in `sd` (INFERRED from its code
  and from the seven archives it opened). It knows nothing of sound banks yet.

### 6.2 Take over

1. One sentence, one request; first in, first out; played strictly in order.
2. The common block of settings, held once for all engines.
3. Pronunciation and voice-only text rules, with the subtitle and the memory keeping the original. Elden Ring needs
   this more than Skyrim ("Miquella", "Siofra"). The words are ours to write, as content.
4. The sample's rules: 5 to 15 s, a transcript, usable or not and why, one chosen, a test button.
5. From their bugs: a made voice named by the hash of its sample, a character's voice by a stable id.
6. Loudness to a target, with a gain limit.
7. Two ways to stop: now, for danger, loading and walking away; at the end of the sentence, for a cut-off.
8. The plain sorting of failures, and text that never waits for a broken voice.
9. A record of what was heard, cut or unheard, for the logs.
10. Later: tags with carry-over, effects as data (spirits, helms, great foes), an engine or ready-made lines for fights.

### 6.3 Change

- **Sound output of our own**, never the game's sound engine (SN06 §7.2 calls that road the one most prone to crash).
  Mono, panned and faded from the speaker's head and the camera, to about 50 m, as the game's own voices fade (ER03
  §4.1). It can't know the game's echo or walls, so a voice sounds a little "outside" the room.
- **It plays inside the game's process**, on a thread of its own that never holds up the reader or the present thread.
  The positions are there already, and one process is simpler than two. What DESIGN rules out inside the game is the
  *making* of speech, and that stays outside. The other way, the launcher, needs the positions sent to it all the time
  and is missing when another loader starts the game. It is the fallback if the device ever makes the game unstable.
- **The game's own voices are never silenced**; we can't. Our pages already hold while a character of the game speaks
  nearby; the voice holds with them, and fades down if one starts. It is quiet in menus, loading and filmed scenes.
- **The page waits for the voice a little, never long.** Page 1 shows when its first sound is ready or after a short
  limit, whichever comes first (I suggest 1 s, to be tuned). Late sound still plays while its page is up; the hold then
  lasts to the end of the sound plus 250 ms. Shown stays "the page was drawn", so memory is unchanged.
- **Sending starts early:** as soon as a sentence passes the lint and the pager takes it, not when its page is made.
- **No borrowed voices.** Someone the game never voices shows text only, until the owner says otherwise.

### 6.4 Leave out

Speech made in the game's process, lips, a voice for the Tarnished, the narrator, cloud cloning, the rented GPU, bards.

### 6.5 Samples from the player's own copy

**The way there** (ER03 §4, WHY§24; what is not proven is marked):

1. The talk table's row gives a line's message number and its voice number. It holds 10,309 rows, all but one with a
   message. So a character's lines lead to **recordings and transcripts together**; SkyrimNet needs speech recognition
   for that.
2. The voice number names a sound event, `Play_v` and the number, hashed by a published method. LIKELY, from ER03.
3. The event is in a bank in the sound archives: `vcmain`, or one bank for each character. How the game picks the bank
   is not documented; we would index them all once.
4. The bank leads to the recording, inside the bank or in a file of its own.
5. The recording is decoded to plain sound. LIKELY Wwise's form of Vorbis; to be measured. We need a decoder of our own
   or an open one whose licence we have read. One tool named in ER03 has a licence against AI use and is out.
6. From a character's lines, choose one of 5 to 15 s, or join two or three short ones. Prefer calm, whole sentences.
   Leave out laughs, cries and fight shouts: the message text shows most of them.

**One open link:** the numbers of lines heard in play were in no text table (S7.11.d, QY53); the way to a line's text
goes on through the talk sheet (S10.1.k). The transcript depends on it. The sample doesn't, and some servers take an
empty transcript.

**Keeping it on the PC:**

- The reader hands the sound over in memory only. Its rule, "no sounds as files", stays whole.
- The sample is made when the game is loaded and the character is met, in the background, and sent only to the server
  the player chose.
- A small private store of the chosen samples would save doing it again. If the owner allows it: in EldenNet's data
  folder, wiped by one button, tied to the game's version, never in a log, report, backup or download (O258's archive
  must leave it out).
- Nothing ever goes to a public address; `base_url.hpp`'s classes make that a rule in code, not a promise.
- Our own server may keep the voices it was given. The page should say so, since we can't delete them there.

The cast is recorded in English only (GENERAL): in another language, an English speaker's voice speaks it, if it can.

## 7. The first slice

**What the player gets:** in a conversation, the character's reply is heard as it is read, from the character's place,
from the player's own server. Behind a switch, off by default. Text is unchanged when it is off or when it fails.

**Left out:** barks and fight lines, streaming within a sentence, tags, effects, other engines, speech recognition.

### 7.1 The jobs, in order

| Job | What | Needs |
|---|---|---|
| V0 | **Ask the owner's server.** A small tool on their PC sends our own test sentences: which speech call it answers, sound formats, time to first and last byte for 5, 15 and 30 words, whether two at once help, how it lists voices and takes a sample. The report holds times and yes or no, no address. | Decisions 1 and 2 |
| V1 | **The speech client**, `en-voice`: the interface of §1.2 and one engine, OpenAI-compatible. WAV and PCM, size and time limits, one retry on a server's error, one request at a time, cancelling, failures sorted. Tested against a stand-in server, fuzzed. | V0 |
| V2 | **The sound output:** a device, a queue, pan and distance, loudness, volume, mute, stop now, fade, a lost or changed device. Tested without a device by checking the mixed samples. | Decision 7 |
| V3 | **The seam in the core:** sentences sent when taken, pages that name their sentences, the wait and the hold from the sound's length, the two stops, the allowance, the record. Pure, tested with a made-up voice. | None; can go beside V1 and V2 |
| V4 | **Wiring and the page:** Voice › Text-to-speech with the switch, server, a test button with its failures in words, volume, and which of the server's voices speaks for whom; pronunciations. **First playable build.** | V1, V2, V3 |
| V5 | **The game's recordings:** banks and recordings in the devkit, the decoder, the index from character to lines, counts and lengths from the owner's PC, no sound leaving it. | Can start beside V1; independent of V4 |
| V6 | **The characters' own voices:** choosing, the transcript, making the voice ready on the server, the store, the page's "hear it" and "choose another". | V4, V5, V0's answer on samples; decisions 3 and 4 |

Then, each on its own: greetings and idle lines; lines made ready ahead for fights; tags; effects; a second engine.

V4 is worth having alone: it proves the timing, the least certain part, before the harder V5.

### 7.2 The risks

| Risk | What to do |
|---|---|
| **Delay.** Each sentence waits for the reply, then for the voice. Our target for the first page is 2.5 s on a local model; the voice adds its own time, on the same graphics card if both run on one PC. | V0 measures it first. The bounded wait. Sending early. |
| Servers differ, and taking a sample isn't standard. | V0; one named server supported first, with each server's differences held as data. |
| The recordings' codec, or a decoder's licence. | V5 starts by measuring; V4 doesn't depend on it. |
| A fault in the sound output would take the game down with it. | A small library or Windows' own; no allocation on its thread; off after one fault, for the session. |
| Voice over the game's own talk. | The hold we have; the fade. |
| A voice with a still face looks odd. | Known since v1's design (DESIGN §12: no lip movement); helms and distance help. Try it with a few characters. |
| Voice actors' rights, and what mod sites ask. | O62's statement on the mod page; nothing shipped, nothing uploaded; the page says what the voices are. |
| Two copies of a voice after a game patch. | The hash of the sample; the store tied to the version. |

### 7.3 For the owner to decide

| | Question | My recommendation |
|---|---|---|
| 1 | When? O8 says v1.5. | **Start now as a try-out, off by default, and don't let v1.0 wait for it.** V0 and V3 are cheap and tell us most. |
| 2 | Which door first: the OpenAI-compatible call, or Higgs's own page? | **OpenAI-compatible.** It is documented, many servers speak it, and Higgs can sit behind it. |
| 3 | O62 says samples stay on the player's PC. May one go to the player's own server on **another PC at home**? | **Yes, after the player says so once, to a private address only.** Never to a public one. By default this PC only. |
| 4 | May the chosen samples be kept on disk between sessions? | **Yes**, in a private store with a button to delete it, left out of every report and download. |
| 5 | Should the text wait for the voice? | **One second at most**, then the text alone. A setting later. (Two since 2026-12-25, WHY§1884.) |
| 6 | Someone the game never voices? | **Text only for now**, for everyone, as O249 says for great foes and called allies. O62's designed voices would need a cloud service or a new tool. |
| 7 | A sound library in our DLL? | **Yes: miniaudio** (public domain or MIT-0, GENERAL; SkyrimNet uses it too), after reading its licence file. The alternative is writing to Windows' own sound interface ourselves. |
| 8 | Tags such as a whisper or a laugh? | **Later.** They cost prompt space and only suit some engines. Plain sentences first. |

## 8. What our documents say today that this changes

1. **DESIGN §12, §13 and NPC §10.8** describe the voice seam as part of v1 ("`TextSink` only"). It isn't in the code.
   The roadmap moved it to S17.2.a on 2026-12-22; the design's text didn't follow.
2. **NPC §10.8** takes the hold from a page's sound, as if a page were one spoken piece. It isn't (§6.1).
3. **NPC §10.8** makes "shown" mean "its sound began". With a slow or failed voice, text and memory would wait for it.
   I suggest keeping "drawn" (§6.3).
4. **NPC §8.2** (step 4) removes square brackets, which closes the road for tags; no document says so.
5. **O62** speaks of adopting what Min's engine brings for speech; O84 (our own engine) ended that. Its generated voices
   were narrowed by O217 and O249, which leaves common speakers that the game never voices without a clear rule
   (decision 6).
6. **O62's** "stay there" and a server on another PC at home pull against each other (decision 3).
7. **PAGES §4.6.3** still says "what never comes (cloning the cast's voices)" in its body, with a later note that
   replaces it.
8. **SN06 is out of date** for 1.5.0-rc1: Piper and Kokoro are gone; PocketTTS is the default and runs on ggml, not
   ONNX. Its "phonetic overrides" are mouth shapes, not pronunciation. Its open question on the sound engine switch is
   answered: off means a separate device with its own positioning.
9. **SN06 §7.2** advises one engine on the CPU beside the HTTP one. DESIGN rules that out inside the game, so it could
   only be a separate program, later.

*Later (2026-12-25, with V1 to V4 built):* points 2 and 3 are settled as §6.3 says, in NPC §10.8; 1 there too, as a
note; 7 in PAGES §4.6.3. Point 4 stands: tags come with V6. Points 5 and 6 are O249's and O260's.

## 9. What the text files can't tell

The calls sent to each engine; how a voice is registered; where made voices and cached lines are kept, and how long; how
subtitles are timed to the sound; how long any engine takes; what the blocklist's packs hold.
