// The journey's pictures, EldenNet's side (S14.3.e; WHY§1129; GraceUI D369, proposal 0021 §3): which stored moments
// ask GraceUI for a capture, the count each journey holds against the player's limit, and which capture stands for
// which moment until GraceUI tells its end. Portable and pure: the DLL asks GraceUI (overlay.hpp's capture) and
// gives a picture taken to the core, which alone writes the store (CoreInput::Picture, db::PutPicture).
//
// The rules (WHY§1129): a capture is asked for a moment the Journey draws (memory.hpp's moment_of: a talk ended, a
// fight beside, a death seen; a foe's fall seen, its step's (fight_of, S14.3.f); and the sighting or stage change a
// quest step stands at, once a session each), while it is fresh (its play time within kFreshMs of the newest
// snapshot's: an event the store path held while the file opened would otherwise stand for a later frame), and while
// its journey holds fewer pictures than the limit: at the limit it takes no more (the oldest never give way). The
// count is the store's (as last read) plus the captures waiting and those taken since that read; a journey's count
// unread asks nothing. GraceUI's Pictures switch on its Installed mods page is the one way to turn them off; a
// capture taken while it is off ends `off`. Keys are `j<journey>.s<event>`; a journey's pictures are forgotten
// together by the prefix `j<journey>.`, which no other journey's keys share.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include "en/overlay/memory.hpp"
#include "en/proto/snapshot.hpp"
#include "en/proto/store.hpp"

namespace en::overlay {

// A capture's crop (GraceUI's GraceUiCaptureRequest, D369): its top left and size in fractions of the frame's width and
// height, y down.
struct Crop {
  float x = 0;
  float y = 0;
  float w = 1;
  float h = 1;
  friend constexpr bool operator==(const Crop&, const Crop&) = default;
};

// The crop of a moment's picture (S14.3.e; WHY§1137, WHY§1159, WHY§1164): the box of a character standing at `feet`
// (a snapshot's position, at its feet) and kCropStandM above them, seen through the snapshot's camera at `aspect` (the
// display's width over its height), its middle at the box's and the box kCropFill of its height, in the frame's own
// shape (the same fraction each way, so the thumbnail's square middle is the character's), never less than kCropMinSide
// of the frame and moved, not shrunk, to lie inside it. None, for the whole frame: no camera or aspect, the feet or the
// head behind the camera, the box's middle off the screen, or a crop as large as the frame.
inline constexpr float kCropStandM = 2.0f;    // barks' label height: a standing figure with its head
inline constexpr float kCropFill = 0.6f;      // the figure's height, of the crop's
inline constexpr float kCropMinSide = 0.25f;  // of the frame each way: a sixteenth, GraceUI's least, is too few pixels
[[nodiscard]] std::optional<Crop> crop_of(const proto::CameraView& camera, const std::array<float, 3>& feet,
                                          float aspect) noexcept;

// The crop of a portrait (O243; S14.1.v): the square, in the display's pixels, that holds the band from `band.low_m` to
// `band.high_m` above a character's feet, seen through the camera its place was read with. A portrait is taken once and
// shown for the whole journey, so a moment that would make a poor one gives none and the next is tried: the band behind
// the camera, any of the square off the screen (never moved, unlike crop_of: half a face is no portrait), fewer than
// kPortraitMinPx on a side or less than GraceUI's least, or the Tarnished standing before it. Which way the character
// looks is not known: the snapshot has no facing.
struct PortraitBand {
  float low_m = 0.9f;   // a standing figure's chest
  float high_m = 2.1f;  // and a little above its head
};
inline constexpr float kPortraitMinPx = 256.0f;
inline constexpr float kPortraitLeast = 1.0f / 16.0f;   // of the frame each way (GraceUI's rule, D369)
inline constexpr float kShouldersM = 0.9f;              // the Tarnished's breadth, arms and arms' load in it
[[nodiscard]] std::optional<Crop> portrait_of(const proto::CameraView& camera, const std::array<float, 3>& feet,
                                              const PortraitBand& band, const std::array<float, 3>& player,
                                              float width_px, float height_px) noexcept;

// The portraits asked of GraceUI (O243): one waiting at a time, a try every kPortraitAgainMs at most, whatever became of
// the last. The core says whose is due (Core::portrait_due), portrait_of whether the moment is a good one.
class Portraits {
 public:
  struct Taken {
    std::uint16_t journey = 1;
    std::string persona;
  };
  // j<journey>.p.<persona>: under the journey's prefix, so its forget takes the portrait too, and never a moment's key.
  [[nodiscard]] static std::string key(std::uint16_t journey, std::string_view persona);
  [[nodiscard]] bool ready(std::uint64_t now_ms) const noexcept;  // none waiting, and long enough since the last try
  void tried(std::uint64_t now_ms) noexcept { tried_ms_ = now_ms; }  // a crop was asked of the camera, or a capture made
  // Whether `crop`, from the snapshot stamped `at`, lies where the snapshot before it had it, within kPortraitStill of
  // the frame each way: the capture is of a later frame, and a camera or a character on the move would leave the square
  // elsewhere. The first crop, one long after the last, and the same snapshot's again answer no.
  [[nodiscard]] bool still(const Crop& crop, std::uint64_t at) noexcept;
  void asked(std::uint64_t ticket, std::uint16_t journey, std::string persona);
  // The capture `ticket` ended: the portrait taken, or none (another's ticket, an end other than ok, a journey
  // forgotten meanwhile).
  [[nodiscard]] std::optional<Taken> ended(std::uint64_t ticket, std::uint32_t status);
  void forgotten(std::uint16_t journey);
  void reset() noexcept { waiting_.reset(); }  // the overlay went: no end will come

 private:
  struct Waiting {
    std::uint64_t ticket = 0;
    Taken what;
    bool forgotten = false;
  };
  std::optional<Waiting> waiting_;
  std::optional<std::uint64_t> tried_ms_;
  std::optional<Crop> last_;  // the newest snapshot's square, and its stamp
  std::uint64_t last_at_ = 0;
};
inline constexpr std::uint64_t kPortraitAgainMs = 2000;
inline constexpr std::uint64_t kPortraitNextMs = 1000;  // snapshots further apart than this tell nothing of stillness
inline constexpr float kPortraitStill = 0.015f;         // of the frame: 29 pixels of 1920

class Pictures {
 public:
  // The Journey page's setting (`journey.pictures`): pictures kept per journey. A picture and its thumbnail come to
  // roughly a tenth of a MiB, so the default is some 30 MiB a journey, within GraceUI's 256 MiB for a mod.
  static constexpr std::uint32_t kDefaultLimit = 300;
  static constexpr std::uint32_t kMinLimit = 10;
  static constexpr std::uint32_t kMaxLimit = 2000;
  // A moment older than this, by play time, against the newest snapshot's, asks no capture.
  static constexpr std::uint64_t kFreshMs = 3000;

  struct Ask {
    std::uint16_t journey = 1;
    proto::EventId event = 0;
    std::string key;   // j<journey>.s<event>
    std::string once;  // a sighting's or a stage change's step (persona and stage): tried once a session
    std::string persona;  // the moment's character, whom a crop frames (crop_of); none for a great foe felled
  };
  struct Taken {
    std::uint16_t journey = 1;
    proto::EventId event = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
  };

  // The limit, clamped to kMinLimit..kMaxLimit; a journey over it keeps what it has and takes no more.
  void set_limit(std::uint32_t limit) noexcept;
  [[nodiscard]] std::uint32_t limit() const noexcept { return limit_; }
  // The store's count of a journey's pictures, as the memory pages last read it (JourneyRow::pictures): the captures
  // taken before it are in it.
  void counted(std::uint16_t journey, std::uint32_t stored);
  // A stored event (a db::Append's), against the newest snapshot's play time: the capture to ask, or none. A sighting
  // (PersonaSeen) or a stage change (StageChanged) is drawn only as the moment a quest step stands at (memory.hpp's
  // add_quest_steps), so it asks one only when `lines` gives its stage a step that stands at such a moment, and only
  // once a session for each (tried): the step takes the first sighting's, and a later session's first sighting at the
  // same stage takes one that no step shows, within the limit.
  [[nodiscard]] std::optional<Ask> want(const proto::StoredEvent& ev, std::uint64_t play_ms,
                                        const StageLines& lines = {}) const;
  // An ask about to go to GraceUI, whatever its answer: a sighting's or a change's is not asked again this session.
  void tried(const Ask& ask);
  // GraceUI answered ok with `ticket`: the capture waits, and counts against its journey.
  void asked(const Ask& ask, std::uint64_t ticket);
  // A capture's end (GRACEUI_EVENT_CAPTURED): the picture to record when it was taken (GRACEUI_CAPTURE_OK) for a moment
  // still waiting; none for any other end, or for a ticket not ours (a journey forgotten since).
  [[nodiscard]] std::optional<Taken> ended(std::uint64_t ticket, std::uint32_t status, std::uint32_t width,
                                           std::uint32_t height);
  // A journey's forget: its captures waiting dropped (GraceUI ends each `failed`), its count back to none taken.
  void forgotten(std::uint16_t journey);
  // GraceUI gone, or its pictures not offered: nothing waits.
  void reset() noexcept { waiting_.clear(); }
  // What the journey holds now, for the log and the tests; none while unread.
  [[nodiscard]] std::optional<std::uint32_t> held(std::uint16_t journey) const;
  [[nodiscard]] std::size_t waiting() const noexcept { return waiting_.size(); }

  [[nodiscard]] static std::string key(std::uint16_t journey, proto::EventId event);
  [[nodiscard]] static std::string prefix(std::uint16_t journey);

 private:
  struct Count {
    std::uint32_t stored = 0;  // the store's, as last read
    std::uint32_t taken = 0;   // taken since that read
  };
  std::uint32_t limit_ = kDefaultLimit;
  std::map<std::uint16_t, Count> counts_;
  std::map<std::uint64_t, Ask> waiting_;  // by ticket: GraceUI keeps three waiting at most
  std::set<std::pair<std::uint16_t, std::string>> once_;  // by journey: the sightings' and changes' tried
};

}  // namespace en::overlay
