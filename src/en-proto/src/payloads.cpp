// The words of AI › Payloads (payloads.hpp) that the plain data needs: a request's label by its place in its call.
// Drafts for the owner's review.
#include "en/proto/payloads.hpp"

namespace en::proto {

std::string request_words(std::size_t index) {
  if (index == 0) return "First request";
  if (index == 1) return "Regeneration";
  return "Request " + std::to_string(index + 1);
}

}  // namespace en::proto
