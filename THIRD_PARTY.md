# Third-party components and credits

## Design credit

EldenNet's engine follows the logic and structure of SkyrimNet, whose author, Min, permits EldenNet to build on it
(docs/DECISIONS.md, O53 and O84). EldenNet is not SkyrimNet, and contains none of SkyrimNet's code, prompts or
content.

## Header-only libraries

inja and doctest are vendored unmodified in `third_party/`, each with its licence file beside it. nlohmann/json and
toml++ are downloaded at configure time from their original projects, with their licence files, pinned by SHA-256
(`CMakeLists.txt`), into the build tree; release packages carry every licence file. Dear ImGui's core is downloaded the
same way, in the Windows builds alone, at the very pin GraceUI uses; GraceUI's `graceui-sys` headers are vendored, each
checked against its SHA-256 when the build is configured.

| Library | Version | Licence | Use |
|---|---|---|---|
| [inja](https://github.com/pantor/inja) | 3.4.0 | MIT (`third_party/inja/LICENSE`) | Prompt templates (en-prompt) |
| [nlohmann/json](https://github.com/nlohmann/json) | 3.11.3 | MIT (downloaded with it) | JSON for templates and requests |
| [toml++](https://github.com/marzer/tomlplusplus) | 3.4.0 | MIT (downloaded with it) | Configuration files (en-llm); gal/'s files (en-gal, built there with `TOML_EXCEPTIONS=0`) |
| [doctest](https://github.com/doctest/doctest) | 2.4.11 | MIT (`third_party/doctest/LICENSE.txt`) | Unit tests only; never shipped |
| [Dear ImGui](https://github.com/ocornut/imgui) | 1.93.0 (tag v1.93.0, commit `c1aaac65e896a45f81f47a4d68f9959e0f86c859`; each file's SHA-256 in `CMakeLists.txt`, GraceUI's own pins) | MIT (`LICENSE.txt`, downloaded with it) | The F11 view's frames (en-overlay): the core alone (`imgui.cpp`, `imgui_draw.cpp`, `imgui_tables.cpp`, `imgui_widgets.cpp` and their headers), headless, with GraceUI's `gu_imgui_core` definitions; no backend (DESIGN O25, GraceUI D156) |
| GraceUI's `graceui-sys` and ABI header | GraceUI `main` at `52fe6e3`, GraceUI 0.2.192, protocol 1.44, ABI 1.26 (D169 to D516; it contains `3f1352b`, D164, D165, `c781a85`, D170, `4040b19`, D350, `16d1084`, G46, and `5930c8f`, D369), `graceui_test.h` included, the commit GraceUI itself is pinned at; ABI 1.16's desktop of windows declared, not used | MIT (`third_party/graceui-sys/LICENSE`, GraceUI's) | `graceui.h`, `graceui_sys.h`, `graceui_sys.hpp` and `graceui_imgui.hpp`: en-overlay's connection to GraceUI (part 12) and EldenNet's space (its pages, S11.4.a); `graceui_test.h`, the test build's exports, read by the fake game in the tests alone. All five vendored unmodified from the one commit, each checked against its SHA-256 at configure time (`CMakeLists.txt`) |

## SQLite

- **SQLite 3.54.1** (O146; MEM §8.5): its amalgamation, `sqlite-amalgamation-3540100.zip`, downloaded at configure
  time from SQLite's own site (`https://www.sqlite.org/2026/`), checked by the SHA3-256 its download page publishes
  (`92281c86e2957f9b9305890f9ac04204caa7b677cc868dc326d942689df28e30`) and our SHA-256 of the verified file
  (`0a9c8e34352dad46006aa82836d5383bff9dc6bc9ce5a60553c05aa30e6ad1f9`), into the build tree; only `sqlite3.c` and
  `sqlite3.h` are kept (`cmake/sqlite.cmake`). Compiled as a C target of its own, its warnings off, with FTS5 and
  the options `cmake/sqlite.cmake` lists. en-store alone links it, through its C API (ARCH §2.3), and since v0.3 it
  ships inside eldennet.dll with en-store (T9), its Windows VFS's imports reviewed in
  `src/eldennet/tests/imports.allow`.
- Licence: public domain. Its authors dedicated the code to the public domain (https://www.sqlite.org/copyright.html,
  and the blessing in the source's header in place of a legal notice), read on 2026-11-27, with no clause on AI use.
  It needs no notice; it is credited here.

## The search model

- **bge-small-en-v1.5** (O284; proposal 0023), by the Beijing Academy of Artificial Intelligence: the weights and the word
  list of [its own page](https://huggingface.co/BAAI/bge-small-en-v1.5) at revision
  `5c38ec7c405ec4b44b94cc5a9bb96e735b38267a`, fetched when a build is configured and checked by SHA-256:
  `model.safetensors` `3c9f31665447c8911517620762200d2245a2518d6e7208acc78cd9db317e21ad`, `tokenizer.json`
  `d241a60d5e8f04cc1b2b3e9ef7a4921b27bf526d9f6050ab90f9267a1f9e5c66` (`cmake/search_model.cmake`). Changed:
  `tools/recall/make_model.py` writes its numbers with one byte each, in a file of our own form, which ships as
  `EldenNet\search.model` and is checked by its SHA-256 as well. No weight is in this repository.
- Use: en-recall reads it, our own code, to find which of a character's memories a line is about, on the player's PC.
- Licence: MIT, as its page says, read on 2026-12-27, with no clause on AI use; the text is the one of its authors'
  [FlagEmbedding](https://github.com/FlagOpen/FlagEmbedding) (`third_party/bge-small/LICENSE`), and goes with every
  package.

## libogg and libvorbis

- **libogg 1.3.5 and libvorbis 1.3.7** (proposals 0013 §21 and 0022), by the Xiph.Org Foundation: the sources of their own
  releases (`https://github.com/xiph/ogg` and `https://github.com/xiph/vorbis`), downloaded at configure time into the
  build tree and checked by SHA-256: `libogg-1.3.5.tar.xz` `c4d91be36fc8e54deae7575241e03f4211eb102afb3fc0775fbbc1b740016705`,
  `libvorbis-1.3.7.tar.xz` `b33cc4934322bcbf6efcbacf49e3ca01aadbea4114ec9589d1b1e9d20f72954b` (`cmake/vorbis.cmake`).
  Compiled unmodified as a C target of their own, their warnings off: libogg whole, of libvorbis all but the
  encoder's set-up, which only the tests' programs link, to make recordings of their own.
- Use: the devkit's decoder of the voices in the player's own game (`en_devkit_sound`, `devkit/vorbis`) and of the OGG
  files that a player hands in for a voice (`en_devkit_voice_files`), for the devkit's own process. `eldennet.dll`, the
  dashboard and DataPiler's library never link them: the configuration stops otherwise.
- Licence: BSD with three clauses, each archive's `COPYING`, read on 2026-12-25, with no clause on AI use. A program that
  holds them comes with both texts.
- How the game's sound engine packs a Vorbis recording is known from the descriptions in
  [ww2ogg](https://github.com/hcs64/ww2ogg) (Adam Gashlin, BSD-3) and
  [vgmstream](https://github.com/vgmstream/vgmstream) (ISC). None of their code is here.

## dr_mp3

- **dr_mp3 0.7.4** (proposal 0022), by David Reid, with the decoding of
  [minimp3](https://github.com/lieff/minimp3) in it: `dr_mp3.h` of [dr_libs](https://github.com/mackron/dr_libs) at the
  release's commit `aec2dd20667f54acfdb66031217df6d240f56c52`, downloaded at configure time into the build tree and
  checked by SHA-256 (`f5c8020eeebb79877184432efdd2651f24869f5bb8f379d45450fd0aed1ee915`), with its `LICENSE`
  (`dd1c647e6f767f8ff4b2dfae0fed314726600a01e0cf1ef556afddd5fa96ff15`; `cmake/mp3.cmake`). Compiled unmodified, its
  warnings off, behind a small C file of ours that lets its decoding of one frame out (`devkit/mp3`).
- Use: the MP3 files that a player hands in for a voice, read in the devkit's own process (`en_devkit_voice_files`).
  `eldennet.dll`, the dashboard and DataPiler's library never link it: the configuration stops otherwise.
- Licence: the public domain (Unlicense) or MIT No Attribution, as one chooses; minimp3 is in the public domain (CC0).
  Both read on 2026-12-26, with no clause on AI use. Neither asks for a notice; a program that holds it comes with the
  text all the same.

## Bekko Embedding v1 a25m (not shipped)

[bekko-embedding-v1-a25m](https://huggingface.co/hotchpotch/bekko-embedding-v1-a25m) by hotchpotch, MIT: the bigger
search model (O284). EldenNet holds none of it. Where the player picks it on Behaviour › Awareness, the DLL fetches
`bekko-embedding-v1-a25m-Q8_0.gguf` from the author's page
[hotchpotch/bekko-embedding-v1-a25m-GGUF](https://huggingface.co/hotchpotch/bekko-embedding-v1-a25m-GGUF) at revision
`e66a79ccc629ecce20a9c54c55bf3d5a8d7a4b13`, 137,000,384 bytes, held to SHA-256
`f905325002c0ac60729f0abefaf5ea515a8e233f74fe07445ec2a613b5694795` (`src/eldennet/src/search_model.cpp`), and reads it
with code of its own (`src/en-recall`). `tests/fixtures/recall/bekko-embedding-v1-a25m.json` holds the published net's
numbers for a few invented lines.

## System libraries (not vendored)

| Library | Licence | Use |
|---|---|---|
| [libcurl](https://curl.se/libcurl/) | curl (MIT-style) | HTTP on Linux and test builds |
| WinHTTP | Part of Windows | HTTP on Windows: the system directory's own `winhttp.dll`, loaded by its full path at run time, never imported or shipped |

## Build tools and toolchain parts (not vendored)

| Component | Version | Licence | Use |
|---|---|---|---|
| MSVC CRT and Windows SDK, through xwin | CRT 14.43.17.13 (MSVC 14.43.34808), SDK 10.0.26100 (`cmake/xwin.lock`) | Microsoft's, accepted through xwin; never committed | The clang-cl build: the static CRT (`/MT`) linked into each Windows binary, and the SDK's headers and import libraries |
| [xwin](https://github.com/Jake-Shadle/xwin) | 0.10.0 | MIT OR Apache-2.0 | Downloads and splats the CRT and SDK; a build tool, never linked or shipped |
| LLVM's compiler-rt: the sanitizers' and libFuzzer's runtimes | 18.1.3 (Ubuntu's `libclang-rt-18-dev`) | Apache-2.0 WITH LLVM-exception | Linked into the sanitizer and fuzz builds' programs only; never shipped |

Each licence was read before adoption, and none carries a clause on AI use. Dear ImGui 1.93.0's `LICENSE.txt` (its
SHA-256 above) and GraceUI's `LICENSE` were read on 2026-11-20: MIT, with no such clause.

## Test data from other projects (never shipped)

- **BLAKE3's test vectors**, from [BLAKE3](https://github.com/BLAKE3-team/BLAKE3) at tag 1.8.2,
  `test_vectors/test_vectors.json` (SHA-256 `dcb91ea8accc77e6d6e632af7cdc1a99a9f3ae78cf648da595c7d064db32f624`):
  the first 32 bytes of the `hash`, `keyed_hash` and `derive_key` outputs of 16 of its cases, and the cases' key and
  context string. Licence: CC0 1.0, or Apache 2.0, or Apache 2.0 with LLVM exceptions, at the user's choice (its
  README's "Licenses"), read on 2026-11-27, with no clause on AI use. `src/en-proto/tests/test_blake3.cpp` checks our
  own BLAKE3 against them; only the numbers the tests need are copied, and no code.
