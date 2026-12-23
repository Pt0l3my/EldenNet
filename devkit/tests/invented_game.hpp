#pragma once
// A game in memory: one archive with the files a test puts in it.
#include <doctest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "en/dk/game_files.hpp"
#include "en/dk/install.hpp"
#include "en/dk/paths.hpp"
#include "invented_map.hpp"

namespace invented {

struct Game {
  std::vector<Stored> files;
  std::optional<en::dk::Install> install;
  StandInKraken kraken;

  void put(const std::string& path, const Bytes& bytes, bool packed = true) {
    files.push_back({path, packed ? pack(bytes) : bytes, true, true});
  }
  static Bytes pack(const Bytes& bytes) {
    return dcx("KRAK", squeeze(bytes), static_cast<std::uint32_t>(bytes.size()));
  }
  en::dk::GameFiles open(bool oodle = true) {
    Rng rng(330);
    const Packed p = invented::pack(rng, files, 7);
    en::dk::InstallFiles f;
    f.executable = std::make_unique<MemoryFile>(Bytes(100));
    f.archives.push_back({std::make_unique<MemoryFile>(write(p.index).plain), std::make_unique<MemoryFile>(p.data),
                          std::nullopt});
    auto game = en::dk::open_install(std::move(f));
    REQUIRE(game);
    install.emplace(std::move(*game));
    return en::dk::GameFiles(*install, oodle ? &kraken : nullptr);
  }
  // The binder of a map's model, as the map's files hold one.
  void put_piece(en::dk::MapId map, const std::string& name, const ModelSpec& spec) {
    BinderSpec b;
    b.files = {{0, "a word.txt", Bytes(9), false}, {1, "land.flver", model(spec), false}};
    put(*en::dk::piece_path(map, name), binder(b));
  }
};

}  // namespace invented
