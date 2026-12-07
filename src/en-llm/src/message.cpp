#include "en/llm/message.hpp"

#include <optional>
#include <stdexcept>

#include "en/proto/base64.hpp"

namespace en::llm {

using nlohmann::json;

namespace {

[[noreturn]] void bad(std::size_t index, const std::string& what) {
  throw std::invalid_argument("message " + std::to_string(index) + ": " + what);
}

Role parse_role(const json& value, std::size_t index) {
  if (!value.is_string()) bad(index, "\"role\" must be a string");
  const auto role = value.get<std::string>();
  if (role == "system" || role == "developer") return Role::System;
  if (role == "user") return Role::User;
  if (role == "assistant") return Role::Assistant;
  bad(index, "unknown role (expected system, user or assistant)");
}

// A mark is any non-empty cache label, true, or an OpenAI-style cache_control object.
bool marked(const json& object) {
  if (auto it = object.find("cache"); it != object.end()) {
    if (it->is_boolean()) return it->get<bool>();
    if (it->is_string()) return !it->get<std::string>().empty();
  }
  if (auto it = object.find("cache_break"); it != object.end() && it->is_boolean()) return it->get<bool>();
  if (auto it = object.find("cache_control"); it != object.end()) return it->is_object();
  return false;
}

// OpenAI's image part, inline only: {"type": "image_url", "image_url": {"url": "data:image/jpeg;base64,..."}}, or the
// URL as a string. The bytes must be the type the URL names.
Part parse_picture(const json& value, std::size_t index) {
  const json* url = nullptr;
  if (auto image = value.find("image_url"); image != value.end()) {
    if (image->is_string()) {
      url = &*image;
    } else if (image->is_object()) {
      if (auto u = image->find("url"); u != image->end()) url = &*u;
    }
  }
  if (url == nullptr || !url->is_string()) bad(index, "an image part needs \"image_url\": {\"url\": ...}");
  const std::string_view text = url->get_ref<const std::string&>();
  std::string_view type;
  for (const std::string_view t : {std::string_view("image/jpeg"), std::string_view("image/png")}) {
    if (text.starts_with("data:") && text.substr(5).starts_with(t) && text.substr(5 + t.size()).starts_with(";base64,")) {
      type = t;
    }
  }
  if (type.empty()) bad(index, "an image part must be a JPEG or PNG inline, as data:image/jpeg;base64,...");
  std::optional<std::string> bytes = en::proto::base64_decode(text.substr(5 + type.size() + 8));
  if (!bytes || bytes->empty()) bad(index, "an image part's data is not base64");
  if (picture_type(*bytes) != type) bad(index, "an image part's bytes are not the type its URL names");
  return Part::picture(std::move(*bytes));
}

Part parse_part(const json& value, std::size_t index) {
  if (value.is_string()) return Part{value.get<std::string>(), false};
  if (!value.is_object()) bad(index, "a content part must be text or an object");
  if (auto type = value.find("type"); type != value.end() && type->is_string() && type->get<std::string>() == "image_url") {
    return parse_picture(value, index);
  }
  auto text = value.find("text");
  if (text == value.end() || !text->is_string()) bad(index, "a content part needs a \"text\" string");
  if (auto type = value.find("type"); type != value.end() && (!type->is_string() || type->get<std::string>() != "text")) {
    bad(index, "only text and image parts are supported");
  }
  return Part{text->get<std::string>(), marked(value)};
}

Message parse_message(const json& value, std::size_t index) {
  if (!value.is_object()) bad(index, "must be an object");
  auto role = value.find("role");
  if (role == value.end()) bad(index, "needs a \"role\"");
  Message message;
  message.role = parse_role(*role, index);
  auto content = value.find("content");
  if (content == value.end()) bad(index, "needs a \"content\"");
  if (content->is_string()) {
    message.parts.push_back(Part{content->get<std::string>(), false});
  } else if (content->is_array()) {
    for (const json& part : *content) message.parts.push_back(parse_part(part, index));
  } else {
    bad(index, "\"content\" must be text or an array of parts");
  }
  if (message.has_picture() && message.role != Role::User) bad(index, "only a user message may hold a picture");
  if (auto parts = value.find("parts"); parts != value.end()) {
    // en-prompt's own form: its parts carry the breakpoints inside a merged message, which "content" cannot.
    if (!parts->is_array()) bad(index, "\"parts\" must be an array");
    if (message.has_picture()) bad(index, "en-prompt's \"parts\" carry no picture");
    std::vector<Part> listed;
    for (const json& part : *parts) {
      listed.push_back(parse_part(part, index));
      if (listed.back().is_picture()) bad(index, "en-prompt's \"parts\" carry no picture");
    }
    std::string text;
    for (const Part& part : listed) text.append(part.text);
    if (text != message.joined()) bad(index, "its \"parts\" do not join to its \"content\"");
    message.parts = std::move(listed);
  }
  if (marked(value) && !message.parts.empty()) message.parts.back().cache_break = true;
  normalise(message);
  return message;
}

}  // namespace

std::string picture_problem(const en::proto::ChatRequest& request) {
  std::size_t count = 0;
  for (const Message& message : request.messages) {
    for (const Part& part : message.parts) {
      if (!part.is_picture()) continue;
      if (request.slot != en::proto::kVision) return "a picture goes only on the vision slot";
      if (message.role != Role::User) return "only a user message may hold a picture";
      if (picture_type(part.image).empty()) return "a picture must be a JPEG or a PNG";
      if (part.image.size() > kMaxPictureBytes) return "a picture is larger than " + std::to_string(kMaxPictureBytes >> 20) + " MiB";
      if (++count > kMaxPictures) return "a request holds at most " + std::to_string(kMaxPictures) + " pictures";
    }
  }
  return {};
}

std::vector<Message> parse_messages(const json& document) {
  const json* list = &document;
  if (document.is_object()) {
    auto it = document.find("messages");
    if (it == document.end()) throw std::invalid_argument("expected an array of messages or {\"messages\": [...]}");
    list = &*it;
  }
  if (!list->is_array()) throw std::invalid_argument("\"messages\" must be an array");
  std::vector<Message> messages;
  messages.reserve(list->size());
  for (std::size_t i = 0; i < list->size(); ++i) messages.push_back(parse_message((*list)[i], i));
  if (messages.empty()) throw std::invalid_argument("there are no messages");
  return messages;
}

}  // namespace en::llm
