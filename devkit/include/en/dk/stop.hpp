#pragma once
// The caller's wish to stop, asked now and then by whatever takes long. The library starts no thread and reads no
// clock: a caller that wants a time limit looks at its own clock when it is asked.
namespace en::dk {

class StopToken {
 public:
  using Asked = bool (*)(const void* context) noexcept;

  constexpr StopToken() noexcept = default;  // never stops
  constexpr StopToken(Asked asked, const void* context) noexcept : asked_(asked), context_(context) {}

  [[nodiscard]] bool stop() const noexcept { return asked_ != nullptr && asked_(context_); }

 private:
  Asked asked_ = nullptr;
  const void* context_ = nullptr;
};

}  // namespace en::dk
