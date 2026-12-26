#pragma once
// libvorbis's decoder: three heads, then packets of sound. Its state is given back whichever way the decoding ends.
#include <vorbis/codec.h>

#include <cstddef>

namespace en::dk {

class VorbisDecoder {
 public:
  VorbisDecoder() { vorbis_info_init(&info_), vorbis_comment_init(&comment_); }
  VorbisDecoder(const VorbisDecoder&) = delete;
  VorbisDecoder& operator=(const VorbisDecoder&) = delete;
  ~VorbisDecoder() {
    if (block_) vorbis_block_clear(&work_);
    if (begun_) vorbis_dsp_clear(&state_);
    vorbis_comment_clear(&comment_), vorbis_info_clear(&info_);
  }

  bool head(ogg_packet& p) { return vorbis_synthesis_headerin(&info_, &comment_, &p) == 0; }
  [[nodiscard]] long rate() const noexcept { return info_.rate; }  // with the first head, as the channels are
  [[nodiscard]] int channels() const noexcept { return info_.channels; }
  bool begin() {
    begun_ = true;  // libvorbis clears up after itself when this fails, and clearing it again does no harm
    if (vorbis_synthesis_init(&state_, &info_) != 0) return false;
    block_ = vorbis_block_init(&state_, &work_) == 0;
    return block_;
  }
  // One packet's sound, as take(a list of samples for each channel, how many of each). False: it can't be decoded.
  template <class Take>
  bool sound(ogg_packet& p, Take&& take) {
    if (vorbis_synthesis(&work_, &p) != 0 || vorbis_synthesis_blockin(&state_, &work_) != 0) return false;
    float** channels = nullptr;
    for (int n = 0; (n = vorbis_synthesis_pcmout(&state_, &channels)) > 0; vorbis_synthesis_read(&state_, n)) {
      take(channels, static_cast<std::size_t>(n));
    }
    return true;
  }

 private:
  vorbis_info info_;
  vorbis_comment comment_;
  vorbis_dsp_state state_{};
  vorbis_block work_{};
  bool begun_ = false, block_ = false;
};

}  // namespace en::dk
