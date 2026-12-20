// Wristboard settings persistence: tiny key=value serializer shared by the
// IME shell and the Lab app.
#pragma once

#include <string>

#include "wristboard/types.h"

namespace wristboard {

struct KeyboardSettings {
  Language language = Language::English;
  ThemeId theme = ThemeId::Dark;
  bool haptics = true;
  bool key_preview = true;
  bool suggestions = true;
  bool autocorrect = true;
  bool glide = true;
};

std::string serialize_settings(const KeyboardSettings& s);
// Missing or malformed fields keep their default values.
KeyboardSettings deserialize_settings(const std::string& text);

}  // namespace wristboard
