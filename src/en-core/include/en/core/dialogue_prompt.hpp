#pragma once
// The dialogue prompt's renderer, part A's (NPC §7.1 to §7.3; DESIGN §8.3): prompt.hpp's PromptRenderer, for real, on
// en-prompt over the content pack's templates held in memory (MemorySource: en-core does no I/O, ARCH §2.3).
//
// The prompt is the folder prompts/dialogue/, one numbered part per block, put together in kPromptOrder: 02 identity,
// 03 the private self, 04 the voice (with prompts/registers/<r>), 01 the world frame, 05 the contract (a breakpoint
// after it), 05b as things stand now (cache B after it; all of these system), 06 earlier and now (history as
// user and assistant messages), 07 what you know now, 08 the Tarnished as you know them, 09 here and now, 10 the recap
// and 11 the task (user). Consecutive messages of one role are merged with a blank line, keeping the breakpoints.
//
// The template data is built here from the context, with every name always present (null, "" or [] when unset), so a
// template's names are fixed and checked when the pack loads (src/en-core/src/prompt/README.md lists them). The
// record's fields are read with their types checked: a field of the wrong type refuses the render, naming the field,
// never its value.
// The Tarnished's words enter quoted; no input carries the player's name, which appears in no prompt until told
// (DESIGN §8.8; the told-name line of block 8 comes with memory, v0.3).
//
// Budgets (§7.3): each block's estimate against its cap; blocks 6 and 9 are trimmed to their caps (840 and 210), and
// then, while the whole is over the 3,520 target: block 6's oldest first (the previous conversation's lines, then this
// conversation's oldest exchanges, always keeping the last two), then block 9's nearby others (the last listed first).
// Keepsakes (block 8) and block 7's topic lines sit between them (the lightest keepsake, then the last topic line;
// block 7 is first trimmed to its own cap of 1,000, and its since-line, cue and `always` lines never are). Past the
// hard cap of 4,220 after every trim the render is refused (OverCap). The other blocks are never trimmed; one over
// its cap is reported, not refused. Block 2 is checked whole when the pack loads instead (WHY§388; speech_content.hpp):
// past its 130 an error for shipped and test content, a warning for the player's own files. Block 11 carries one tic
// note at most, the newest.
// An own-initiative line (DialogueContext::unasked, v0.4) renders nothing for block 10 and the optional part
// 11_unasked for block 11, against a cap of 120 (NPC §7.8; W5 at load, speech_content.hpp).
// The same context renders byte for byte the same (T5).
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/core/prompt.hpp"

namespace en::core {

enum class Block : std::uint8_t {
  Frame,      // 1
  Identity,   // 2
  Private,    // 3
  Voice,      // 4
  Contract,   // 5
  Standing,   // 5b
  History,    // 6
  Knowledge,  // 7
  Tarnished,  // 8
  Scene,      // 9
  Recap,      // 10
  Task,       // 11
};
inline constexpr std::size_t kBlockCount = 12;

struct BlockSpec {
  Block block;
  std::string_view number;  // the part's prefix in prompts/dialogue/, and the block's name in the design: "05b"
  std::uint16_t cap;        // tokens (§7.3)
};
inline constexpr std::array<BlockSpec, kBlockCount> kBlocks = {{
    {Block::Frame, "01", 450},
    {Block::Identity, "02", 130},  // 120 until the name opened every one (O254, 2026-12-25)
    {Block::Private, "03", 350},
    {Block::Voice, "04", 230},
    {Block::Contract, "05", 110},
    {Block::Standing, "05b", 200},
    {Block::History, "06", 840},  // 900 in NPC §7.3 until O181: block 11's Recall ask took 60 of it
    {Block::Knowledge, "07", 1000},  // 280 until O204 (2026-12-06): room for the pick's ten lines, to trim back later
    {Block::Tarnished, "08", 450},
    {Block::Scene, "09", 210},
    {Block::Recap, "10", 120},
    {Block::Task, "11", 130},  // 40, then 70 (WHY§388): the Recall ask (O181), the ask, one tic note and a reminder
}};
// The order in which they stand in the prompt: who the persona is comes first, by name, then how people speak here (the
// owner, 2026-12-25). Until then block 1 opened every prompt, so that a provider could keep its start for everybody; the
// start is each persona's own now, and what two of them share is some 300 tokens fewer.
inline constexpr std::array<Block, kBlockCount> kPromptOrder = {
    Block::Identity, Block::Private,   Block::Voice,     Block::Frame, Block::Contract, Block::Standing,
    Block::History,  Block::Knowledge, Block::Tarnished, Block::Scene, Block::Recap,    Block::Task};
// 2,800 and 3,500 until O204: each rose by block 7's 720, so the wider block trims no history sooner.
inline constexpr std::uint32_t kPromptTarget = 3520;
inline constexpr std::uint32_t kPromptHardCap = 4220;
// The caps' sum stays within the hard cap (NPC §4.5; 3,490 since WHY§388 and O181, 4,210 since O204, 4,220 since O254).
inline constexpr std::uint32_t kBlockCapsSum = [] {
  std::uint32_t sum = 0;
  for (const BlockSpec& b : kBlocks) sum += b.cap;
  return sum;
}();
static_assert(kBlockCapsSum == 4220 && kBlockCapsSum <= kPromptHardCap);
// The player's note to a profile (its `instructions`: at most 35 words, 210 characters) has room of its own, so that no
// voice is cut for it (O109 (b)): where one stands, block 4's cap, the target and the hard cap are this much higher.
// No shipped profile holds `instructions`.
inline constexpr std::uint16_t kNoteRoom = 70;
// Block 11's room for the game's own lines to be told on a turn (proposal 0017 §4) and the words that hand them over.
inline constexpr std::uint16_t kPassageRoom = 210;
// And its room for the sentence on a deed the newest line asks for (asked_deed.hpp), on that turn alone.
inline constexpr std::uint16_t kDeedRoom = 50;
// And for the sentence on a line they have answered before (said_again.hpp), likewise.
inline constexpr std::uint16_t kAgainRoom = 60;
// Block 9's room for each entry of the persona's own list (talk_rows.hpp; O285), and for the words before them.
inline constexpr std::uint16_t kOfferRoom = 12;
// And for the sentence that their goods lie open, on the turn that asked for them (goods_asked.hpp).
inline constexpr std::uint16_t kGoodsRoom = 28;
inline constexpr std::size_t kKeptExchanges = 2;
inline constexpr std::array<std::string_view, 5> kRegisters = {"archaic-regal", "formal", "colloquial", "broken",
                                                               "chant"};

struct BlockReport {
  Block block = Block::Frame;
  std::uint32_t tokens = 0;  // its own messages' estimate, after any trim
  bool over_cap = false;
};

// What a render did, for the tools, the eval and the debug view.
struct PromptReport {
  RenderedPrompt prompt;
  std::array<BlockReport, kBlockCount> blocks{};
  std::uint32_t earlier_trimmed = 0;    // lines of 6 (a) left out
  std::uint32_t exchanges_trimmed = 0;  // exchanges of 6 (b) left out
  std::uint32_t nearby_trimmed = 0;     // nearby others of block 9 left out
  std::uint32_t topics_trimmed = 0;     // block 7's lines chosen by topic left out, the last first
};

class DialoguePrompt final : public PromptRenderer {
 public:
  // The pack's templates by name from the pack's root ("prompts/dialogue/01_world_frame.md",
  // "prompts/registers/formal.md", ...); names outside prompts/ are ignored. Every block's part must be there and no
  // other numbered part, each register's file, and the dialogue folder must lint clean against the data's names.
  [[nodiscard]] static proto::Expected<std::unique_ptr<DialoguePrompt>, PromptError> load(
      const std::map<std::string, std::string>& templates);
  ~DialoguePrompt() override;
  DialoguePrompt(const DialoguePrompt&) = delete;
  DialoguePrompt& operator=(const DialoguePrompt&) = delete;

  [[nodiscard]] proto::Expected<RenderedPrompt, PromptError> render(const DialogueContext& context) const override;
  [[nodiscard]] proto::Expected<PromptReport, PromptError> report(const DialogueContext& context) const;
  // One block's estimate, rendered alone: the content's load checks each persona's block 2 against its cap with it
  // (speech_content.hpp; WHY§388).
  [[nodiscard]] proto::Expected<std::uint32_t, PromptError> block_tokens(const DialogueContext& context,
                                                                         Block block) const;
  // The pack has prompts/dialogue/11_unasked (NPC §7.8): own lines can render.
  [[nodiscard]] bool has_unasked() const noexcept;
  // And prompts/dialogue/11_taken (proposal 0018 §4): the game's own lines can be said in a person's own words.
  [[nodiscard]] bool has_taken() const noexcept;
  [[nodiscard]] bool has_question() const noexcept;

  struct Impl;

 private:
  explicit DialoguePrompt(std::unique_ptr<Impl> impl);
  std::unique_ptr<Impl> impl_;
};

// The template data a context gives, before any trim (src/en-core/src/prompt/README.md lists its names).
[[nodiscard]] proto::Expected<nlohmann::json, PromptError> dialogue_data(const DialogueContext& context);

}  // namespace en::core
