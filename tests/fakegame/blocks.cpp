// SPDX-License-Identifier: MIT
// --blocks NAME.dll (the soak's cases, by hand): who holds what in the process heap. From the first frame that finds the
// module loaded, its own HeapAlloc, HeapReAlloc and HeapFree go through here (its import table alone is changed, never
// its code, nor any other module's), and every block it still holds is kept with the stack that asked for it. At each
// `usage` line the stacks that hold something are written beside the status file, `<status file>.blocks`: a line
// `round <frame>`, then one a stack, `<blocks> <bytes> <module>+<offset> ...`, the innermost first. Numbers and modules'
// names alone, never a block's bytes. blocks.py reads two rounds against each other and names the functions.
#include "program.hpp"

#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <unordered_map>

namespace fakegame {
namespace {

constexpr std::size_t kDeep = 24;

struct Asked {
  std::array<void*, kDeep> at{};
  USHORT deep = 0;
  std::uint64_t blocks = 0, bytes = 0;
};
struct Block {
  std::uint64_t stack = 0;
  std::size_t bytes = 0;
};

// The fake game's own CRT holds these, whose calls are not among those counted. Never destroyed: the module lives on
// while this program ends.
struct Count {
  SRWLOCK lock = SRWLOCK_INIT;
  std::unordered_map<const void*, Block> held;
  std::unordered_map<std::uint64_t, Asked> stacks;
};
Count& count() {
  static Count& c = *new Count;
  return c;
}

decltype(&HeapAlloc) g_alloc = nullptr;
decltype(&HeapReAlloc) g_realloc = nullptr;
decltype(&HeapFree) g_free = nullptr;

void forget(Count& c, const void* p) {
  const auto it = c.held.find(p);
  if (it == c.held.end()) return;  // asked for before the count began
  if (const auto s = c.stacks.find(it->second.stack); s != c.stacks.end()) {
    --s->second.blocks;
    s->second.bytes -= it->second.bytes;
  }
  c.held.erase(it);
}

// With the lock held.
void keep(Count& c, const void* p, std::size_t bytes) {
  Asked a;
  a.deep = RtlCaptureStackBackTrace(2, static_cast<DWORD>(kDeep), a.at.data(), nullptr);
  std::uint64_t h = 14695981039346656037ull;
  for (USHORT i = 0; i < a.deep; ++i) h = (h ^ reinterpret_cast<std::uintptr_t>(a.at[i])) * 1099511628211ull;
  forget(c, p);
  Asked& s = c.stacks.try_emplace(h, a).first->second;
  ++s.blocks;
  s.bytes += bytes;
  c.held[p] = Block{h, bytes};
}

LPVOID WINAPI alloc_seen(HANDLE heap, DWORD flags, SIZE_T bytes) {
  void* p = g_alloc(heap, flags, bytes);
  if (p == nullptr) return p;
  Count& c = count();
  AcquireSRWLockExclusive(&c.lock);
  keep(c, p, bytes);
  ReleaseSRWLockExclusive(&c.lock);
  return p;
}

// The lock is held over the call: the block before is free the moment it returns, and may be somebody else's next.
LPVOID WINAPI realloc_seen(HANDLE heap, DWORD flags, LPVOID before, SIZE_T bytes) {
  Count& c = count();
  AcquireSRWLockExclusive(&c.lock);
  void* p = g_realloc(heap, flags, before, bytes);
  if (p != nullptr) {
    forget(c, before);
    keep(c, p, bytes);
  }
  ReleaseSRWLockExclusive(&c.lock);
  return p;
}

BOOL WINAPI free_seen(HANDLE heap, DWORD flags, LPVOID p) {
  Count& c = count();
  AcquireSRWLockExclusive(&c.lock);
  forget(c, p);
  ReleaseSRWLockExclusive(&c.lock);
  return g_free(heap, flags, p);
}

template <typename F>
bool turn(IMAGE_THUNK_DATA* slot, F& before, F after) {
  DWORD was = 0;
  if (VirtualProtect(&slot->u1.Function, sizeof slot->u1.Function, PAGE_READWRITE, &was) == 0) return false;
  before = reinterpret_cast<F>(slot->u1.Function);
  slot->u1.Function = reinterpret_cast<ULONGLONG>(after);
  VirtualProtect(&slot->u1.Function, sizeof slot->u1.Function, was, &was);
  return true;
}

// The module's three entries, found by name in its import table; how many were turned.
int turn_all(HMODULE module) {
  auto* base = reinterpret_cast<std::byte*>(module);
  const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
  const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
  const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
  if (dir.VirtualAddress == 0) return 0;
  int turned = 0;
  for (auto* d = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); d->Name != 0; ++d) {
    if (d->OriginalFirstThunk == 0) continue;
    auto* name = reinterpret_cast<const IMAGE_THUNK_DATA*>(base + d->OriginalFirstThunk);
    auto* slot = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->FirstThunk);
    for (; name->u1.AddressOfData != 0; ++name, ++slot) {
      if (IMAGE_SNAP_BY_ORDINAL64(name->u1.Ordinal)) continue;
      const char* n = reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + name->u1.AddressOfData)->Name;
      if (std::strcmp(n, "HeapAlloc") == 0) turned += turn(slot, g_alloc, &alloc_seen) ? 1 : 0;
      if (std::strcmp(n, "HeapReAlloc") == 0) turned += turn(slot, g_realloc, &realloc_seen) ? 1 : 0;
      if (std::strcmp(n, "HeapFree") == 0) turned += turn(slot, g_free, &free_seen) ? 1 : 0;
    }
  }
  return turned;
}

std::string where(void* at, std::map<HMODULE, std::string>& names) {
  HMODULE m = nullptr;
  char text[320];
  if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                         static_cast<LPCWSTR>(at), &m) == 0 || m == nullptr) {
    return "?";
  }
  auto [it, fresh] = names.try_emplace(m);
  if (fresh) {
    char file[MAX_PATH] = {};
    GetModuleFileNameA(m, file, MAX_PATH);
    const char* last = std::strrchr(file, '\\');
    it->second = last != nullptr ? last + 1 : file;
  }
  std::snprintf(text, sizeof text, "%s+0x%llx", it->second.c_str(),
                static_cast<unsigned long long>(static_cast<std::byte*>(at) - reinterpret_cast<std::byte*>(m)));
  return text;
}

}  // namespace

void blocks_frame() {
  static bool begun = false;
  const Options& o = options();
  if (begun || o.blocks.empty()) return;
  const HMODULE m = GetModuleHandleW(o.blocks.c_str());
  if (m == nullptr) return;
  begun = true;
  (void)count();
  status("blocks begun=%d", turn_all(m));
}

void blocks_round(std::uint64_t frame) {
  const Options& o = options();
  if (o.blocks.empty() || o.status_file.empty()) return;
  std::unordered_map<std::uint64_t, Asked> now;
  Count& c = count();
  AcquireSRWLockShared(&c.lock);
  now = c.stacks;
  ReleaseSRWLockShared(&c.lock);
  std::ofstream f(std::filesystem::path(o.status_file + L".blocks"), std::ios::binary | std::ios::app);
  f << "round " << frame << '\n';
  std::map<HMODULE, std::string> names;
  for (const auto& [h, a] : now) {
    if (a.blocks == 0) continue;
    std::string line = std::to_string(a.blocks) + " " + std::to_string(a.bytes);
    for (USHORT i = 0; i < a.deep; ++i) line += " " + where(a.at[i], names);
    f << line << '\n';
  }
}

}  // namespace fakegame
