// Wristboard layout engine: computes key rectangles for the 360x360 round watch.
#pragma once

#include <string>
#include <vector>

#include "wristboard/types.h"

namespace wristboard {

enum class KeyKind {
  Letter,
  Symbol,
  Shift,
  Backspace,
  Space,
  ToolbarBack,
  ToolbarEmoji,
  ToolbarSymbols,   // ?123 <-> ABC
  ToolbarMic,
  ToolbarAction,    // blue enter/send/check button
  SymbolsMore,      // "=\<" page toggle inside symbols
  SymbolsBack,      // "?123" on the second symbols page
  EmojiItem,
  EmojiCategory,
  EmojiABC,
  PinDigit,
  PinBackspace,
  PinDone,
};

struct Key {
  int id = 0;
  KeyKind kind = KeyKind::Letter;
  Rect rect;
  std::string label;   // visible text (already cased)
  std::string lower;   // lowercase letter for Letter keys
  std::string alt;     // long-press alternates, one codepoint per alt, concatenated
  std::string action;  // payload (symbols, digits, emoji)
  int index = 0;       // category / digit index
};

enum class Page { Letters, Symbols, SymbolsMore, Emoji, Pin };

// LayoutInput.show_toolbar mirrors Gboard Wear OS: while suggestions are on
// screen the emoji / symbols / mic chips are hidden and only the leading
// chevron chip, the suggestion cards and the blue action button remain.
struct LayoutInput {
  Page page = Page::Letters;
  Language language = Language::English;
  bool shift = false;       // letters rendered/committed uppercase
  int emoji_category = 0;
  bool show_toolbar = true;
};

std::vector<Key> build_layout(const LayoutInput& in);

// Toolbar / geometry constants shared with the renderer and tests.
// The 360x360 round face is used edge to edge, Gboard Wear style: a compact
// top strip (typed preview line, then either suggestion cards or the toolbar)
// and four tall key rows that follow the circle down to y = 308.
constexpr double kPreviewBaseline = 42.0;
constexpr double kToolbarTop = 55.0;
constexpr double kToolbarH = 36.0;
constexpr double kToolbarW = 44.0;
constexpr double kToolbarGap = 5.0;
constexpr double kToolbarStartX = 58.0;
constexpr double kActionW = 42.0;
constexpr double kActionH = 36.0;
constexpr double kActionX = 264.0;
constexpr double kActionY = 55.0;
constexpr double kSuggestionTop = 55.0;
constexpr double kSuggestionH = 34.0;
constexpr double kSuggestionX0 = 108.0;
constexpr double kSuggestionX1 = 258.0;

// Round display chord: usable x range for a given y on the 360x360 watch.
void circle_chord(double y, double* left, double* right);

}  // namespace wristboard
