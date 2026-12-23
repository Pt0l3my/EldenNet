#pragma once
// The game's event scripts (0013 §15): their events, each event's steps with the numbers they work with, and which of
// those numbers come from whoever starts the event. The form is a lead (ER08 §4.1): a file bears it out when its
// tables follow each other without a gap and each event's steps and numbers begin where the last one's ended.
#include <cstdint>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct ScriptLimits {
  std::uint32_t max_events = 65'536;
  std::uint32_t max_steps = 4'000'000;
  std::uint32_t max_puts = 4'000'000;
};

// Holds views into the file's bytes, which have to outlive it.
class Script {
 public:
  struct Event {
    std::uint32_t number = 0;
    std::uint32_t first_step = 0, steps = 0;  // in steps()
    std::uint32_t first_put = 0, puts = 0;    // in puts()
  };
  struct Step {
    std::uint32_t bank = 0, kind = 0;     // what it does, by the game's own two numbers
    std::span<const std::byte> numbers;   // what it works with
  };
  // Bytes that the one who starts the event hands over, and where in a step's numbers they go.
  struct Put {
    std::uint32_t step = 0;  // of the event, from 0
    std::uint32_t to = 0, from = 0, bytes = 0;
  };

  // Faults: Malformed; Unsupported, for a file that isn't of the 64-bit form with small ends first; TooLarge.
  [[nodiscard]] static proto::Expected<Script, Fault> open(std::span<const std::byte> file,
                                                           const ScriptLimits& limits = {});

  [[nodiscard]] std::uint32_t version() const noexcept { return version_; }
  [[nodiscard]] const std::vector<Event>& events() const noexcept { return events_; }
  [[nodiscard]] const std::vector<Step>& steps() const noexcept { return steps_; }
  [[nodiscard]] const std::vector<Put>& puts() const noexcept { return puts_; }
  [[nodiscard]] std::span<const Step> steps_of(const Event& e) const noexcept {
    return std::span(steps_).subspan(e.first_step, e.steps);
  }
  [[nodiscard]] std::span<const Put> puts_of(const Event& e) const noexcept {
    return std::span(puts_).subspan(e.first_put, e.puts);
  }
  // The first event of that number; none has it: nullptr.
  [[nodiscard]] const Event* find(std::uint32_t number) const noexcept;

  // Tables that don't begin where the one before ended, and events whose steps or puts don't. 0 in a file that bears the
  // form out.
  [[nodiscard]] std::uint32_t amiss() const noexcept { return amiss_; }

 private:
  std::uint32_t version_ = 0, amiss_ = 0;
  std::vector<Event> events_;
  std::vector<std::uint32_t> by_number_;  // places in events_, the lowest number first
  std::vector<Step> steps_;
  std::vector<Put> puts_;
};

[[nodiscard]] bool looks_like_script(std::span<const std::byte> file) noexcept;

// The header's sixteen numbers: how many of each thing there are, and where they begin. For finding out why a file is
// none this reader knows; empty for a file too short to have them.
[[nodiscard]] std::vector<std::uint64_t> script_header(std::span<const std::byte> file);

}  // namespace en::dk
