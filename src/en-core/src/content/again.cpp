// The overrides folder read again (content_again.hpp; ARCH §11.6).
#include "en/core/content_again.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

namespace en::core {

namespace {

bool players_own(const ContentFile& f) {
  return f.origin == ContentOrigin::Override && layer_target(f.path).has_value();
}

std::map<std::string_view, std::string_view> overrides_of(std::span<const ContentFile> files) {
  std::map<std::string_view, std::string_view> out;
  for (const ContentFile& f : files) {
    if (f.origin == ContentOrigin::Override) out.insert_or_assign(f.path, f.text);
  }
  return out;
}

}  // namespace

bool same_overrides(std::span<const ContentFile> a, std::span<const ContentFile> b) {
  return overrides_of(a) == overrides_of(b);
}

LastLoaded::LastLoaded(std::span<const ContentFile> files) {
  for (const ContentFile& f : files) {
    if (players_own(f)) versions_.insert_or_assign(f.path, Version{f.text, false});
  }
}

void LastLoaded::checked(const std::string& path, std::string text) {
  versions_.insert_or_assign(path, Version{std::move(text), true});
}

ContentAgain LastLoaded::make(std::vector<ContentFile> files, Realm realm) {
  ContentAgain out{std::move(files), {}, proto::Unexpected{std::vector<ContentError>{}}};
  const auto known = [&](const ContentFile& f) {
    const auto it = versions_.find(f.path);
    return it != versions_.end() && it->second.text == f.text;
  };
  std::vector<ContentFile> load = out.files;
  std::map<std::string, Version> next;
  // The check is a whole load of its own, made only when a file of the player's is new or changed.
  std::map<std::string, LayerCheck> checks;
  if (std::any_of(load.begin(), load.end(), [&](const ContentFile& f) { return players_own(f) && !known(f); })) {
    checks = check_layers(out.files);
  }
  for (ContentFile& f : load) {
    if (!players_own(f)) continue;
    const auto was = versions_.find(f.path);
    const auto check = checks.find(f.path);
    if (check == checks.end()) {
      if (was != versions_.end()) next.insert_or_assign(f.path, was->second);
      continue;
    }
    if (check->second.ok()) {
      next.insert_or_assign(f.path, Version{f.text, true});
      continue;
    }
    if (was == versions_.end() || known(f)) continue;  // refused alone, with nothing to go back to
    // The content is down for another file's error: the load below says so, and nothing is known of this one.
    const bool down = std::any_of(check->second.findings.begin(), check->second.findings.end(),
                                  [](const LayerFinding& x) { return x.problem == LayerProblem::ContentDown; });
    if (down) {
      next.insert_or_assign(f.path, was->second);
      continue;
    }
    const ContentFile before{f.path, was->second.text, ContentOrigin::Override};
    if (!was->second.checked && !check_layer(out.files, before).ok()) continue;
    next.insert_or_assign(f.path, Version{was->second.text, true});
    out.held.insert(out.held.end(), check->second.findings.begin(), check->second.findings.end());
    f.text = was->second.text;
  }
  out.parts = make_content(load, realm);
  if (out.parts) {
    versions_ = std::move(next);
  } else {
    out.held.clear();  // the content in use stays, whole
  }
  return out;
}

}  // namespace en::core
