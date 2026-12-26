// GitHub's list of EldenNet's releases, for the Updates page (O274; proposal 0021 §3). Asked by the launcher's own thread
// while its window goes on by itself, so that the plain, waiting way of WinHTTP serves. What leaves the PC is this one
// question: no version, no number of the PC, no cookie, nothing that is kept afterwards.
#include "win.hpp"  // windows.h first

#include <winhttp.h>

#include "en/launcher/update.hpp"
#include "home_window.hpp"

namespace en::launcher::win {

namespace {

class Net {
 public:
  explicit Net(HINTERNET h) : h_(h) {}
  ~Net() {
    if (h_ != nullptr) WinHttpCloseHandle(h_);
  }
  Net(const Net&) = delete;
  Net& operator=(const Net&) = delete;
  [[nodiscard]] HINTERNET get() const { return h_; }

 private:
  HINTERNET h_;
};

}  // namespace

Answer ask_releases(std::uint32_t test_port) {
  Answer a;
  const bool here = test_port != 0;
  const Net session(WinHttpOpen(L"EldenNet", here ? WINHTTP_ACCESS_TYPE_NO_PROXY : WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
  if (session.get() == nullptr) return a;
  WinHttpSetTimeouts(session.get(), 5000, 5000, 5000, 10000);
  const Net connection(WinHttpConnect(session.get(), here ? L"localhost" : widen(update::kHost).c_str(),
                                      here ? static_cast<INTERNET_PORT>(test_port) : INTERNET_DEFAULT_HTTPS_PORT, 0));
  if (connection.get() == nullptr) return a;
  const Net request(WinHttpOpenRequest(connection.get(), L"GET", widen(update::kList).c_str(), nullptr,
                                       WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, here ? 0 : WINHTTP_FLAG_SECURE));
  if (request.get() == nullptr) return a;
  DWORD off = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
  WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off);
  constexpr wchar_t kHeaders[] = L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n";
  if (!WinHttpSendRequest(request.get(), kHeaders, static_cast<DWORD>(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
      !WinHttpReceiveResponse(request.get(), nullptr)) {
    return a;
  }
  DWORD size = sizeof a.status;
  if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                           WINHTTP_HEADER_NAME_BY_INDEX, &a.status, &size, WINHTTP_NO_HEADER_INDEX) ||
      a.status != 200) {
    return a;
  }
  char piece[16 * 1024];
  for (DWORD got = 0; WinHttpReadData(request.get(), piece, sizeof piece, &got);) {
    if (got == 0) return a;  // whole
    if (a.body.size() + got > update::kListMost) break;
    a.body.append(piece, got);
  }
  a.body.clear();
  a.status = 0;
  return a;
}

}  // namespace en::launcher::win
