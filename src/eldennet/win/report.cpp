// Tools › Bug report in the DLL (dll.hpp; PAGES §4.6.8, GraceUI D263): what a report must not hold, taken out of the
// foreign texts on their way into it (en_shell's report.hpp, the model client's keys), today's date for its file, and
// the file the player saves in game, which T11 writes (logger.cpp). T6's alone. The names are compared here and go
// nowhere: no log line, page or file holds one, nor says that one was found.
#include "dll.hpp"
#include "own_voices.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/shell/report.hpp"

namespace eldennet {
namespace {

std::string env_of(const wchar_t* name) {
  wchar_t text[MAX_PATH];
  const DWORD n = GetEnvironmentVariableW(name, text, MAX_PATH);
  return n > 0 && n < MAX_PATH ? utf8_of(std::wstring_view(text, n)) : std::string();
}

// The names the PC knows its user and itself by: they do not change while the game runs.
std::vector<std::string> pc_names() {
  std::vector<std::string> given = {env_of(L"USERNAME"), env_of(L"COMPUTERNAME"), env_of(L"USERDOMAIN")};
  std::string home = env_of(L"USERPROFILE");
  while (!home.empty() && (home.back() == '\\' || home.back() == '/')) home.pop_back();
  if (const std::size_t cut = home.find_last_of("\\/"); cut != std::string::npos) given.push_back(home.substr(cut + 1));
  return en::shell::report_names(given);
}

class Guard final : public en::overlay::ReportGuard {
 public:
  explicit Guard(Shell& s) : s_(s) { never_.names = pc_names(); }
  void fresh(const en::core::Core& core) {
    never_.hosts = ai_own_hosts(s_);
    if (std::string host = voice_own_host(s_); !host.empty()) never_.hosts.push_back(std::move(host));
    never_.tarnished = core.playthrough() ? std::string(core.playthrough()->name.view()) : std::string();
  }
  [[nodiscard]] std::string masked(std::string_view text, bool typed) const override {
    return en::shell::report_masked(typed ? ai_redact(s_, text) : ai_mask_keys(s_, text), never_);
  }
  [[nodiscard]] bool holds_key(std::string_view text) const override { return ai_mask_keys(s_, text) != text; }

 private:
  Shell& s_;
  en::shell::ReportNever never_;
};

constinit Guard* g_guard = nullptr;
constinit char g_today[11] = {};

}  // namespace

void report_facts(Shell& s, const en::core::Core& core, en::overlay::SpaceFacts& facts) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    if (g_guard == nullptr) g_guard = new Guard(s);
    g_guard->fresh(core);
    SYSTEMTIME t{};
    GetLocalTime(&t);  // the day, as the PC has it: a date and nothing else
    std::snprintf(g_today, sizeof g_today, "%04u-%02u-%02u", t.wYear % 10000u, t.wMonth % 100u, t.wDay % 100u);
    facts.today = g_today;
    facts.report = g_guard;  // both or neither: without the guard nothing is shared
  });
}

void report_tick(const Shell& s, en::overlay::Space& space, const std::wstring& grace_logs) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    if (std::optional<en::overlay::ReportSave> save = space.take_report_save()) {
      ReportWrite w{s.paths.data + L"\\reports", std::move(save->file), std::move(save->text)};
      if (!post_report_write(std::move(w))) space.report_saved({});
    }
    ReportWritten done;
    if (take_report_written(done)) space.report_saved(done.file);
    if (const std::optional<en::overlay::FolderAsk> ask = space.take_folder()) {
      const std::wstring below = own_files_folder(ask->person);
      if ((!ask->person.empty() && below.empty()) || !post_folder(ask->which, below)) space.folder_opened(false);
    }
    if (const std::optional<bool> opened = take_folder_opened()) space.folder_opened(*opened);
    if (const std::optional<en::overlay::LogsTo> to = space.take_logs_pack();
        to && !start_logs_pack(s, grace_logs, *to == en::overlay::LogsTo::Browser)) {
      space.logs_packed({}, 0, 0);
    }
    if (LogsPacked packed; take_logs_packed(packed)) {
      space.logs_packed(packed.ok ? std::string_view(packed.file) : std::string_view(), packed.files, packed.bytes,
                        std::move(packed.data), packed.pictures, packed.left);
    }
  });
}

}  // namespace eldennet
