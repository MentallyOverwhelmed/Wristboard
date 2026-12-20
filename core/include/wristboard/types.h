// Wristboard core — portable (host + Tizen) types and UTF-8 helpers.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace wristboard {

constexpr int kScreenW = 360;
constexpr int kScreenH = 360;
constexpr double kScreenCx = 180.0;
constexpr double kScreenCy = 180.0;
constexpr double kScreenR = 180.0;

struct Color {
  double r = 0.0, g = 0.0, b = 0.0, a = 1.0;
};

inline Color rgb(int r, int g, int b, double a = 1.0) {
  return Color{r / 255.0, g / 255.0, b / 255.0, a};
}

inline Color hex_rgb(unsigned int v, double a = 1.0) {
  return rgb((int)((v >> 16) & 0xFF), (int)((v >> 8) & 0xFF), (int)(v & 0xFF), a);
}

struct Rect {
  double x = 0.0, y = 0.0, w = 0.0, h = 0.0;
  double cx() const { return x + w * 0.5; }
  double cy() const { return y + h * 0.5; }
  double right() const { return x + w; }
  double bottom() const { return y + h; }
  bool contains(double px, double py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
  Rect inset(double d) const { return Rect{x + d, y + d, w - 2 * d, h - 2 * d}; }
};

enum class Language { English = 0, Spanish = 1 };
enum class ThemeId { Dark = 0, Light = 1, Amoled = 2 };
enum class ReturnKey { Default, Done, Go, Search, Send, Next, Join, Login, SignIn };
enum class InputMode { Text, NumberOnly, Phone };

inline const char* language_code(Language l) { return l == Language::Spanish ? "ES" : "EN"; }
inline const char* language_name(Language l) {
  return l == Language::Spanish ? "Espa\u00f1ol" : "English (US)";
}
inline const char* language_tag(Language l) { return l == Language::Spanish ? "es_ES" : "en_US"; }
inline const char* theme_name(ThemeId t) {
  switch (t) {
    case ThemeId::Light: return "Light";
    case ThemeId::Amoled: return "AMOLED";
    default: return "Dark";
  }
}

// ---------- UTF-8 helpers ----------

// Decodes one UTF-8 codepoint at byte index i and advances i past it.
uint32_t utf8_next(const std::string& s, size_t& i);
// Appends a codepoint encoded as UTF-8.
void utf8_append(std::string* out, uint32_t cp);
// Byte index of the start of the codepoint that ends at byte index `end`.
size_t utf8_prev_boundary(const std::string& s, size_t end);
// Removes the last `count` codepoints and returns the removed suffix.
std::string utf8_pop_back(std::string* s, int count);
// Number of codepoints.
size_t utf8_length(const std::string& s);
// Codepoints vector.
std::vector<uint32_t> utf8_codepoints(const std::string& s);

// Lowercase a UTF-8 string (ASCII + Latin-1 accented Spanish letters).
std::string utf8_lower(std::string s);
// Uppercase first codepoint (ASCII + Spanish accented).
std::string utf8_upper_first(const std::string& s);
// Uppercase every codepoint (ASCII + Spanish accented).
std::string utf8_upper(std::string s);
// Removes diacritics from Spanish accented letters (á->a, ñ->n, ü->u).
std::string fold_accents(const std::string& s);

// True if the string contains only letters (ASCII or Spanish accented) and
// optionally apostrophes.
bool is_word_text(const std::string& s);

}  // namespace wristboard
