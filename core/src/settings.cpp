#include "wristboard/settings.h"

#include <sstream>

namespace wristboard {

std::string serialize_settings(const KeyboardSettings& s) {
  std::ostringstream os;
  os << "v=1";
  os << ";lang=" << (s.language == Language::Spanish ? "es" : "en");
  const char* th = "dark";
  if (s.theme == ThemeId::Light) th = "light";
  else if (s.theme == ThemeId::Amoled) th = "amoled";
  os << ";theme=" << th;
  os << ";haptics=" << (s.haptics ? 1 : 0);
  os << ";preview=" << (s.key_preview ? 1 : 0);
  os << ";suggestions=" << (s.suggestions ? 1 : 0);
  os << ";autocorrect=" << (s.autocorrect ? 1 : 0);
  os << ";glide=" << (s.glide ? 1 : 0);
  return os.str();
}

KeyboardSettings deserialize_settings(const std::string& text) {
  KeyboardSettings s;
  std::stringstream ss(text);
  std::string item;
  auto truthy = [](const std::string& v) { return v == "1" || v == "true" || v == "on"; };
  while (std::getline(ss, item, ';')) {
    size_t eq = item.find('=');
    if (eq == std::string::npos) continue;
    std::string k = item.substr(0, eq);
    std::string v = item.substr(eq + 1);
    if (k == "lang") {
      s.language = v == "es" ? Language::Spanish : Language::English;
    } else if (k == "theme") {
      if (v == "light") s.theme = ThemeId::Light;
      else if (v == "amoled") s.theme = ThemeId::Amoled;
      else s.theme = ThemeId::Dark;
    } else if (k == "haptics") {
      s.haptics = truthy(v);
    } else if (k == "preview") {
      s.key_preview = truthy(v);
    } else if (k == "suggestions") {
      s.suggestions = truthy(v);
    } else if (k == "autocorrect") {
      s.autocorrect = truthy(v);
    } else if (k == "glide") {
      s.glide = truthy(v);
    }
  }
  return s;
}

}  // namespace wristboard
