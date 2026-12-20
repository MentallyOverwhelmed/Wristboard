// Wristboard emoji tables: 6 categories x 20 single-codepoint emojis.
#pragma once

namespace wristboard {

struct EmojiCategory {
  const char* key;    // stable identifier
  const char* chip;   // emoji used on the category chip
  const char* const* items;
  int count;
};

int emoji_category_count();
const EmojiCategory& emoji_category(int index);

}  // namespace wristboard
