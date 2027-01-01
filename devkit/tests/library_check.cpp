// Loads the devkit's library as another program does, reads one text binder, one map's places, every sheet's masks or
// one tile twice, lets go of it, and says what it met in numbers. A line a call:
//   library_check <library> <executable> <language> <binder> <layer> [stop after so many]
//   library_check <library> <executable> places <map> <types> [stop after so many]
//   library_check <library> <executable> masks 0 0 [stop after so many]
//   library_check <library> <executable> tile <sheet, level, column and row, as 1 02 03 04 05> <pieces> [shrink] [what]
//   library_check <library> <executable> heights <sheet> <level> <a map to put on it, or 0>
//   library_check <library> <executable> cave <map> <room for so many cells>
//   library_check <library> <executable> fights <map> 0 [stop after so many]
//   library_check <library> <executable> flags <map> <a flag> [stop after so many]
//   library_check <library> <executable> bodies <map> <a character's row> [stop after so many]
//   library_check <library> <executable> switches <map> <a body's number> [stop after so many]
//   library_check <library> <executable> movements <a character> <a movement> [stop after so many]
//   library_check <library> <executable> turnings <a character> <a movement> [stop after so many]
//   library_check <library> <executable> plays <map> <a body's number> [stop after so many]
//   library_check <library> <executable> talks <map> <a flag> [stop after so many]
//   library_check <library> <executable> sets <map> <a flag> [stop after so many]
//   library_check <library> <executable> talk_flags <map> <a talk's number> [stop after so many]
//   library_check <library> <executable> forms <kind> <packs> [stop after so many]
//   library_check <library> <executable> count <talks, voices, speakers, models or colours> <a map, or how many> [stop after so many]
//   library_check <library> <executable> threads <map> <so many>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "eldennet_devkit.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#else
#include <dlfcn.h>
#endif

namespace {

struct Seen {
  std::uint64_t sum = 14695981039346656037ull, calls = 0, stop_after = 0;
  void add(const void* data, std::size_t bytes) {
    for (std::size_t i = 0; i < bytes; ++i) sum = (sum ^ static_cast<const unsigned char*>(data)[i]) * 1099511628211ull;
  }
};

std::int32_t take(void* context, std::uint32_t table, std::int32_t number, const char* text, std::uint32_t bytes) {
  Seen& s = *static_cast<Seen*>(context);
  const std::uint32_t head[4] = {table, static_cast<std::uint32_t>(number), text != nullptr ? 1u : 0u, bytes};
  s.add(head, sizeof head);
  s.add(text, bytes);
  return ++s.calls == s.stop_after ? 1 : 0;
}

std::int32_t take_place(void* context, const en_dk_place* place) {
  Seen& s = *static_cast<Seen*>(context);
  s.add(place, sizeof *place);  // it has no gaps: twelve numbers of four bytes
  return ++s.calls == s.stop_after ? 1 : 0;
}
static_assert(sizeof(en_dk_place) == 48);

std::int32_t take_mask(void* context, const en_dk_mask* mask) {
  Seen& s = *static_cast<Seen*>(context);
  s.add(mask, sizeof *mask);
  return ++s.calls == s.stop_after ? 1 : 0;
}
static_assert(sizeof(en_dk_mask) == 24);

std::int32_t take_form(void* context, const en_dk_form* form) {
  Seen& s = *static_cast<Seen*>(context);
  s.add(form, sizeof *form);
  return ++s.calls == s.stop_after ? 1 : 0;
}
static_assert(sizeof(en_dk_form) == 24 && sizeof(en_dk_form_count) == 64);

std::int32_t take_fight(void* context, const en_dk_fight* fight) {
  Seen& s = *static_cast<Seen*>(context);
  s.add(fight, sizeof *fight);
  return ++s.calls == s.stop_after ? 1 : 0;
}
static_assert(sizeof(en_dk_fight) == 24);

std::int32_t take_flag(void* context, const en_dk_flag* flag) {
  Seen& s = *static_cast<Seen*>(context);
  s.add(flag, sizeof *flag);
  return ++s.calls == s.stop_after ? 1 : 0;
}
static_assert(sizeof(en_dk_flag) == 28);

std::int32_t take_body(void* context, const en_dk_body* body) {
  Seen& s = *static_cast<Seen*>(context);
  s.add(body, sizeof *body);
  return ++s.calls == s.stop_after ? 1 : 0;
}
static_assert(sizeof(en_dk_body) == 44);

std::int32_t take_switch(void* context, const en_dk_switch* change) {
  Seen& s = *static_cast<Seen*>(context);
  s.add(change, sizeof *change);
  return ++s.calls == s.stop_after ? 1 : 0;
}
std::int32_t take_movement(void* context, const en_dk_movement* movement) {
  Seen& s = *static_cast<Seen*>(context);
  s.add(movement, sizeof *movement);  // numbers of four bytes, and so are the next
  return ++s.calls == s.stop_after ? 1 : 0;
}
std::int32_t take_turning(void* context, const en_dk_turning* turning) {
  Seen& s = *static_cast<Seen*>(context);
  s.add(turning, sizeof *turning);
  return ++s.calls == s.stop_after ? 1 : 0;
}
std::int32_t take_play(void* context, const en_dk_play* play) {
  Seen& s = *static_cast<Seen*>(context);
  s.add(play, sizeof *play);
  return ++s.calls == s.stop_after ? 1 : 0;
}
static_assert(sizeof(en_dk_switch) == 120);

std::int32_t take_talk(void* context, const en_dk_talk* step) {
  Seen& s = *static_cast<Seen*>(context);
  s.add(step, sizeof *step);
  return ++s.calls == s.stop_after ? 1 : 0;
}
static_assert(sizeof(en_dk_talk) == 36 && sizeof(en_dk_talk_count) == 400);

std::int32_t take_set(void* context, const en_dk_set* step) {
  Seen& s = *static_cast<Seen*>(context);
  s.add(step, sizeof *step);
  return ++s.calls == s.stop_after ? 1 : 0;
}
static_assert(sizeof(en_dk_set) == 44);

std::int32_t take_talk_flag(void* context, const en_dk_talk_flag* flag) {
  Seen& s = *static_cast<Seen*>(context);
  s.add(flag, sizeof *flag);
  return ++s.calls == s.stop_after ? 1 : 0;
}
static_assert(sizeof(en_dk_talk_flag) == 16);

std::int32_t take_tally(void* context, const en_dk_tally* tally) {
  Seen& s = *static_cast<Seen*>(context);
  en_dk_tally t = *tally;
  // milliseconds: never the same twice
  if (t.what == EN_DK_TALLY_TOOK || t.what == EN_DK_TALLY_TIMES) std::fill(std::begin(t.n), std::end(t.n), 0u);
  s.add(&t, sizeof t);
  return ++s.calls == s.stop_after ? 1 : 0;
}
static_assert(sizeof(en_dk_tally) == 44 && sizeof(en_dk_line) == 12 && sizeof(en_dk_person_talk) == 8 &&
              sizeof(en_dk_count_ask) == 48);

}  // namespace

int main(int argc, char** argv) {
  if (argc < 6) return 2;
  std::string executable = argv[2];
#ifdef _WIN32
  // The path in UTF-8, as the library takes it; the line's own bytes are in the PC's older code page.
  int count = 0;
  wchar_t** const wide = CommandLineToArgvW(GetCommandLineW(), &count);
  if (wide == nullptr || count != argc) return 2;
  executable.resize(static_cast<std::size_t>(
      WideCharToMultiByte(CP_UTF8, 0, wide[2], -1, nullptr, 0, nullptr, nullptr)));
  WideCharToMultiByte(CP_UTF8, 0, wide[2], -1, executable.data(), static_cast<int>(executable.size()), nullptr,
                      nullptr);
  // As DataPiler's helper loads it: by its full path, what it needs from its own folder and Windows' alone.
  const HMODULE library =
      LoadLibraryExA(argv[1], nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
  const auto call = [&](const char* name) { return reinterpret_cast<void*>(GetProcAddress(library, name)); };
#else
  void* const library = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
  const auto call = [&](const char* name) { return dlsym(library, name); };
#endif
  if (library == nullptr) return 3;
  const auto abi = reinterpret_cast<decltype(&en_dk_abi)>(call("en_dk_abi"));
  const auto label = reinterpret_cast<decltype(&en_dk_label)>(call("en_dk_label"));
  const auto open = reinterpret_cast<decltype(&en_dk_open)>(call("en_dk_open"));
  const auto open_again = reinterpret_cast<decltype(&en_dk_open_again)>(call("en_dk_open_again"));
  const auto keep = reinterpret_cast<decltype(&en_dk_keep)>(call("en_dk_keep"));
  const auto there = reinterpret_cast<decltype(&en_dk_there)>(call("en_dk_there"));
  const auto close = reinterpret_cast<decltype(&en_dk_close)>(call("en_dk_close"));
  const auto text = reinterpret_cast<decltype(&en_dk_text)>(call("en_dk_text"));
  const auto places = reinterpret_cast<decltype(&en_dk_places)>(call("en_dk_places"));
  const auto masks = reinterpret_cast<decltype(&en_dk_masks)>(call("en_dk_masks"));
  const auto tile = reinterpret_cast<decltype(&en_dk_tile)>(call("en_dk_tile"));
  const auto heights = reinterpret_cast<decltype(&en_dk_heights)>(call("en_dk_heights"));
  const auto cave = reinterpret_cast<decltype(&en_dk_cave_floor)>(call("en_dk_cave_floor"));
  const auto fights = reinterpret_cast<decltype(&en_dk_fights)>(call("en_dk_fights"));
  const auto flags = reinterpret_cast<decltype(&en_dk_flags)>(call("en_dk_flags"));
  const auto bodies = reinterpret_cast<decltype(&en_dk_bodies)>(call("en_dk_bodies"));
  const auto switches = reinterpret_cast<decltype(&en_dk_switches)>(call("en_dk_switches"));
  const auto movements = reinterpret_cast<decltype(&en_dk_movements)>(call("en_dk_movements"));
  const auto turnings = reinterpret_cast<decltype(&en_dk_turnings)>(call("en_dk_turnings"));
  const auto plays = reinterpret_cast<decltype(&en_dk_plays)>(call("en_dk_plays"));
  const auto talks = reinterpret_cast<decltype(&en_dk_talks)>(call("en_dk_talks"));
  const auto sets = reinterpret_cast<decltype(&en_dk_sets)>(call("en_dk_sets"));
  const auto talk_flags = reinterpret_cast<decltype(&en_dk_talk_flags)>(call("en_dk_talk_flags"));
  const auto forms = reinterpret_cast<decltype(&en_dk_forms)>(call("en_dk_forms"));
  const auto count_talks = reinterpret_cast<decltype(&en_dk_count_talks)>(call("en_dk_count_talks"));
  const auto count_voices = reinterpret_cast<decltype(&en_dk_count_voices)>(call("en_dk_count_voices"));
  const auto count_speakers = reinterpret_cast<decltype(&en_dk_count_speakers)>(call("en_dk_count_speakers"));
  const auto count_models = reinterpret_cast<decltype(&en_dk_count_models)>(call("en_dk_count_models"));
  const auto count_colours = reinterpret_cast<decltype(&en_dk_count_colours)>(call("en_dk_count_colours"));
  if (abi == nullptr || label == nullptr || open == nullptr || close == nullptr || text == nullptr ||
      places == nullptr || masks == nullptr || tile == nullptr || heights == nullptr || cave == nullptr ||
      fights == nullptr || flags == nullptr || bodies == nullptr || switches == nullptr || talks == nullptr ||
      sets == nullptr || talk_flags == nullptr || forms == nullptr || open_again == nullptr || keep == nullptr ||
      there == nullptr || count_talks == nullptr || count_voices == nullptr || count_speakers == nullptr ||
      count_models == nullptr || count_colours == nullptr || movements == nullptr || turnings == nullptr ||
      plays == nullptr) {
    return 4;
  }
  std::printf("abi %u label %s\n", abi(), label());
  en_dk_game* game = nullptr;
  en_dk_about about{};
  const std::int32_t opened = open(executable.c_str(), &game, &about);
  std::printf("open %d archives %u usable %u oodle %u\n", opened, about.archives, about.usable, about.oodle);
  if ((opened == EN_DK_OK) != (game != nullptr)) return 5;
#ifdef _WIN32
  en_dk_game* none = nullptr;
  if (open("C:\\\xff\xfe.exe", &none, nullptr) != EN_DK_WRONG_CALL || none != nullptr) return 6;
#endif
  for (int i = 0; i < 2 && game != nullptr; ++i) {
    Seen seen;
    seen.stop_after = argc > 6 ? std::strtoull(argv[6], nullptr, 10) : 0;
    if (std::string_view(argv[3]) == "places") {
      en_dk_place_count n{};
      const std::int32_t answer = places(game, static_cast<std::uint32_t>(std::strtoul(argv[4], nullptr, 10)),
                                         static_cast<std::uint32_t>(std::strtoul(argv[5], nullptr, 10)), take_place,
                                         &seen, &n);
      std::printf("places %d version %u parts %u given %u odd %u through %u models %u characters %u amiss %u %u "
                  "strange %u calls %llu sum %016llx\n",
                  answer, n.version, n.parts, n.given, n.odd, n.through, n.models, n.characters, n.models_amiss,
                  n.parts_amiss, n.strange, static_cast<unsigned long long>(seen.calls),
                  static_cast<unsigned long long>(seen.sum));
      continue;
    }
    if (std::string_view(argv[3]) == "masks") {
      en_dk_mask_count n{};
      const std::int32_t answer = masks(game, take_mask, &seen, &n);
      std::printf("masks %d sheets %u refused %u why %u given %u calls %llu sum %016llx\n", answer, n.sheets, n.refused,
                  n.why, n.given, static_cast<unsigned long long>(seen.calls),
                  static_cast<unsigned long long>(seen.sum));
      continue;
    }
    if (std::string_view(argv[3]) == "forms") {
      en_dk_form_count n{};
      const std::int32_t answer =
          forms(game, static_cast<std::uint32_t>(std::strtoul(argv[4], nullptr, 10)),
                static_cast<std::uint32_t>(std::strtoul(argv[5], nullptr, 10)), take_form, &seen, &n);
      std::printf("forms %d places %u %u %u packs %u numbers %u others %u opened %u unread %u why %u images %u odd %u why %u "
                  "largest %llu forms %u calls %llu sum %016llx\n",
                  answer, n.places[0], n.places[1], n.places[2], n.packs, n.numbers, n.others, n.opened, n.unread, n.why,
                  n.images, n.odd, n.odd_why, static_cast<unsigned long long>(n.largest), n.forms,
                  static_cast<unsigned long long>(seen.calls), static_cast<unsigned long long>(seen.sum));
      continue;
    }
    if (std::string_view(argv[3]) == "tile") {
      const unsigned long place = std::strtoul(argv[4], nullptr, 10), pieces = std::strtoul(argv[5], nullptr, 10);
      const auto part = [&](unsigned long by) { return static_cast<std::uint32_t>(place / by % 100); };
      const auto shrink = argc > 6 ? static_cast<std::uint32_t>(std::atoi(argv[6])) : 1u;
      const auto what = argc > 7 ? static_cast<std::uint32_t>(std::atoi(argv[7])) : 0u;
      const auto ask = [&](std::uint8_t* pixels, std::uint32_t room, en_dk_picture& p) {
        return tile(game, part(1'000'000), part(10'000), part(100), part(1), static_cast<std::uint32_t>(pieces), what,
                    shrink, pixels, room, &p);
      };
      en_dk_picture p{};
      const std::int32_t size = ask(nullptr, 0, p);  // the size alone
      std::vector<std::uint8_t> pixels(p.bytes, 0xAA);
      const std::int32_t answer = ask(pixels.data(), p.bytes, p);
      seen.add(pixels.data(), pixels.size());
      std::printf("tile %d then %d size %ux%u bytes %u seen %u sum %016llx\n", size, answer, p.width, p.height,
                  p.bytes, p.seen, static_cast<unsigned long long>(seen.sum));
      continue;
    }
    if (std::string_view(argv[3]) == "heights") {
      const auto sheet = static_cast<std::uint32_t>(std::atoi(argv[4])), level = static_cast<std::uint32_t>(std::atoi(argv[5]));
      en_dk_land n{};
      const std::int32_t size = heights(game, sheet, level, nullptr, 0, nullptr, 0, nullptr, nullptr, nullptr, &n);
      std::vector<std::int16_t> samples(n.bytes / sizeof(std::int16_t));
      std::vector<en_dk_tile_ground> tiles(std::size_t{EN_DK_HEIGHT_TILES} * EN_DK_HEIGHT_TILES);
      const std::uint32_t map = argc > 6 ? static_cast<std::uint32_t>(std::strtoul(argv[6], nullptr, 10)) : 0u;
      const en_dk_put put{7'040 + 400, 0, 16'512 - 800, map, 0};
      en_dk_cave floor{};
      const std::int32_t answer = heights(game, sheet, level, &put, map != 0 ? 1 : 0, samples.data(), n.bytes,
                                          nullptr, tiles.data(), &floor, &n);
      std::printf("heights %d then %d side %u bytes %u from %u %u %u cut %u squares %u %u %u afar %u %u %u floor %u\n", size,
                  answer, n.side, n.bytes, n.from_squares, n.from_afar, n.from_maps, n.cut_short, n.squares.maps,
                  n.squares.pieces, n.squares.left_out, n.afar.maps, n.afar.pieces, n.afar.left_out, floor.cells);
      continue;
    }
    if (std::string_view(argv[3]) == "cave") {
      std::vector<en_dk_cell> cells(static_cast<std::size_t>(std::atoi(argv[5])));
      en_dk_cave n{};
      const std::int32_t answer = cave(game, static_cast<std::uint32_t>(std::strtoul(argv[4], nullptr, 10)),
                                       cells.data(), static_cast<std::uint32_t>(cells.size()), &n);
      std::printf("cave %d cells %u seeds %u standing %u on top %u other way %u layers %u reached %u\n", answer, n.cells,
                  n.seeds, n.standing, n.on_top, n.other_way, n.layers, n.reached);
      continue;
    }
    if (std::string_view(argv[3]) == "fights") {
      en_dk_fight_count n{};
      const std::int32_t answer =
          fights(game, static_cast<std::uint32_t>(std::strtoul(argv[4], nullptr, 10)), take_fight, &seen, &n);
      std::printf("fights %d version %u events %u steps %u amiss %u %u shared %u given %u runs %u lost %u short %u odd %u "
                  "nameless %u hidden %u falls %u cut %u header %u calls %llu sum %016llx\n",
                  answer, n.version, n.events, n.steps, n.amiss, n.shared_amiss, n.shared, n.given, n.runs, n.lost,
                  n.short_of, n.odd, n.nameless, n.hidden, n.falls, n.cut_short, n.header[0],
                  static_cast<unsigned long long>(seen.calls), static_cast<unsigned long long>(seen.sum));
      continue;
    }
    if (std::string_view(argv[3]) == "flags") {
      en_dk_flag_count n{};
      const auto flag = static_cast<std::uint32_t>(std::strtoul(argv[5], nullptr, 10));
      const std::int32_t answer =
          flags(game, static_cast<std::uint32_t>(std::strtoul(argv[4], nullptr, 10)), &flag, 1, take_flag, &seen, &n);
      std::printf("flags %d version %u given %u runs %u lost %u odd %u alone %u ranges %u odd %u own %u calls %llu sum "
                  "%016llx\n",
                  answer, n.version, n.given, n.runs, n.lost, n.odd, n.alone, n.ranges, n.odd_ranges, n.own,
                  static_cast<unsigned long long>(seen.calls), static_cast<unsigned long long>(seen.sum));
      continue;
    }
    if (std::string_view(argv[3]) == "threads") {
      // Each thread on a game of its own, all at once: the same map, and numbers that no map has, again and again.
      const auto map = static_cast<std::uint32_t>(std::strtoul(argv[4], nullptr, 10));
      const auto many = static_cast<std::size_t>(std::atoi(argv[5]));
      std::vector<en_dk_game*> games(many);
      std::vector<Seen> each(many);
      std::vector<std::int32_t> answers(many, EN_DK_FAILED);
      std::vector<std::thread> threads;
      std::int32_t again = EN_DK_OK;
      for (en_dk_game*& g : games) again = again == EN_DK_OK ? open_again(game, &g) : again;
      if (i == 1) {  // the one that they came from may go first
        close(game);
        game = nullptr;
      }
      for (std::size_t t = 0; t < many && again == EN_DK_OK; ++t) {
        threads.emplace_back([&, t] {
          std::int32_t answer = EN_DK_OK;
          for (std::uint32_t n = 0; n < 50 && answer == EN_DK_OK; ++n) {
            answer = places(games[t], map, 0xFFFFFFFF, take_place, &each[t], nullptr);
            if (answer == EN_DK_OK) answer = fights(games[t], map, take_fight, &each[t], nullptr);
            if (places(games[t], 98'000'000 + n * 100, 4, take_place, &each[t], nullptr) != EN_DK_NOT_FOUND) break;
          }
          answers[t] = answer;
        });
      }
      for (std::thread& t : threads) t.join();
      unsigned same = 0;
      for (std::size_t t = 0; t < many; ++t) {
        same += answers[t] == EN_DK_OK && each[t].calls == each[0].calls && each[t].sum == each[0].sum ? 1u : 0u;
        close(games[t]);
      }
      std::printf("threads %d of %zu the same %u calls %llu\n", again, many, same,
                  static_cast<unsigned long long>(each[0].calls));
      continue;
    }
    if (std::string_view(argv[3]) == "bodies") {
      en_dk_body_count n{};
      const auto row = static_cast<std::int32_t>(std::strtol(argv[5], nullptr, 10));
      const std::int32_t answer = bodies(game, static_cast<std::uint32_t>(std::strtoul(argv[4], nullptr, 10)), &row, 1,
                                         take_body, &seen, &n);
      std::printf("bodies %d version %u characters %u given %u grouped %u cramped %u calls %llu sum %016llx\n", answer,
                  n.version, n.characters, n.given, n.grouped, n.cramped, static_cast<unsigned long long>(seen.calls),
                  static_cast<unsigned long long>(seen.sum));
      continue;
    }
    if (std::string_view(argv[3]) == "switches") {
      en_dk_switch_count n{};
      const auto body = static_cast<std::uint32_t>(std::strtoul(argv[5], nullptr, 10));
      const std::int32_t answer = switches(game, static_cast<std::uint32_t>(std::strtoul(argv[4], nullptr, 10)), &body,
                                           1, take_switch, &seen, &n);
      std::printf("switches %d version %u given %u runs %u odd %u switches %u unreached %u jumps %u lost %u passed %u "
                  "calls %llu sum %016llx\n",
                  answer, n.version, n.given, n.runs, n.odd, n.switches, n.unreached, n.jumps, n.lost_jumps,
                  n.passed_over, static_cast<unsigned long long>(seen.calls), static_cast<unsigned long long>(seen.sum));
      continue;
    }
    if (std::string_view(argv[3]) == "movements") {
      en_dk_movement_count n{};
      const auto wanted = static_cast<std::uint32_t>(std::strtoul(argv[5], nullptr, 10));
      const std::int32_t answer = movements(game, static_cast<std::uint32_t>(std::strtoul(argv[4], nullptr, 10)), &wanted,
                                            1, take_movement, &seen, &n);
      std::printf("movements %d binders %u unread %u why %u files %u tables %u amiss %u entries %u looked %u silent %u "
                  "calls %llu sum %016llx\n",
                  answer, n.binders, n.unread, n.why, n.files, n.tables, n.tables_amiss, n.entries, n.looked, n.silent,
                  static_cast<unsigned long long>(seen.calls), static_cast<unsigned long long>(seen.sum));
      continue;
    }
    if (std::string_view(argv[3]) == "turnings") {
      en_dk_turning_count n{};
      const auto wanted = static_cast<std::uint32_t>(std::strtoul(argv[5], nullptr, 10));
      const std::int32_t answer = turnings(game, static_cast<std::uint32_t>(std::strtoul(argv[4], nullptr, 10)), &wanted,
                                           1, take_turning, &seen, &n);
      std::printf("turnings %d binders %u unread %u files %u other %u still %u unclear %u read %u agree %u turned %u "
                  "calls %llu sum %016llx\n",
                  answer, n.binders, n.unread, n.files, n.other, n.still, n.unclear, n.read, n.agree, n.turned,
                  static_cast<unsigned long long>(seen.calls), static_cast<unsigned long long>(seen.sum));
      continue;
    }
    if (std::string_view(argv[3]) == "plays") {
      en_dk_play_count n{};
      const auto body = static_cast<std::uint32_t>(std::strtoul(argv[5], nullptr, 10));
      const std::uint32_t movement = 5'010;
      const std::int32_t answer = plays(game, static_cast<std::uint32_t>(std::strtoul(argv[4], nullptr, 10)), &body, 1,
                                        &movement, 1, take_play, &seen, &n);
      std::printf("plays %d version %u given %u runs %u odd %u played %u turned %u named %u calls %llu sum %016llx\n",
                  answer, n.version, n.given, n.runs, n.odd, n.played, n.turned, n.named,
                  static_cast<unsigned long long>(seen.calls), static_cast<unsigned long long>(seen.sum));
      continue;
    }
    if (std::string_view(argv[3]) == "talks") {
      en_dk_talk_count n{};
      const auto flag = static_cast<std::uint32_t>(std::strtoul(argv[5], nullptr, 10));
      const std::int32_t answer = talks(game, static_cast<std::uint32_t>(std::strtoul(argv[4], nullptr, 10)), &flag, 1,
                                        0, take_talk, &seen, &n);
      std::printf("talks %d files %u talks %u unread %u amiss %u given %u states %u sets %u calls %llu sum %016llx\n",
                  answer, n.files, n.talks, n.unread, n.amiss, n.given, n.states, n.sets,
                  static_cast<unsigned long long>(seen.calls), static_cast<unsigned long long>(seen.sum));
      continue;
    }
    if (std::string_view(argv[3]) == "sets") {
      en_dk_switch_count n{};
      const auto flag = static_cast<std::uint32_t>(std::strtoul(argv[5], nullptr, 10));
      const std::int32_t answer = sets(game, static_cast<std::uint32_t>(std::strtoul(argv[4], nullptr, 10)), &flag, 1,
                                       take_set, &seen, &n);
      std::printf("sets %d given %u switches %u unreached %u calls %llu sum %016llx\n", answer, n.given, n.switches,
                  n.unreached, static_cast<unsigned long long>(seen.calls), static_cast<unsigned long long>(seen.sum));
      continue;
    }
    if (std::string_view(argv[3]) == "count") {
      // The invented talk sheet: library_test.py's LINES and TEXTS, and its first talk's person.
      const std::string_view what(argv[4]);
      const auto number = static_cast<std::uint32_t>(std::strtoul(argv[5], nullptr, 10));
      const en_dk_line lines[] = {
          {5'000, {5'000, 0}}, {5'001, {5'001, 5'001}}, {5'003, {0, 0}}, {5'010, {5'010, 5'011}}};
      const std::int32_t texts[] = {900, 901};
      const en_dk_person_talk person{7, 712'000'010};
      en_dk_count_ask ask{};
      ask.maps = &number, ask.lines = lines, ask.texts = texts, ask.people = &person;
      ask.map_count = 1, ask.line_count = 4, ask.text_count = 2, ask.people_count = 1;
      const std::int32_t answer = what == "talks"    ? count_talks(game, &ask, take_tally, &seen)
                                  : what == "voices" ? count_voices(game, &ask, take_tally, &seen)
                                  : what == "speakers" ? count_speakers(game, &ask, take_tally, &seen)
                                  : what == "colours"  ? count_colours(game, number, take_tally, &seen)
                                                       : count_models(game, number, take_tally, &seen);
      std::printf("count %d calls %llu sum %016llx\n", answer, static_cast<unsigned long long>(seen.calls),
                  static_cast<unsigned long long>(seen.sum));
      continue;
    }
    if (std::string_view(argv[3]) == "talk_flags") {
      en_dk_talk_count n{};
      const auto talk = static_cast<std::uint32_t>(std::strtoul(argv[5], nullptr, 10));
      const std::int32_t answer = talk_flags(game, static_cast<std::uint32_t>(std::strtoul(argv[4], nullptr, 10)),
                                             &talk, 1, take_talk_flag, &seen, &n);
      std::printf("talk_flags %d talks %u given %u states %u sets %u calls %llu sum %016llx\n", answer, n.talks, n.given,
                  n.states, n.sets, static_cast<unsigned long long>(seen.calls),
                  static_cast<unsigned long long>(seen.sum));
      continue;
    }
    en_dk_text_count n{};
    const std::int32_t answer = text(game, argv[3], static_cast<std::uint32_t>(std::atoi(argv[4])),
                                     static_cast<std::uint32_t>(std::atoi(argv[5])), take, &seen, &n);
    std::printf("text %d tables %u refused %u why %u numbers %u texts %u calls %llu sum %016llx\n", answer, n.tables,
                n.refused, n.why, n.numbers, n.texts, static_cast<unsigned long long>(seen.calls),
                static_cast<unsigned long long>(seen.sum));
  }
  close(game);
#ifdef _WIN32
  std::printf("let go %d\n", FreeLibrary(library) != 0 ? 1 : 0);
#else
  std::printf("let go %d\n", dlclose(library) == 0 ? 1 : 0);
#endif
  return 0;
}
