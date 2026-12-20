#include "wristboard/layout.h"

#include <cmath>

#include "wristboard/emoji.h"

namespace wristboard {

void circle_chord(double y, double* left, double* right) {
  double dy = y - kScreenCy;
  double d2 = kScreenR * kScreenR - dy * dy;
  if (d2 <= 0.0) {
    if (left) *left = kScreenCx;
    if (right) *right = kScreenCx;
    return;
  }
  double half = std::sqrt(d2);
  if (left) *left = kScreenCx - half;
  if (right) *right = kScreenCx + half;
}

namespace {

constexpr double kRow1Y = 108.0;   // top of the key box (h = 43)
constexpr double kRow2Y = 157.0;
constexpr double kRow3Y = 206.0;
constexpr double kRow4Y = 256.0;
constexpr double kKeyH = 43.0;
constexpr double kActionRowH = 52.0;

struct LangDef {
  const char* row1;
  const char* row2;
  const char* row3;
};

const LangDef kEnglishLayout = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
const LangDef kSpanishLayout = {"qwertyuiop", "asdfghjkl\xC3\xB1", "zxcvbnm"};

// Long-press alternates for Latin letters (precomposed codepoints).
const char* letter_alternates(const std::string& lower) {
  static const struct {
    const char* key;
    const char* alts;
  } kAlts[] = {
      {"a", "\xC3\xA1\xC3\xA0\xC3\xA2\xC3\xA4\xC3\xA3"},  // á à â ä ã
      {"e", "\xC3\xA9\xC3\xA8\xC3\xAA\xC3\xAB"},          // é è ê ë
      {"i", "\xC3\xAD\xC3\xAC\xC3\xAE\xC3\xAF"},          // í ì î ï
      {"o", "\xC3\xB3\xC3\xB2\xC3\xB4\xC3\xB6\xC3\xB5"},  // ó ò ô ö õ
      {"u", "\xC3\xBA\xC3\xB9\xC3\xBB\xC3\xBC"},          // ú ù û ü
      {"n", "\xC3\xB1"},                                  // ñ
      {"c", "\xC3\xA7"},                                  // ç
      {"y", "\xC3\xBD\xC3\xBF"},                          // ý ÿ
  };
  for (const auto& a : kAlts) {
    if (lower == a.key) return a.alts;
  }
  return "";
}

std::vector<Key> build_letters(const LayoutInput& in) {
  std::vector<Key> keys;
  const LangDef& def = in.language == Language::Spanish ? kSpanishLayout : kEnglishLayout;

  auto add_row = [&](const std::string& letters, double x0, double x1, double y, double h,
                     bool is_letter_row) {
    int n = 0;
    {
      size_t i = 0;
      while (i < letters.size()) {
        utf8_next(letters, i);
        ++n;
      }
    }
    if (n <= 0) return;
    double gap = n >= 10 ? 4.0 : (n == 9 ? 5.0 : 6.0);
    double kw = (x1 - x0 - gap * (n - 1)) / (double)n;
    size_t i = 0;
    int idx = 0;
    while (i < letters.size()) {
      size_t start = i;
      utf8_next(letters, i);
      std::string lower = letters.substr(start, i - start);
      Key k;
      k.kind = KeyKind::Letter;
      k.rect = Rect{x0 + idx * (kw + gap), y, kw, h};
      k.lower = lower;
      k.label = in.shift ? utf8_upper(lower) : lower;
      k.action = in.shift ? utf8_upper(lower) : lower;
      std::string alts = letter_alternates(lower);
      k.alt = in.shift ? utf8_upper(alts) : alts;
      keys.push_back(k);
      ++idx;
    }
    (void)is_letter_row;
  };

  // Row 1: 10 letters spanning the widest chord of the upper circle.
  add_row(def.row1, 15.5, 344.5, kRow1Y, kKeyH, true);

  // Row 2: 9 letters in English (inset), 10 letters in Spanish (same width as row 1).
  if (in.language == Language::Spanish) {
    add_row(def.row2, 14.5, 345.5, kRow2Y, kKeyH, true);
  } else {
    add_row(def.row2, 16.0, 344.0, kRow2Y, kKeyH, true);
  }

  // Row 3: 7 letters centered.
  add_row(def.row3, 46.0, 314.0, kRow3Y, kKeyH, true);

  // Row 4: shift, space, backspace (hugging the bottom curve).
  Key shift;
  shift.kind = KeyKind::Shift;
  shift.rect = Rect{58.0, kRow4Y, 52.0, kActionRowH};
  keys.push_back(shift);

  Key space;
  space.kind = KeyKind::Space;
  space.rect = Rect{116.0, kRow4Y + 4.0, 128.0, 44.0};
  keys.push_back(space);

  Key back;
  back.kind = KeyKind::Backspace;
  back.rect = Rect{250.0, kRow4Y, 52.0, kActionRowH};
  keys.push_back(back);

  return keys;
}

void add_symbol_row(std::vector<Key>& keys, const std::vector<std::string>& syms, double x0,
                    double x1, double y, double h, double gap) {
  int n = (int)syms.size();
  if (n <= 0) return;
  double kw = (x1 - x0 - gap * (n - 1)) / (double)n;
  for (int i = 0; i < n; ++i) {
    Key k;
    k.kind = KeyKind::Symbol;
    k.rect = Rect{x0 + i * (kw + gap), y, kw, h};
    k.label = syms[i];
    k.action = syms[i];
    if (syms[i] == "?") k.alt = "\xC2\xBF";       // ¿
    else if (syms[i] == "!") k.alt = "\xC2\xA1";  // ¡
    else if (syms[i] == ".") k.alt = "\xE2\x80\xA6";  // …
    else if (syms[i] == "-") k.alt = "\xE2\x80\x94";  // —
    else if (syms[i] == "'") k.alt = "\xE2\x80\x99";  // ’
    keys.push_back(k);
  }
}

std::vector<Key> build_symbols(const LayoutInput& in, bool more) {
  (void)in;
  std::vector<Key> keys;
  const double kh = kKeyH;

  if (!more) {
    add_symbol_row(keys, {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"}, 15.5, 344.5, kRow1Y, kh, 4.0);
    add_symbol_row(keys, {"@", "#", "$", "_", "&", "-", "+", "(", ")", "/"}, 14.5, 345.5, kRow2Y, kh, 4.0);
    add_symbol_row(keys, {"=", "*", "\"", "'", ":", ";", "!", "?"}, 46.0, 314.0, kRow3Y, kh, 3.2);
  } else {
    add_symbol_row(keys,
                   {"~", "`", "|", "\xE2\x80\xA2", "\xE2\x88\x9A", "\xCF\x80", "\xC3\xB7",
                    "\xC3\x97", "\xC2\xA7", "\xE2\x88\x86"},
                   15.5, 344.5, kRow1Y, kh, 4.0);
    add_symbol_row(keys,
                   {"\xC2\xA3", "\xC2\xA2", "\xE2\x82\xAC", "\xC2\xA5", "^", "\xC2\xB0", "=", "{", "}"},
                   16.0, 344.0, kRow2Y, kh, 5.0);
    add_symbol_row(keys,
                   {"\xC2\xA9", "\xC2\xAE", "\xE2\x84\xA2", "\xE2\x9C\x93", "[", "]", "<", ">"},
                   46.0, 314.0, kRow3Y, kh, 3.2);
  }

  // Row 4: symbols toggle, comma, space, period, backspace.
  Key mode;
  mode.kind = more ? KeyKind::SymbolsBack : KeyKind::SymbolsMore;
  mode.rect = Rect{50.0, kRow4Y + 4.0, 50.0, 44.0};
  mode.label = more ? "?123" : "=\\<";
  keys.push_back(mode);

  Key comma;
  comma.kind = KeyKind::Symbol;
  comma.rect = Rect{104.0, kRow4Y + 4.0, 30.0, 44.0};
  comma.label = ",";
  comma.action = ",";
  keys.push_back(comma);

  Key space;
  space.kind = KeyKind::Space;
  space.rect = Rect{138.0, kRow4Y + 4.0, 84.0, 44.0};
  keys.push_back(space);

  Key period;
  period.kind = KeyKind::Symbol;
  period.rect = Rect{226.0, kRow4Y + 4.0, 30.0, 44.0};
  period.label = ".";
  period.action = ".";
  period.alt = "\xE2\x80\xA6";
  keys.push_back(period);

  Key back;
  back.kind = KeyKind::Backspace;
  back.rect = Rect{260.0, kRow4Y + 4.0, 48.0, 44.0};
  keys.push_back(back);

  return keys;
}

std::vector<Key> build_emoji(const LayoutInput& in) {
  std::vector<Key> keys;

  // Category chips: 6 chips of 42x32 spanning x = 44..316.
  int cats = emoji_category_count();
  double gap = 4.0;
  double chip_w = 42.0, chip_h = 32.0;
  double total = cats * chip_w + (cats - 1) * gap;
  double x0 = kScreenCx - total * 0.5;
  for (int i = 0; i < cats; ++i) {
    Key k;
    k.kind = KeyKind::EmojiCategory;
    k.index = i;
    k.rect = Rect{x0 + i * (chip_w + gap), 64.0, chip_w, chip_h};
    k.label = emoji_category(i).chip;
    keys.push_back(k);
  }

  // Emoji grid 5 x 4 (44 px cells, rows at y = 102..284).
  const EmojiCategory& cat = emoji_category(in.emoji_category);
  const double col_x[5] = {84.0, 132.0, 180.0, 228.0, 276.0};
  const double row_y[4] = {124.0, 170.0, 216.0, 262.0};
  for (int i = 0; i < cat.count && i < 20; ++i) {
    Key k;
    k.kind = KeyKind::EmojiItem;
    k.index = i;
    k.label = cat.items[i];
    k.action = cat.items[i];
    k.rect = Rect{col_x[i % 5] - 22.0, row_y[i / 5] - 22.0, 44.0, 44.0};
    keys.push_back(k);
  }

  // Bottom controls: ABC, space, backspace.
  Key abc;
  abc.kind = KeyKind::EmojiABC;
  abc.rect = Rect{72.0, 290.0, 54.0, 32.0};
  abc.label = "ABC";
  keys.push_back(abc);

  Key space;
  space.kind = KeyKind::Space;
  space.rect = Rect{132.0, 288.0, 96.0, 36.0};
  keys.push_back(space);

  Key back;
  back.kind = KeyKind::Backspace;
  back.rect = Rect{234.0, 290.0, 54.0, 32.0};
  keys.push_back(back);

  return keys;
}

std::vector<Key> build_pin() {
  std::vector<Key> keys;
  const double col_x[3] = {100.0, 180.0, 260.0};
  const double row_y[3] = {102.0, 164.0, 226.0};
  int digit = 1;
  for (int r = 0; r < 3; ++r) {
    for (int c = 0; c < 3; ++c) {
      Key k;
      k.kind = KeyKind::PinDigit;
      k.index = digit;
      k.label = std::to_string(digit);
      k.action = std::to_string(digit);
      k.rect = Rect{col_x[c] - 36.0, row_y[r] - 28.0, 72.0, 56.0};
      keys.push_back(k);
      ++digit;
    }
  }
  // Bottom row: backspace, 0, done.
  Key back;
  back.kind = KeyKind::PinBackspace;
  back.rect = Rect{64.0, 262.0, 72.0, 54.0};
  keys.push_back(back);

  Key zero;
  zero.kind = KeyKind::PinDigit;
  zero.index = 0;
  zero.label = "0";
  zero.action = "0";
  zero.rect = Rect{144.0, 262.0, 72.0, 54.0};
  keys.push_back(zero);

  Key done;
  done.kind = KeyKind::PinDone;
  done.rect = Rect{224.0, 262.0, 72.0, 54.0};
  keys.push_back(done);

  return keys;
}

std::vector<Key> build_toolbar(const LayoutInput& in) {
  std::vector<Key> keys;
  const double y = kToolbarTop;
  const double h = kToolbarH;
  auto add = [&](KeyKind kind, int slot, const std::string& label) {
    Key k;
    k.kind = kind;
    k.label = label;
    double x = kToolbarStartX + slot * (kToolbarW + kToolbarGap);
    k.rect = Rect{x, y, kToolbarW, h};
    keys.push_back(k);
  };
  // The leading chevron chip stays visible in both states (Gboard keeps a
  // narrow ">" chip to the left of the suggestion cards).
  add(KeyKind::ToolbarBack, 0, "");
  if (in.show_toolbar) {
    add(KeyKind::ToolbarEmoji, 1, "");
    add(KeyKind::ToolbarSymbols, 2, in.page == Page::Letters ? "?123" : "ABC");
    add(KeyKind::ToolbarMic, 3, "");
  }

  Key action;
  action.kind = KeyKind::ToolbarAction;
  action.rect = Rect{kActionX, kActionY, kActionW, kActionH};
  keys.push_back(action);
  return keys;
}

}  // namespace

std::vector<Key> build_layout(const LayoutInput& in) {
  std::vector<Key> keys;
  switch (in.page) {
    case Page::Symbols: {
      keys = build_symbols(in, false);
      auto tb = build_toolbar(in);
      keys.insert(keys.begin(), tb.begin(), tb.end());
      break;
    }
    case Page::SymbolsMore: {
      keys = build_symbols(in, true);
      auto tb = build_toolbar(in);
      keys.insert(keys.begin(), tb.begin(), tb.end());
      break;
    }
    case Page::Emoji:
      keys = build_emoji(in);
      break;
    case Page::Pin:
      keys = build_pin();
      break;
    case Page::Letters:
    default:
      keys = build_letters(in);
      {
        auto tb = build_toolbar(in);
        keys.insert(keys.begin(), tb.begin(), tb.end());
      }
      break;
  }
  for (size_t i = 0; i < keys.size(); ++i) keys[i].id = (int)i;
  return keys;
}

}  // namespace wristboard
