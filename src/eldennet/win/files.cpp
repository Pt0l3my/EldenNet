// eldennet.dll's files on the PC (files.hpp). Nothing here knows what any of them holds.
#include "files.hpp"

#include <cstdint>

namespace eldennet {

namespace {

constexpr std::size_t kKeptMost = std::size_t{1} << 20;  // of a file that replace_kept() keeps

std::wstring parent_of(const std::wstring& path) {
  const std::size_t at = path.find_last_of(L"\\/");
  return at == std::wstring::npos ? std::wstring() : path.substr(0, at);
}

// Whether nothing stands there. A file that another program is just deleting or replacing answers "access denied", and
// one on a drive that is away something else again: neither says that it is missing.
bool missing(const std::wstring& path) {
  if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return false;
  const DWORD why = GetLastError();
  return why == ERROR_FILE_NOT_FOUND || why == ERROR_PATH_NOT_FOUND;
}

// Written, and asked to be on the disk before the file gets its name: Windows keeps what a file holds back for some
// seconds, so a PC that loses its power just after the rename may have the new file with nothing in it, and the one
// before it is gone. A disk that can't be asked keeps the file as it always did.
bool written(HANDLE f, std::string_view text) {
  DWORD put = 0;
  if (!WriteFile(f, text.data(), static_cast<DWORD>(text.size()), &put, nullptr) || put != text.size()) return false;
  (void)FlushFileBuffers(f);
  return true;
}

bool write_part(const std::wstring& part, std::string_view text) {
  HANDLE f = CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (f == INVALID_HANDLE_VALUE) return false;
  const bool ok = written(f, text);
  CloseHandle(f);
  return ok;
}

// Whether the last move failed since something stands at the name it was to have.
bool name_is_taken() {
  const DWORD why = GetLastError();
  return why == ERROR_ALREADY_EXISTS || why == ERROR_FILE_EXISTS;
}

}  // namespace

std::optional<std::string> read_text(const std::wstring& path, std::size_t max_bytes) {
  HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
  if (f == INVALID_HANDLE_VALUE) return std::nullopt;
  LARGE_INTEGER size{};
  std::optional<std::string> out;
  if (GetFileSizeEx(f, &size) && size.QuadPart >= 0 && static_cast<std::uint64_t>(size.QuadPart) <= max_bytes) {
    std::string text(static_cast<std::size_t>(size.QuadPart), '\0');
    DWORD got = 0;
    if (text.empty() || (ReadFile(f, text.data(), static_cast<DWORD>(text.size()), &got, nullptr) && got == text.size())) {
      out = std::move(text);
    }
  } else if (size.QuadPart >= 0) {
    out = std::string();  // too large: the caller's parser refuses it by its size
    out->resize(max_bytes + 1);
  }
  CloseHandle(f);
  return out;
}

ConfigText read_config(const std::wstring& path, std::size_t max_bytes) {
  ConfigText out;
  for (int tries = 0; tries < 10; ++tries) {
    if (tries != 0) Sleep(33);
    out.text = read_text(path, max_bytes);
    out.held = !out.text && !missing(path);
    if (!out.held) break;
  }
  // The answer for one that is too long is NULs as well, and is no such file.
  if (out.text && out.text->size() <= max_bytes && out.text->find_first_not_of('\0') == std::string::npos) {
    out.text->clear();
  }
  return out;
}

WholeText read_whole(const std::wstring& path, const std::wstring& old, std::size_t max_bytes,
                     bool (*good)(std::string_view)) {
  WholeText out;
  ConfigText now = read_config(path, max_bytes);
  out.held = now.held;
  if (!now.text || now.text->empty()) return out;
  if (good(*now.text)) {
    out.text = std::move(*now.text);
    return out;
  }
  out.aside = MoveFileExW(path.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING) != FALSE;
  out.held = !out.aside;
  return out;
}

bool write_text(const std::wstring& path, std::string_view text) {
  const std::wstring part = path + L".part";
  return write_part(part, text) && MoveFileExW(part.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) != FALSE;
}

bool write_new(const std::wstring& path, std::string_view text) {
  const std::wstring part = path + L".part";
  if (!write_part(part, text)) return false;
  for (int tries = 0; tries < 3; ++tries) {
    if (MoveFileExW(part.c_str(), path.c_str(), 0) != FALSE) return true;
    if (!name_is_taken() || !move_free(path, path)) break;
  }
  (void)DeleteFileW(part.c_str());
  return false;
}

bool move_free(const std::wstring& path, const std::wstring& to) {
  const std::size_t name = to.find_last_of(L"\\/") + 1;  // 0 where there is no folder
  std::size_t dot = to.rfind(L'.');
  if (dot == std::wstring::npos || dot < name) dot = to.size();
  for (int n = to == path ? 2 : 1; n <= 100; ++n) {
    const std::wstring other = n == 1 ? to : to.substr(0, dot) + L" (" + std::to_wstring(n) + L")" + to.substr(dot);
    if (MoveFileExW(path.c_str(), other.c_str(), 0) != FALSE) return true;
    if (!name_is_taken()) return false;
  }
  return false;
}

bool replace_kept(const std::wstring& path, std::string_view text, bool (*ours)(std::string_view)) {
  const ConfigText was = read_config(path, kKeptMost);
  if (was.held || (was.text && was.text->size() > kKeptMost)) return false;
  if (was.text && !was.text->empty()) {
    if (!ours(*was.text) && !write_text(path + L".old", *was.text)) return false;
    if (!write_text(path + L".bak", *was.text)) return false;
  }
  return write_text(path, text);
}

bool write_private(const std::wstring& path, std::string_view text) {
  // An access list of one entry, this user's full access, protected from the folder's inherited entries (ARCH §11.5).
  // Both are built in fixed, typed buffers: TOKEN_USER and its SID, an ACL and its one entry (no cast: ARCH §2.4).
  union {
    TOKEN_USER user;
    unsigned char bytes[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
  } token_user{};
  HANDLE token = nullptr;
  if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
  DWORD need = 0;
  const BOOL got = GetTokenInformation(token, TokenUser, &token_user, sizeof token_user, &need);
  CloseHandle(token);
  if (!got) return false;
  PSID sid = token_user.user.User.Sid;
  union {
    ACL acl;
    unsigned char bytes[sizeof(ACL) + sizeof(ACCESS_ALLOWED_ACE) + SECURITY_MAX_SID_SIZE];
  } list{};
  const DWORD acl_size = static_cast<DWORD>(sizeof(ACL) + sizeof(ACCESS_ALLOWED_ACE) + GetLengthSid(sid));
  SECURITY_DESCRIPTOR sd{};
  if (acl_size > sizeof list || !InitializeAcl(&list.acl, acl_size, ACL_REVISION) ||
      !AddAccessAllowedAce(&list.acl, ACL_REVISION, GENERIC_ALL, sid) ||
      !InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION) ||
      !SetSecurityDescriptorDacl(&sd, TRUE, &list.acl, FALSE) ||
      !SetSecurityDescriptorControl(&sd, SE_DACL_PROTECTED, SE_DACL_PROTECTED)) {
    return false;
  }
  SECURITY_ATTRIBUTES sa{sizeof sa, &sd, FALSE};
  const std::wstring part = path + L".part";
  (void)DeleteFileW(part.c_str());  // CREATE_ALWAYS keeps an old file's access list: the part is always made anew
  HANDLE f = CreateFileW(part.c_str(), GENERIC_WRITE, 0, &sa, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (f == INVALID_HANDLE_VALUE) return false;
  const bool ok = written(f, text);
  CloseHandle(f);
  // A rename keeps the part's own access list.
  if (ok && MoveFileExW(part.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) != FALSE) return true;
  (void)DeleteFileW(part.c_str());
  return false;
}

bool make_dirs(const std::wstring& path) {
  if (path.empty()) return false;
  if (CreateDirectoryW(path.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS) return true;
  const std::wstring up = parent_of(path);
  if (up.empty() || up == path || !make_dirs(up)) return false;
  return CreateDirectoryW(path.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS;
}

}  // namespace eldennet
