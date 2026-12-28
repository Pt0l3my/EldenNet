// eldennet-trial.dll as it is built, loaded from beside this program: it does not open while a file with the name of
// the one that takes a talk over in play is loaded, for two ledgers would undo each other's work. Windows alone.
#include <doctest.h>
#include <windows.h>

#include <filesystem>
#include <string>

#include "en/trial/trial.hpp"

namespace {

std::filesystem::path beside() {
  std::wstring name(32'768, L'\0');
  name.resize(GetModuleFileNameW(nullptr, name.data(), static_cast<DWORD>(name.size())));
  return std::filesystem::path(name).parent_path();
}

TEST_CASE("the trials' file does not open beside the one that takes a talk over") {
  const std::filesystem::path own = beside() / L"eldennet-trial.dll";
  const std::filesystem::path room = std::filesystem::temp_directory_path() / L"en-trial-alone";
  std::filesystem::create_directories(room);
  const std::filesystem::path other = room / L"eldennet-hand.dll";
  // Any file will do for the other: its name is what is asked for. A copy of ours does nothing until it is opened.
  std::filesystem::copy_file(own, other, std::filesystem::copy_options::overwrite_existing);

  const HMODULE trial = LoadLibraryW(own.c_str());
  REQUIRE(trial != nullptr);
  using Open = const en::trial::Api* (*)(std::uint32_t);
  const auto open = reinterpret_cast<Open>(reinterpret_cast<void*>(GetProcAddress(trial, "EldenNetTrial_Open")));
  REQUIRE(open != nullptr);

  const HMODULE hand = LoadLibraryW(other.c_str());
  REQUIRE(hand != nullptr);
  CHECK(open(en::trial::kAbi) == nullptr);
  REQUIRE(FreeLibrary(hand) != 0);
  CHECK(open(en::trial::kAbi) != nullptr);
  CHECK(open(en::trial::kAbi + 1) == nullptr);
  std::error_code none;
  std::filesystem::remove_all(room, none);
}

}  // namespace
