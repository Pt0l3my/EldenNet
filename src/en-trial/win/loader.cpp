#include "en/trial/loader.hpp"

#include <windows.h>

namespace en::trial {

Loaded load(const std::wstring& folder) {
  if (folder.empty()) return {nullptr, "file"};
  const std::wstring path = folder + L"\\eldennet-trial.dll";
  const HMODULE file = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
  if (file == nullptr) return {nullptr, "file"};
  using Open = const Api* (*)(std::uint32_t);
  // SAFETY: the export's address is a function's, by way of void (*)(), the one function type that converts to any.
  const auto open = reinterpret_cast<Open>(reinterpret_cast<void (*)()>(GetProcAddress(file, "EldenNetTrial_Open")));
  if (open == nullptr) return {nullptr, "export"};
  const Api* api = open(kAbi);
  if (api == nullptr || api->abi != kAbi || api->size != sizeof(Api)) return {nullptr, "abi"};
  return {api, "none"};
}

}  // namespace en::trial
