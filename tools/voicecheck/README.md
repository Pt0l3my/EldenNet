# Voice check

Asks a speech server of your own which calls it takes and how fast it speaks, so that EldenNet's voices (O260) are
built for what is really there. It takes about two minutes.

1. Start the speech server that SkyrimNet uses, and close Skyrim if it runs.
2. Double-click `Voice check.cmd`.
3. Type the server's address: SkyrimNet's page for its voices shows it. It looks like `http://localhost:7860`.
4. Send back `results\voice-check.json`. The sounds beside it are for your own ears.

**What it does.** It looks for the paths that such servers have, then has three sentences of our own spoken a few times
each, whole and in pieces, one at a time and two at once. It then hands over a sample of a voice, in the ways that such
servers know, and listens whether the sentence is spoken with it. `sample.wav` is a made-up voice (made with eSpeak NG,
which says the words of `sample.txt`). To hear it with another, put `my-sample.wav`, 5 to 15 seconds, and its words as
`my-sample.txt` beside it.

**What it keeps to itself.** It talks to this one server and to nothing else, and refuses an address on the internet.
The report holds times, sizes, counts and yes or no: no address, and no name of a voice, a file, a model or a PC. A
sample handed over with the upload call of `/v1/audio/voices` is deleted from the server again. A server that takes
SkyrimNet's calls keeps it, as `voice-check-….wav`; delete it there if you like.

**The two kinds it knows.** Servers with the call `POST /v1/audio/speech` (audio.cpp, vLLM-Omni, SGLang-Omni and many
others), and the page with the function `generate_audio` that the Higgs servers made for SkyrimNet put before their
engine; behind a proxy that takes SkyrimNet's calls without a page of its own, as PandorumLLM's Proxy TTS, it is known
by its upload call.

Tests, with stand-in servers: `python3 -m unittest discover -s tests`. Standard library only; MIT, as EldenNet is.
