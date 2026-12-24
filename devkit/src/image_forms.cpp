#include "en/dk/image_forms.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <utility>

#include "en/dk/bnd4.hpp"

namespace en::dk {
namespace {

using Bytes = std::vector<std::byte>;

class Counter {
 public:
  explicit Counter(const GameFiles& files) noexcept : files_(&files) {}

  // A pack as it lies in the archives, unpacked: a pack of textures, or a binder with such packs among its files.
  void take(const proto::Expected<Bytes, Fault>& pack) {
    ++out.taken;
    held_ = 0;
    if (const auto fault = pack ? opened(*pack) : std::optional(pack.error())) {
      if (out.unread++ == 0) out.why = *fault;
      return;
    }
    out.largest = std::max(out.largest, held_);
    for (const auto& [form, images] : seen_) forms_[form] += images;
    out.images += images_;
    out.odd += odd_;
    if (!out.odd_why) out.odd_why = odd_why_;
  }

  ImageForms done() {
    for (const auto& [form, images] : forms_) {
      const auto& [format, code, width, height, levels] = form;
      out.forms.push_back({format, code, width, height, levels, images});
    }
    std::stable_sort(out.forms.begin(), out.forms.end(),
                     [](const ImageForm& a, const ImageForm& b) { return a.images > b.images; });
    return std::move(out);
  }

  ImageForms out;

 private:
  using Form = std::tuple<PixelFormat, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t>;

  // What a pack holds counts once all of it was read.
  std::optional<Fault> opened(const Bytes& pack) {
    seen_.clear();
    images_ = odd_ = 0;
    odd_why_.reset();
    held_ = pack.size();
    if (!looks_like_binder(pack)) return textures(pack);
    const auto binder = open_binder(pack);
    if (!binder) return binder.error();
    for (const Binder::File& f : binder->files()) {
      if (!f.packed) {
        if (!looks_like_textures(f.bytes)) continue;
        if (const auto fault = textures(f.bytes)) return fault;
        continue;
      }
      const auto inner = files_->opened(Bytes(f.bytes.begin(), f.bytes.end()));
      if (!inner) return inner.error();
      held_ += inner->size();
      if (!looks_like_textures(*inner)) continue;
      if (const auto fault = textures(*inner)) return fault;
    }
    return std::nullopt;
  }

  std::optional<Fault> textures(std::span<const std::byte> pack) {
    const auto list = open_textures(pack);
    if (!list) return list.error();
    for (const Texture& t : *list) {
      ++images_;
      const auto image = read_dds(t.file);
      if (!image) {
        if (odd_++ == 0) odd_why_ = image.error();
        continue;
      }
      ++seen_[{image->format, image->format == PixelFormat::Other ? image->code : 0, image->width, image->height,
               image->levels}];
    }
    return std::nullopt;
  }

  const GameFiles* files_;
  std::map<Form, std::uint32_t> forms_, seen_;  // of all packs, and of the one at hand
  std::uint32_t images_ = 0, odd_ = 0;
  std::optional<Fault> odd_why_;
  std::uint64_t held_ = 0;
};

// `most` of `packs`, spread evenly.
std::vector<std::uint32_t> spread(std::uint32_t packs, std::uint32_t most) {
  std::vector<std::uint32_t> out(std::min(packs, most));
  for (std::uint32_t i = 0; i < out.size(); ++i) {
    out[i] = static_cast<std::uint32_t>(std::uint64_t{i} * packs / out.size());
  }
  return out;
}

struct Icons {  // the icons' binder in two at one place
  Bytes first;  // what the list lies in
  Binder list;
  Entry second;
};

proto::Expected<ImageForms, Fault> icons(const GameFiles& files, std::uint32_t most) {
  Counter counter(files);
  std::vector<Icons> binders;
  std::vector<std::pair<std::size_t, std::uint32_t>> named, others;  // a binder, and a file of it
  std::set<std::uint32_t> numbers;
  for (std::uint8_t place = 0; place < kPackPlaces; ++place) {
    auto first = files.read(icons_path(place, false));
    if (!first && first.error().kind == FaultKind::NotFound) continue;
    if (!first) return proto::Unexpected{first.error()};
    auto second = files.find(icons_path(place, true));
    if (!second) return proto::Unexpected{second.error()};
    auto list = open_split_binder(*first, second->stored());
    if (!list) return proto::Unexpected{list.error()};
    const auto all = list->files();
    for (std::uint32_t i = 0; i < all.size(); ++i) {
      const auto number = icon_number(list->name(all[i]));
      (number ? named : others).emplace_back(binders.size(), i);
      if (number) numbers.insert(*number);
    }
    counter.out.places[place] = static_cast<std::uint32_t>(all.size());
    binders.push_back(
        {std::move(*first), std::move(*list), std::move(*second)});  // the list points into bytes that stay
  }
  counter.out.packs = static_cast<std::uint32_t>(named.size() + others.size());
  counter.out.others = static_cast<std::uint32_t>(others.size());
  counter.out.numbers = static_cast<std::uint32_t>(numbers.size());
  const auto& packs = named.empty() ? others : named;
  for (const std::uint32_t i : spread(static_cast<std::uint32_t>(packs.size()), most)) {
    const Icons& binder = binders[packs[i].first];
    const Binder::File& f = binder.list.files()[packs[i].second];
    counter.take(files.read_inner(binder.second, f.at, f.stored));
  }
  return counter.done();
}

proto::Expected<ImageForms, Fault> characters(const GameFiles& files, std::uint32_t most) {
  Counter counter(files);
  std::vector<std::pair<std::uint16_t, std::uint8_t>> packs;
  for (std::uint16_t number = 0; number < 10'000; ++number) {
    const std::size_t before = packs.size();
    for (std::uint8_t place = 0; place < kPackPlaces; ++place) {
      const auto there = files.find(character_images_path(number, place));
      if (!there && there.error().kind == FaultKind::NotFound) continue;
      if (!there) return proto::Unexpected{there.error()};
      packs.emplace_back(number, place);
      ++counter.out.places[place];
    }
    if (packs.size() > before) ++counter.out.numbers;
  }
  counter.out.packs = static_cast<std::uint32_t>(packs.size());
  for (const std::uint32_t i : spread(counter.out.packs, most)) {
    counter.take(files.read(character_images_path(packs[i].first, packs[i].second)));
  }
  return counter.done();
}

}  // namespace

proto::Expected<ImageForms, Fault> image_forms(const GameFiles& files, PackKind kind, std::uint32_t most) {
  auto out = kind == PackKind::Icons ? icons(files, most) : characters(files, most);
  if (out && out->taken == 0) return proto::Unexpected{Fault{FaultKind::NotFound, 0, 0, most}};
  return out;
}

}  // namespace en::dk
