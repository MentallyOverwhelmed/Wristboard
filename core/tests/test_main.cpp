// Host unit tests for Wristboard core (no Tizen dependencies).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "wristboard/dictionary.h"
#include "wristboard/editor.h"
#include "wristboard/emoji.h"
#include "wristboard/glide.h"
#include "wristboard/keyboard.h"
#include "wristboard/layout.h"
#include "wristboard/settings.h"
#include "wristboard/theme.h"
#include "wristboard/types.h"

using namespace wristboard;

namespace {

int g_checks = 0;
int g_fails = 0;

#define CHECK(cond)                                                           \
  do {                                                                        \
    ++g_checks;                                                               \
    if (!(cond)) {                                                            \
      ++g_fails;                                                              \
      std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);           \
    }                                                                         \
  } while (0)

#define CHECK_EQ(a, b)                                                                      \
  do {                                                                                      \
    ++g_checks;                                                                             \
    auto va = (a);                                                                          \
    auto vb = (b);                                                                          \
    if (!(va == vb)) {                                                                      \
      ++g_fails;                                                                            \
      std::printf("  FAIL %s:%d  %s == %s\n", __FILE__, __LINE__, #a, #b);                  \
    }                                                                                       \
  } while (0)

void check_str(const std::string& a, const std::string& b, const char* what, const char* file,
               int line) {
  ++g_checks;
  if (a != b) {
    ++g_fails;
    std::printf("  FAIL %s:%d  %s: got \"%s\", want \"%s\"\n", file, line, what, a.c_str(),
                b.c_str());
  }
}
#define CHECK_STR(a, b) check_str((a), (b), #a, __FILE__, __LINE__)

bool contains(const std::vector<std::string>& v, const std::string& s) {
  return std::find(v.begin(), v.end(), s) != v.end();
}

class BufferEditor : public Editor {
 public:
  std::string text;
  int enters = 0;
  int hidden = 0;
  std::string last_notice;

  void commit(const std::string& t) override { text += t; }
  void delete_backward(int count) override { utf8_pop_back(&text, count); }
  std::string text_before_cursor() const override { return text; }
  void send_enter() override {
    text += "\n";
    ++enters;
  }
  void hide() override { ++hidden; }
  void notify(const std::string& message) override { last_notice = message; }
};

Key copy_key(const KeyboardController& kb, KeyKind kind, const std::string& lower = "") {
  for (const Key& k : kb.keys()) {
    if (k.kind != kind) continue;
    if (!lower.empty() && k.lower != lower && k.label != lower) continue;
    return k;
  }
  Key none;
  none.id = -1;
  return none;
}

void tap(KeyboardController& kb, const Key& k, double t) {
  if (k.id < 0) return;
  double x = k.rect.cx(), y = k.rect.cy();
  kb.touch_down(x, y, t);
  kb.touch_up(x, y, t + 35.0);
}

void tap_kind(KeyboardController& kb, KeyKind kind, double t, const std::string& lower = "") {
  tap(kb, copy_key(kb, kind, lower), t);
}

void type_letters(KeyboardController& kb, const std::string& lowers, double& t) {
  for (char c : lowers) {
    tap_kind(kb, KeyKind::Letter, t, std::string(1, c));
    t += 70.0;
  }
}

bool rect_in_circle(const Rect& r) {
  const double cx = kScreenCx, cy = kScreenCy, rad = kScreenR + 0.01;
  double pts[4][2] = {{r.x, r.y}, {r.right(), r.y}, {r.x, r.bottom()}, {r.right(), r.bottom()}};
  for (auto& p : pts) {
    double dx = p[0] - cx, dy = p[1] - cy;
    if (std::sqrt(dx * dx + dy * dy) > rad) return false;
  }
  return true;
}

bool rects_overlap(const Rect& a, const Rect& b) {
  const double e = 0.001;
  return a.x < b.right() - e && b.x < a.right() - e && a.y < b.bottom() - e && b.y < a.bottom() - e;
}

void check_layout(const LayoutInput& in, const char* name, size_t expected_count) {
  std::vector<Key> keys = build_layout(in);
  if (keys.size() != expected_count) {
    ++g_fails;
    std::printf("  FAIL layout %s: key count %zu, want %zu\n", name, keys.size(), expected_count);
  }
  ++g_checks;
  for (size_t i = 0; i < keys.size(); ++i) {
    const Key& k = keys[i];
    if (!rect_in_circle(k.rect)) {
      ++g_fails;
      std::printf("  FAIL layout %s: key %s outside circle (x=%.1f y=%.1f w=%.1f h=%.1f)\n", name,
                  k.label.c_str(), k.rect.x, k.rect.y, k.rect.w, k.rect.h);
    }
    if (k.rect.w <= 0 || k.rect.h <= 0) {
      ++g_fails;
      std::printf("  FAIL layout %s: non-positive key rect\n", name);
    }
    if (k.id != (int)i) {
      ++g_fails;
      std::printf("  FAIL layout %s: key id mismatch\n", name);
    }
    for (size_t j = i + 1; j < keys.size(); ++j) {
      if (rects_overlap(k.rect, keys[j].rect)) {
        ++g_fails;
        std::printf("  FAIL layout %s: overlap between keys %d (%s) and %d (%s)\n", name, k.id,
                    k.label.c_str(), keys[j].id, keys[j].label.c_str());
      }
    }
  }
  ++g_checks;
}

// ---------- test groups ----------

void test_types() {
  std::printf("[types]\n");
  CHECK_EQ(utf8_length("hola"), (size_t)4);
  CHECK_EQ(utf8_length("ma\u00f1ana"), (size_t)6);
  CHECK_EQ(utf8_length("\xF0\x9F\x98\x80"), (size_t)1);
  std::string s = "caf\u00e9!";
  std::string removed = utf8_pop_back(&s, 2);
  CHECK_STR(s, "caf");
  CHECK_STR(removed, "\u00e9!");
  CHECK_STR(utf8_lower("HOLA \u00c1RBOL"), "hola \u00e1rbol");
  CHECK_STR(utf8_upper("hola \u00e1rbol"), "HOLA \u00c1RBOL");
  CHECK_STR(utf8_upper_first("\u00f1and\u00fa"), "\u00d1and\u00fa");
  CHECK_STR(fold_accents("ma\u00f1ana est\u00e1 aqu\u00ed"), "manana esta aqui");
  CHECK(is_word_text("hola"));
  CHECK(is_word_text("don't"));
  CHECK(is_word_text("ni\u00f1o"));
  CHECK(!is_word_text("hola!"));
  CHECK(!is_word_text("123"));
  CHECK(!is_word_text(""));
  CHECK_STR(language_code(Language::Spanish), "ES");
  CHECK_STR(language_code(Language::English), "EN");
  CHECK(theme(ThemeId::Dark).id == ThemeId::Dark);
  CHECK(theme(ThemeId::Light).id == ThemeId::Light);
  CHECK(theme(ThemeId::Amoled).bg.r == 0.0 && theme(ThemeId::Amoled).bg.g == 0.0);
  CHECK(theme(ThemeId::Dark).bg.r > theme(ThemeId::Amoled).bg.r);
}

void test_emoji() {
  std::printf("[emoji]\n");
  CHECK_EQ(emoji_category_count(), 6);
  for (int c = 0; c < emoji_category_count(); ++c) {
    const EmojiCategory& cat = emoji_category(c);
    CHECK_EQ(cat.count, 20);
    CHECK(cat.chip && utf8_length(cat.chip) == 1);
    for (int i = 0; i < cat.count; ++i) {
      CHECK(cat.items[i] != nullptr);
      CHECK_EQ(utf8_length(cat.items[i]), (size_t)1);
    }
  }
}

void test_layout() {
  std::printf("[layout]\n");
  // Letters: EN 10+9+7+3 = 29 + toolbar 5 = 34? (toolbar has 4 chips + action = 5)
  check_layout({Page::Letters, Language::English, false, 0}, "letters_en", 34);
  check_layout({Page::Letters, Language::English, true, 0}, "letters_en_shift", 34);
  check_layout({Page::Letters, Language::Spanish, false, 0}, "letters_es", 35);
  check_layout({Page::Letters, Language::Spanish, true, 0}, "letters_es_shift", 35);
  // Gboard style: emoji/symbols/mic hidden while suggestions show; chevron + action stay.
  check_layout({Page::Letters, Language::English, false, 0, false}, "letters_en_no_toolbar", 31);
  check_layout({Page::Letters, Language::Spanish, false, 0, false}, "letters_es_no_toolbar", 32);
  check_layout({Page::Symbols, Language::English, false, 0}, "symbols", 38);
  check_layout({Page::SymbolsMore, Language::English, false, 0}, "symbols_more", 37);
  for (int c = 0; c < emoji_category_count(); ++c) {
    check_layout({Page::Emoji, Language::English, false, c}, "emoji", 29);
  }
  check_layout({Page::Pin, Language::English, false, 0}, "pin", 12);

  // Row content checks.
  auto letters_en = build_layout({Page::Letters, Language::English, false, 0});
  std::string row1, row2, row3;
  for (const Key& k : letters_en) {
    if (k.kind != KeyKind::Letter) continue;
    if (k.rect.y < 140) row1 += k.lower;
    else if (k.rect.y < 180) row2 += k.lower;
    else row3 += k.lower;
  }
  CHECK_STR(row1, "qwertyuiop");
  CHECK_STR(row2, "asdfghjkl");
  CHECK_STR(row3, "zxcvbnm");

  auto letters_es = build_layout({Page::Letters, Language::Spanish, false, 0});
  row2.clear();
  for (const Key& k : letters_es) {
    if (k.kind == KeyKind::Letter && k.rect.y >= 140 && k.rect.y < 180) row2 += k.lower;
  }
  CHECK_STR(row2, "asdfghjkl\u00f1");

  // Shift uppercases labels, actions and alternates.
  auto shifted = build_layout({Page::Letters, Language::Spanish, true, 0});
  bool saw_shifted_n = false, saw_shifted_alt = false;
  for (const Key& k : shifted) {
    if (k.kind == KeyKind::Letter && k.lower == "n") {
      saw_shifted_n = k.label == "N" && k.action == "N";
      saw_shifted_alt = k.alt.find("\u00d1") != std::string::npos;
    }
  }
  CHECK(saw_shifted_n);
  CHECK(saw_shifted_alt);

  // Alternates exist for Spanish vowels and symbols.
  bool saw_a_alt = false, saw_q_alt = false;
  for (const Key& k : letters_es) {
    if (k.kind == KeyKind::Letter && k.lower == "a") {
      saw_a_alt = k.alt.find("\u00e1") != std::string::npos;
    }
    if (k.kind == KeyKind::Symbol && k.label == "?") saw_q_alt = true;
  }
  CHECK(saw_a_alt);
  CHECK(!saw_q_alt);  // question mark lives on the symbols page

  auto symbols = build_layout({Page::Symbols, Language::English, false, 0});
  bool saw_question_alt = false, saw_symbols_more = false;
  for (const Key& k : symbols) {
    if (k.kind == KeyKind::Symbol && k.label == "?") {
      saw_question_alt = k.alt == "\u00bf";  // inverted question mark
    }
    if (k.kind == KeyKind::SymbolsMore) saw_symbols_more = true;
  }
  CHECK(saw_question_alt);
  CHECK(saw_symbols_more);

  auto pin = build_layout({Page::Pin, Language::English, false, 0});
  std::string digits;
  for (const Key& k : pin) {
    if (k.kind == KeyKind::PinDigit) digits += k.label;
  }
  CHECK_STR(digits, "1234567890");

  auto emoji = build_layout({Page::Emoji, Language::English, false, 2});
  int items = 0, cats = 0;
  for (const Key& k : emoji) {
    if (k.kind == KeyKind::EmojiItem) ++items;
    if (k.kind == KeyKind::EmojiCategory) ++cats;
  }
  CHECK_EQ(items, 20);
  CHECK_EQ(cats, 6);
}

void test_dictionary() {
  std::printf("[dictionary]\n");
  Dictionary en(Language::English);
  CHECK(en.size() >= 900);
  CHECK(en.contains("the"));
  CHECK(en.contains("Hello"));
  CHECK(en.contains("123"));
  CHECK(!en.contains("helo"));
  CHECK_STR(en.autocorrect("teh"), "the");
  CHECK_STR(en.autocorrect("wrold"), "world");
  CHECK_STR(en.autocorrect("becuase"), "because");
  CHECK_STR(en.autocorrect("the"), "");
  CHECK_STR(en.autocorrect("xq"), "");

  auto hel = en.suggestions("hel", 3);
  CHECK(!hel.empty());
  CHECK(contains(hel, "hello"));
  CHECK(contains(hel, "help"));
  for (const auto& w : hel) CHECK(w.rfind("hel", 0) == 0);
  CHECK(en.suggestions("", 3).empty());
  CHECK(en.suggestions("zzzqqq", 3).empty());

  // Next-word bigrams + learning.
  auto after_thank = en.next_words("thank", 3);
  CHECK(contains(after_thank, "you"));
  en.learn_bigram("wrist", "board");
  auto learned = en.next_words("Wrist", 2);
  CHECK(!learned.empty() && learned[0] == "board");
  en.learn_word("Wristboard");
  auto learned_sug = en.suggestions("wrist", 4);
  CHECK(!learned_sug.empty() && learned_sug[0] == "wristboard");

  Dictionary es(Language::Spanish);
  CHECK(es.size() >= 900);
  CHECK(es.contains("ma\u00f1ana"));
  CHECK(es.contains("est\u00e1"));
  CHECK(es.contains("que"));
  CHECK(es.contains("qu\u00e9"));
  CHECK(!es.contains("qeu"));
  CHECK_STR(es.autocorrect("qeu"), "que");
  CHECK_STR(es.autocorrect("gacias"), "gracias");
  CHECK_STR(es.autocorrect("maana"), "ma\u00f1ana");
  CHECK_STR(es.autocorrect("estaa"), "est\u00e1");
  CHECK_STR(es.autocorrect("est\u00e1"), "");

  auto que_sug = es.suggestions("que", 3);
  CHECK(contains(que_sug, "qu\u00e9"));
  CHECK(!contains(que_sug, "que"));
  auto qui_sug = es.suggestions("qui", 3);
  CHECK(!qui_sug.empty());
  for (const auto& w : qui_sug) CHECK(w.rfind("qui", 0) == 0);
  auto por_favor = es.next_words("por", 3);
  CHECK(contains(por_favor, "favor"));
  auto como = es.suggestions("como", 3);
  CHECK(!como.empty());
}

std::map<std::string, Point> center_map(Language lang) {
  LayoutInput in;
  in.page = Page::Letters;
  in.language = lang;
  std::map<std::string, Point> m;
  for (const Key& k : build_layout(in)) {
    if (k.kind == KeyKind::Letter) m[k.lower] = Point{k.rect.cx(), k.rect.cy()};
  }
  return m;
}

std::vector<Point> glide_path(const std::map<std::string, Point>& centers,
                              const std::vector<std::string>& letters) {
  std::vector<Point> stops;
  for (const auto& l : letters) {
    auto it = centers.find(l);
    if (it != centers.end()) stops.push_back(it->second);
  }
  std::vector<Point> path;
  for (size_t s = 0; s < stops.size(); ++s) {
    if (s == 0) {
      path.push_back(stops[0]);
      continue;
    }
    Point a = stops[s - 1], b = stops[s];
    double len = std::hypot(b.x - a.x, b.y - a.y);
    int steps = std::max(1, (int)std::round(len / 7.0));
    for (int i = 1; i <= steps; ++i) {
      double f = (double)i / (double)steps;
      path.push_back(Point{a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f});
    }
  }
  return path;
}

void test_glide() {
  std::printf("[glide]\n");
  Dictionary en(Language::English);
  GlideDecoder gen(en, Language::English);
  auto en_centers = center_map(Language::English);

  CHECK(!GlideDecoder::is_glide_path({Point{10, 10}, Point{12, 12}}));
  auto hello_path = glide_path(en_centers, {"h", "e", "l", "l", "o"});
  CHECK(GlideDecoder::is_glide_path(hello_path));
  auto candidates = gen.decode(hello_path, 4);
  CHECK(!candidates.empty());
  if (!candidates.empty()) {
    std::printf("    hello glide -> %s (%.1f)", candidates[0].word.c_str(), candidates[0].score);
    for (size_t i = 1; i < candidates.size(); ++i)
      std::printf(", %s (%.1f)", candidates[i].word.c_str(), candidates[i].score);
    std::printf("\n");
  }
  CHECK_STR(gen.best_word(hello_path), "hello");
  CHECK_STR(gen.best_word(glide_path(en_centers, {"w", "o", "r", "l", "d"})), "world");
  CHECK_STR(gen.best_word(glide_path(en_centers, {"t", "h", "a", "n", "k", "s"})), "thanks");

  Dictionary es(Language::Spanish);
  GlideDecoder ges(es, Language::Spanish);
  auto es_centers = center_map(Language::Spanish);
  CHECK_STR(ges.best_word(glide_path(es_centers, {"h", "o", "l", "a"})), "hola");
  CHECK_STR(ges.best_word(glide_path(es_centers, {"g", "r", "a", "c", "i", "a", "s"})), "gracias");
  CHECK_STR(ges.best_word(glide_path(es_centers,
                                     {"m", "a", "\u00f1", "a", "n", "a"})),
            "ma\u00f1ana");
}

void test_settings_serialization() {
  std::printf("[settings]\n");
  KeyboardSettings s;
  s.language = Language::Spanish;
  s.theme = ThemeId::Amoled;
  s.haptics = false;
  s.key_preview = true;
  s.suggestions = false;
  s.autocorrect = true;
  s.glide = false;
  std::string text = serialize_settings(s);
  KeyboardSettings d = deserialize_settings(text);
  CHECK(d.language == Language::Spanish);
  CHECK(d.theme == ThemeId::Amoled);
  CHECK(d.haptics == false);
  CHECK(d.key_preview == true);
  CHECK(d.suggestions == false);
  CHECK(d.autocorrect == true);
  CHECK(d.glide == false);
  KeyboardSettings def = deserialize_settings("");
  CHECK(def.language == Language::English);
  CHECK(def.theme == ThemeId::Dark);
  CHECK(def.haptics == true && def.glide == true);
  KeyboardSettings junk = deserialize_settings("bogus;lang=xx;theme=neon;haptics=0");
  CHECK(junk.language == Language::English);
  CHECK(junk.theme == ThemeId::Dark);
  CHECK(junk.haptics == false);
}

void test_controller_typing_autocorrect() {
  std::printf("[controller: typing + autocorrect + suggestions]\n");
  BufferEditor ed;
  KeyboardController kb;
  kb.set_editor(&ed);
  kb.reset_context();
  CHECK(kb.page() == Page::Letters);
  CHECK(kb.language() == Language::English);
  CHECK(kb.shift_effective());  // auto-capitalization at empty field

  double t = 100.0;
  type_letters(kb, "hel", t);
  CHECK_STR(ed.text, "Hel");
  CHECK(!kb.suggestions().empty());
  if (!kb.suggestions().empty()) {
    CHECK(kb.suggestions()[0] == "hello" || kb.suggestions()[0] == "help");
  }
  // Tap the first suggestion chip.
  CHECK(!kb.suggestions().empty());
  std::string first_sug = kb.suggestions().empty() ? "" : kb.suggestions()[0];
  Rect chip = kb.suggestion_rect(0);
  kb.touch_down(chip.cx(), chip.cy(), t);
  kb.touch_up(chip.cx(), chip.cy(), t + 30.0);
  t += 80.0;
  CHECK_STR(ed.text, utf8_upper_first(first_sug) + " ");
  std::printf("    suggestion applied -> \"%s\"\n", ed.text.c_str());

  // Clear and test autocorrect on space: "teh " -> "the ".
  ed.text.clear();
  kb.reset_context();
  t = 200.0;
  type_letters(kb, "teh", t);
  CHECK_STR(ed.text, "Teh");
  tap_kind(kb, KeyKind::Space, t);
  t += 500.0;
  CHECK_STR(ed.text, "The ");
  CHECK(kb.suggestions().size() > 0);  // next-word suggestions after "the "

  // Double space turns into ". ".
  ed.text.clear();
  kb.reset_context();
  t = 400.0;
  type_letters(kb, "ok", t);
  tap_kind(kb, KeyKind::Space, t);
  t += 90.0;
  tap_kind(kb, KeyKind::Space, t);
  CHECK_STR(ed.text, "Ok. ");
  CHECK(!kb.shift_effective() ? false : true);
}

void test_controller_editing() {
  std::printf("[controller: editing, shift, backspace repeat]\n");
  BufferEditor ed;
  KeyboardController kb;
  kb.set_editor(&ed);
  ed.text = "hello ";
  kb.reset_context();
  CHECK(!kb.shift_effective());

  double t = 100.0;
  // Shift single letter.
  tap_kind(kb, KeyKind::Shift, t);
  CHECK(kb.shift_effective());
  t += 80.0;
  tap_kind(kb, KeyKind::Letter, t, "a");
  CHECK_STR(ed.text, "hello A");
  CHECK(!kb.shift_effective());

  // Double tap shift -> caps lock, two letters uppercase.
  t += 80.0;
  tap_kind(kb, KeyKind::Shift, t);
  t += 120.0;
  tap_kind(kb, KeyKind::Shift, t);
  CHECK(kb.caps_lock());
  t += 80.0;
  tap_kind(kb, KeyKind::Letter, t, "b");
  t += 80.0;
  tap_kind(kb, KeyKind::Letter, t, "c");
  CHECK_STR(ed.text, "hello ABC");
  CHECK(kb.caps_lock());
  t += 80.0;
  tap_kind(kb, KeyKind::Shift, t);
  CHECK(!kb.caps_lock());
  CHECK(!kb.shift_effective());
  t += 80.0;
  tap_kind(kb, KeyKind::Letter, t, "d");
  CHECK_STR(ed.text, "hello ABCd");

  // Backspace single tap.
  t += 80.0;
  tap_kind(kb, KeyKind::Backspace, t);
  CHECK_STR(ed.text, "hello ABC");
  // Backspace long-press repeat.
  Key back = copy_key(kb, KeyKind::Backspace);
  double bx = back.rect.cx(), by = back.rect.cy();
  t = 1000.0;
  kb.touch_down(bx, by, t);
  CHECK_STR(ed.text, "hello AB");
  kb.tick(t + 430.0);
  kb.tick(t + 520.0);
  kb.tick(t + 610.0);
  kb.touch_up(bx, by, t + 650.0);
  CHECK_STR(ed.text, "hello");
  CHECK(!kb.haptic_pending() || kb.take_haptic(nullptr));

  // Shift-highlighted glyphs in layout.
  tap_kind(kb, KeyKind::Shift, 2000.0);
  Key a = copy_key(kb, KeyKind::Letter, "a");
  CHECK_STR(a.label, "A");
}

void test_controller_shift_cancel_auto() {
  std::printf("[controller: shift cancels initial auto-capitalization]\n");
  BufferEditor ed;
  KeyboardController kb;
  kb.set_editor(&ed);
  kb.reset_context();
  CHECK(kb.shift_effective());
  CHECK_STR(copy_key(kb, KeyKind::Letter, "a").label, "A");
  double t = 100.0;
  tap_kind(kb, KeyKind::Shift, t);
  CHECK(!kb.shift_effective());
  CHECK(!kb.caps_lock());
  CHECK_STR(copy_key(kb, KeyKind::Letter, "a").label, "a");
  t += 500.0;
  tap_kind(kb, KeyKind::Letter, t, "a");
  CHECK_STR(ed.text, "a");
  CHECK(!kb.shift_effective());
  // Switching shift on again after the cancel gives one uppercase letter.
  t += 80.0;
  tap_kind(kb, KeyKind::Shift, t);
  CHECK(kb.shift_effective());
  CHECK(!kb.caps_lock());
  CHECK_STR(copy_key(kb, KeyKind::Letter, "b").label, "B");
  t += 80.0;
  tap_kind(kb, KeyKind::Letter, t, "b");
  CHECK_STR(ed.text, "aB");
  CHECK(!kb.shift_effective());
  // Auto-capitalization returns at a new sentence; double-tap still locks caps.
  ed.text = "hola. ";
  kb.reset_context();
  CHECK(kb.shift_effective());
  t = 400.0;
  tap_kind(kb, KeyKind::Shift, t);
  CHECK(!kb.shift_effective());
  t += 100.0;
  tap_kind(kb, KeyKind::Shift, t);
  CHECK(kb.caps_lock());
  CHECK(kb.shift_effective());
  tap_kind(kb, KeyKind::Letter, t + 80.0, "c");
  tap_kind(kb, KeyKind::Letter, t + 160.0, "d");
  CHECK_STR(ed.text, "hola. CD");
  CHECK(kb.caps_lock());
  tap_kind(kb, KeyKind::Shift, t + 500.0);
  CHECK(!kb.caps_lock());
  CHECK(!kb.shift_effective());
}

void test_controller_spanish_accents() {
  std::printf("[controller: Spanish + long-press accents]\n");
  BufferEditor ed;
  KeyboardController kb;
  kb.set_editor(&ed);
  kb.set_language(Language::Spanish);
  ed.text = "hola ";
  kb.reset_context();
  CHECK(kb.language() == Language::Spanish);

  // Direct ñ key.
  double t = 100.0;
  tap_kind(kb, KeyKind::Letter, t, "\u00f1");
  CHECK_STR(ed.text, "hola \u00f1");

  // Long-press 'n' -> alternates ["n", "ñ"]; slide to the second option.
  ed.text = "hola ";
  kb.reset_context();
  Key n = copy_key(kb, KeyKind::Letter, "n");
  double nx = n.rect.cx(), ny = n.rect.cy();
  t = 500.0;
  kb.touch_down(nx, ny, t);
  kb.tick(t + 400.0);
  // Tick happened before touch_move; popup shows after a move or immediately?
  kb.touch_move(nx + 0.5, ny, t + 420.0);
  PopupView pv = kb.popup();
  CHECK(pv.visible);
  CHECK(pv.alt_mode);
  CHECK_EQ((int)pv.options.size(), 2);
  if (pv.options.size() == 2) {
    CHECK_STR(pv.options[0], "n");
    CHECK_STR(pv.options[1], "\u00f1");
    Rect pr = overlay_ui::alt_popup_rect(n.rect, 2);
    kb.touch_move(overlay_ui::alt_option_center_x(pr, 1), ny, t + 440.0);
    pv = kb.popup();
    CHECK_EQ(pv.selected, 1);
    CHECK_STR(pv.label, "\u00f1");
  }
  kb.touch_up(nx + 30.0, ny, t + 480.0);
  CHECK_STR(ed.text, "hola \u00f1");

  // Long-press 'a' -> options a, á, à, â, ä, ã ; choose option 1 -> "á".
  ed.text = "hola ";
  kb.reset_context();
  Key a = copy_key(kb, KeyKind::Letter, "a");
  double ax = a.rect.cx(), ay = a.rect.cy();
  t = 1000.0;
  kb.touch_down(ax, ay, t);
  kb.tick(t + 400.0);
  kb.touch_move(ax + 0.5, ay, t + 420.0);
  pv = kb.popup();
  CHECK(pv.visible && pv.alt_mode);
  CHECK(pv.options.size() >= 5);
  if (pv.options.size() >= 2) CHECK_STR(pv.options[1], "\u00e1");
  Rect pr = overlay_ui::alt_popup_rect(a.rect, (int)pv.options.size());
  kb.touch_move(overlay_ui::alt_option_center_x(pr, 1), ay, t + 440.0);
  kb.touch_up(ax + 28.0, ay, t + 480.0);
  CHECK_STR(ed.text, "hola \u00e1");

  // Autocorrect Spanish on space: "qeu " -> "que ".
  ed.text = "qeu";
  kb.reset_context();
  t = 2000.0;
  tap_kind(kb, KeyKind::Space, t);
  CHECK_STR(ed.text, "que ");

  // Accent suggestion for "que" -> "qué".
  ed.text = "que";
  kb.reset_context();
  CHECK(contains(kb.suggestions(), "qu\u00e9"));
  Rect chip = kb.suggestion_rect((int)(std::find(kb.suggestions().begin(), kb.suggestions().end(),
                                                "qu\u00e9") -
                                       kb.suggestions().begin()));
  kb.touch_down(chip.cx(), chip.cy(), 3000.0);
  kb.touch_up(chip.cx(), chip.cy(), 3030.0);
  CHECK_STR(ed.text, "qu\u00e9 ");
}

void test_controller_pages() {
  std::printf("[controller: symbols, emoji, PIN]\n");
  BufferEditor ed;
  KeyboardController kb;
  kb.set_editor(&ed);
  ed.text = "";
  kb.reset_context();
  double t = 100.0;

  // Symbols.
  tap_kind(kb, KeyKind::ToolbarSymbols, t);
  CHECK(kb.page() == Page::Symbols);
  CHECK(copy_key(kb, KeyKind::ToolbarSymbols).label == "ABC");
  t += 80.0;
  Key one = copy_key(kb, KeyKind::Symbol, "1");
  tap(kb, one, t);
  CHECK_STR(ed.text, "1");
  CHECK(kb.page() == Page::Symbols);
  t += 80.0;
  tap_kind(kb, KeyKind::SymbolsMore, t);
  CHECK(kb.page() == Page::SymbolsMore);
  t += 80.0;
  tap_kind(kb, KeyKind::SymbolsBack, t);
  CHECK(kb.page() == Page::Symbols);
  t += 80.0;
  tap_kind(kb, KeyKind::ToolbarSymbols, t);
  CHECK(kb.page() == Page::Letters);

  // Emoji.
  t = 1000.0;
  tap_kind(kb, KeyKind::ToolbarEmoji, t);
  CHECK(kb.page() == Page::Emoji);
  t += 80.0;
  for (const Key& k : kb.keys()) {
    if (k.kind == KeyKind::EmojiCategory && k.index == 2) {
      tap(kb, k, t);
      break;
    }
  }
  CHECK_EQ(kb.emoji_category(), 2);
  CHECK_EQ(copy_key(kb, KeyKind::EmojiCategory, "\u2764").index, 2);
  t += 80.0;
  Key first_heart = copy_key(kb, KeyKind::EmojiItem);
  tap(kb, first_heart, t);
  CHECK_STR(ed.text, "1\u2764");
  CHECK(kb.page() == Page::Emoji);
  t += 80.0;
  tap_kind(kb, KeyKind::EmojiABC, t);
  CHECK(kb.page() == Page::Letters);

  // PIN / number-only mode.
  ed.text.clear();
  kb.set_input_mode(InputMode::NumberOnly);
  CHECK(kb.page() == Page::Pin);
  CHECK(kb.suggestions().empty());
  t = 2000.0;
  for (const char* d : {"1", "2", "3", "4"}) {
    tap_kind(kb, KeyKind::PinDigit, t, d);
    t += 70.0;
  }
  CHECK_STR(ed.text, "1234");
  tap_kind(kb, KeyKind::PinBackspace, t);
  CHECK_STR(ed.text, "123");
  int enters_before = ed.enters;
  int hidden_before = ed.hidden;
  tap_kind(kb, KeyKind::PinDone, t + 70.0);
  CHECK_EQ(ed.enters, enters_before + 1);
  CHECK_EQ(ed.hidden, hidden_before + 1);
  kb.set_input_mode(InputMode::Text);
  CHECK(kb.page() == Page::Letters);
}

void test_toolbar_visibility() {
  std::printf("[Gboard-style toolbar hiding + suggestion cards]\n");
  BufferEditor ed;
  KeyboardController kb;
  kb.set_editor(&ed);
  kb.reset_context();
  // Idle (no suggestions): toolbar chips are on screen with the action button.
  CHECK(copy_key(kb, KeyKind::ToolbarBack).id >= 0);
  CHECK(copy_key(kb, KeyKind::ToolbarEmoji).id >= 0);
  CHECK(copy_key(kb, KeyKind::ToolbarSymbols).id >= 0);
  CHECK(copy_key(kb, KeyKind::ToolbarMic).id >= 0);
  Key action_idle = copy_key(kb, KeyKind::ToolbarAction);
  CHECK(action_idle.id >= 0);

  double t = 100.0;
  type_letters(kb, "hel", t);
  CHECK(!kb.suggestions().empty());
  CHECK(kb.suggestions_visible());
  // While suggestions are shown: Gboard layout = chevron + cards + action.
  CHECK(copy_key(kb, KeyKind::ToolbarBack).id >= 0);
  CHECK(copy_key(kb, KeyKind::ToolbarEmoji).id < 0);
  CHECK(copy_key(kb, KeyKind::ToolbarSymbols).id < 0);
  CHECK(copy_key(kb, KeyKind::ToolbarMic).id < 0);
  Key action = copy_key(kb, KeyKind::ToolbarAction);
  CHECK(action.id >= 0);
  CHECK(rect_in_circle(action.rect));
  Key chevron = copy_key(kb, KeyKind::ToolbarBack);
  CHECK(rect_in_circle(chevron.rect));
  // Suggestion cards are large, inside the circle, and never overlap chevron/action.
  int n = (int)kb.suggestions().size();
  CHECK(n >= 2);
  CHECK(n <= 2);
  for (int i = 0; i < n; ++i) {
    Rect r = kb.suggestion_rect(i);
    CHECK(rect_in_circle(r));
    CHECK(r.h >= 30.0);
    CHECK(!rects_overlap(r, action.rect));
    CHECK(!rects_overlap(r, chevron.rect));
    if (i > 0) CHECK(!rects_overlap(kb.suggestion_rect(i - 1), r));
  }
  // Tapping the chevron while suggestions show reveals the full toolbar
  // without hiding the keyboard.
  int hidden_before = ed.hidden;
  tap(kb, chevron, t + 100.0);
  CHECK(!kb.suggestions_visible());
  CHECK_EQ(ed.hidden, hidden_before);
  CHECK(copy_key(kb, KeyKind::ToolbarEmoji).id >= 0);
  CHECK(copy_key(kb, KeyKind::ToolbarSymbols).id >= 0);
  CHECK(copy_key(kb, KeyKind::ToolbarMic).id >= 0);
  // Tapping it again hides the keyboard like before.
  tap(kb, copy_key(kb, KeyKind::ToolbarBack), t + 200.0);
  CHECK_EQ(ed.hidden, hidden_before + 1);
  // Typing the next letter restores the suggestion strip automatically.
  Key l = copy_key(kb, KeyKind::Letter, "l");
  tap(kb, l, t + 300.0);
  CHECK(kb.suggestions_visible());
  CHECK(copy_key(kb, KeyKind::ToolbarMic).id < 0);

  // Clearing the field brings the toolbar back.
  ed.text.clear();
  kb.reset_context();
  CHECK(kb.suggestions().empty());
  CHECK(copy_key(kb, KeyKind::ToolbarMic).id >= 0);
  CHECK(copy_key(kb, KeyKind::ToolbarSymbols).id >= 0);
  // Disabling suggestions keeps the toolbar visible while typing.
  KeyboardSettings s = kb.settings();
  s.suggestions = false;
  kb.set_settings(s);
  t = 500.0;
  type_letters(kb, "hel", t);
  CHECK(kb.suggestions().empty());
  CHECK(copy_key(kb, KeyKind::ToolbarSymbols).id >= 0);
  CHECK(copy_key(kb, KeyKind::ToolbarMic).id >= 0);
}

void test_external_text_seed() {
  std::printf("[seeding existing text from the host (IME focus)]\n");
  BufferEditor ed;
  KeyboardController kb;
  kb.set_editor(&ed);
  kb.reset_context();
  // Focusing a field that already contains a partial word must refresh the
  // suggestion strip and auto-capitalisation (surrounding-text callback).
  ed.text = "hel";
  kb.external_text_changed();
  CHECK(!kb.suggestions().empty());
  CHECK(kb.suggestions_visible());
  CHECK(copy_key(kb, KeyKind::ToolbarMic).id < 0);
  // After a word boundary the strip predicts the next word.
  ed.text = "thank ";
  kb.external_text_changed();
  CHECK(contains(kb.suggestions(), "you"));
  CHECK(kb.suggestions_visible());
  // Sentence start turns auto-capitalisation on; mid-sentence keeps it off.
  ed.text = "hola. ";
  kb.external_text_changed();
  CHECK(kb.shift_effective());
  ed.text = "hola";
  kb.external_text_changed();
  CHECK(!kb.shift_effective());
  // Empty text restores the full toolbar.
  ed.text.clear();
  kb.external_text_changed();
  CHECK(kb.suggestions().empty());
  CHECK(copy_key(kb, KeyKind::ToolbarSymbols).id >= 0);
  CHECK(copy_key(kb, KeyKind::ToolbarMic).id >= 0);
}

void test_controller_glide_and_toolbar() {
  std::printf("[controller: glide typing + toolbar]\n");
  BufferEditor ed;
  KeyboardController kb;
  kb.set_editor(&ed);
  kb.reset_context();
  auto centers = center_map(Language::English);
  auto path = glide_path(centers, {"h", "e", "l", "l", "o"});
  double t = 100.0;
  kb.touch_down(path[0].x, path[0].y, t);
  bool became_gliding = false;
  for (size_t i = 1; i < path.size(); ++i) {
    t += 12.0;
    kb.touch_move(path[i].x, path[i].y, t);
    if (kb.gliding()) became_gliding = true;
  }
  CHECK(became_gliding);
  CHECK(kb.glide_path().size() >= 2);
  CHECK(!kb.popup().visible);
  kb.touch_up(path.back().x, path.back().y, t + 20.0);
  CHECK(!kb.gliding());
  CHECK_STR(ed.text, "Hello ");
  CHECK(kb.glide_path().empty());

  // Glide replaces a partially typed word.
  ed.text = "wor";
  kb.reset_context();
  auto wpath = glide_path(centers, {"w", "o", "r", "l", "d"});
  t = 500.0;
  kb.touch_down(wpath[0].x, wpath[0].y, t);
  for (size_t i = 1; i < wpath.size(); ++i) {
    t += 12.0;
    kb.touch_move(wpath[i].x, wpath[i].y, t);
  }
  kb.touch_up(wpath.back().x, wpath.back().y, t + 20.0);
  CHECK_STR(ed.text, "world ");
  CHECK(!kb.shift_effective());

  // Glide can be disabled in settings: the same motion becomes a tap.
  ed.text = "";
  kb.set_settings(([] {
    KeyboardSettings s;
    s.glide = false;
    return s;
  })());
  kb.reset_context();
  t = 900.0;
  kb.touch_down(path[0].x, path[0].y, t);
  for (size_t i = 1; i < path.size(); ++i) {
    t += 12.0;
    kb.touch_move(path[i].x, path[i].y, t);
    CHECK(!kb.gliding());
  }
  kb.touch_up(path.back().x, path.back().y, t + 20.0);
  // Dragging off the key cancels the tap; no glide commit either.
  CHECK_STR(ed.text, "");

  // Toolbar hide button.
  int hidden_before = ed.hidden;
  tap_kind(kb, KeyKind::ToolbarBack, 2000.0);
  CHECK_EQ(ed.hidden, hidden_before + 1);

  // Mic shows toast.
  tap_kind(kb, KeyKind::ToolbarMic, 3000.0);
  CHECK(!kb.toast(3100.0).empty());
  CHECK(kb.toast(6000.0).empty());

  // Return key action sends enter and autocorrects the pending word.
  KeyboardSettings s;
  kb.set_settings(s);
  ed.text = "teh";
  kb.reset_context();
  kb.set_return_key(ReturnKey::Send);
  CHECK(kb.return_key() == ReturnKey::Send);
  int hidden_send = ed.hidden;
  tap_kind(kb, KeyKind::ToolbarAction, 4000.0);
  CHECK_STR(ed.text, "the\n");
  CHECK_EQ(ed.hidden, hidden_send);
  // The default/Done check action also dismisses the keyboard after enter.
  ed.text = "ok";
  kb.set_return_key(ReturnKey::Default);
  kb.reset_context();
  int enters_check = ed.enters;
  int hidden_check = ed.hidden;
  tap_kind(kb, KeyKind::ToolbarAction, 4500.0);
  CHECK_EQ(ed.enters, enters_check + 1);
  CHECK_EQ(ed.hidden, hidden_check + 1);
}

void test_overlays() {
  std::printf("[overlays + persistence flags]\n");
  BufferEditor ed;
  KeyboardController kb;
  kb.set_editor(&ed);
  ed.text = "hola";
  kb.reset_context();

  // Language overlay via long-press space.
  Key space = copy_key(kb, KeyKind::Space);
  double sx = space.rect.cx(), sy = space.rect.cy();
  kb.touch_down(sx, sy, 500.0);
  kb.tick(600.0);
  CHECK(kb.overlay() == Overlay::None);
  kb.tick(1100.0);
  CHECK(kb.overlay() == Overlay::Language);
  kb.touch_up(sx, sy, 1140.0);
  CHECK_STR(ed.text, "hola");  // no space inserted

  Rect es = overlay_ui::language_option(1);
  kb.touch_down(es.cx(), es.cy(), 1200.0);
  kb.touch_up(es.cx(), es.cy(), 1240.0);
  CHECK(kb.overlay() == Overlay::None);
  CHECK(kb.language() == Language::Spanish);
  CHECK(kb.take_settings_dirty());
  CHECK(!kb.take_settings_dirty());
  CHECK(kb.settings_string().find("lang=es") != std::string::npos);

  // Language overlay closes when tapping outside the sheet.
  kb.touch_down(sx, sy, 2000.0);
  kb.tick(2600.0);
  kb.touch_up(sx, sy, 2620.0);
  CHECK(kb.overlay() == Overlay::Language);
  kb.touch_down(10.0, 10.0, 2700.0);
  kb.touch_up(10.0, 10.0, 2740.0);
  CHECK(kb.overlay() == Overlay::None);
  CHECK(kb.language() == Language::Spanish);

  // Settings overlay via long-press ?123.
  kb.set_language(Language::English);
  kb.take_settings_dirty();
  ed.text.clear();
  kb.reset_context();  // empty field -> no suggestions -> toolbar visible
  Key syms = copy_key(kb, KeyKind::ToolbarSymbols);
  double qx = syms.rect.cx(), qy = syms.rect.cy();
  kb.touch_down(qx, qy, 3000.0);
  kb.tick(3600.0);
  CHECK(kb.overlay() == Overlay::Settings);
  kb.touch_up(qx, qy, 3640.0);
  CHECK(kb.page() == Page::Letters);  // toggle did not fire

  // Toggle haptics off.
  Rect row0 = overlay_ui::settings_toggle_row(0);
  kb.touch_down(row0.cx(), row0.cy(), 3700.0);
  kb.touch_up(row0.cx(), row0.cy(), 3720.0);
  CHECK(!kb.settings().haptics);
  CHECK(!kb.haptic_pending());
  // Toggle key preview off, suggestions off, autocorrect off, glide off.
  for (int i = 1; i < overlay_ui::kToggleCount; ++i) {
    Rect row = overlay_ui::settings_toggle_row(i);
    kb.touch_down(row.cx(), row.cy(), 3800.0 + i * 50.0);
    kb.touch_up(row.cx(), row.cy(), 3820.0 + i * 50.0);
  }
  CHECK(!kb.settings().key_preview);
  CHECK(!kb.settings().suggestions);
  CHECK(!kb.settings().autocorrect);
  CHECK(!kb.settings().glide);
  CHECK(kb.suggestions().empty());
  // Theme chip AMOLED.
  Rect amoled = overlay_ui::settings_theme_chip(2);
  kb.touch_down(amoled.cx(), amoled.cy(), 4200.0);
  kb.touch_up(amoled.cx(), amoled.cy(), 4220.0);
  CHECK(kb.theme_id() == ThemeId::Amoled);
  CHECK(kb.take_settings_dirty());
  // Done closes.
  Rect done = overlay_ui::settings_done();
  kb.touch_down(done.cx(), done.cy(), 4300.0);
  kb.touch_up(done.cx(), done.cy(), 4320.0);
  CHECK(kb.overlay() == Overlay::None);
  // Haptics off means no pulses.
  CHECK(!kb.haptic_pending());
  tap_kind(kb, KeyKind::Letter, 4400.0, "a");
  CHECK(!kb.haptic_pending());

  // Settings round trip through string.
  std::string saved = kb.settings_string();
  KeyboardController kb2;
  kb2.apply_settings_string(saved);
  CHECK(kb2.language() == Language::English);
  CHECK(kb2.theme_id() == ThemeId::Amoled);
  CHECK(!kb2.settings().haptics);
  CHECK(!kb2.settings().glide);

  // Haptics on again -> pulse drained by shell.
  KeyboardController kb3;
  int ms = 0;
  tap_kind(kb3, KeyKind::Letter, 100.0, "a");
  CHECK(kb3.take_haptic(&ms));
  CHECK(ms > 0);
  CHECK(!kb3.take_haptic(&ms));
}

void test_password_and_popup() {
  std::printf("[password mode + key popup]\n");
  BufferEditor ed;
  KeyboardController kb;
  kb.set_editor(&ed);
  ed.text = "hel";
  kb.reset_context();
  CHECK(!kb.suggestions().empty());

  kb.set_password_mode(true);
  CHECK(kb.suggestions().empty());
  CHECK_STR(kb.preview_text(), "");
  CHECK(!kb.shift_effective());
  kb.set_password_mode(false);
  CHECK(!kb.suggestions().empty());
  CHECK_STR(kb.preview_text(), "hel");

  // Popup while pressing a key.
  ed.text = "hel";
  kb.reset_context();
  Key l = copy_key(kb, KeyKind::Letter, "l");
  kb.touch_down(l.rect.cx(), l.rect.cy(), 100.0);
  PopupView p = kb.popup();
  CHECK(p.visible);
  CHECK(!p.alt_mode);
  CHECK_STR(p.label, "l");
  CHECK(!kb.popup().alt_mode);
  kb.touch_up(l.rect.cx(), l.rect.cy(), 140.0);
  CHECK(!kb.popup().visible);
  CHECK_STR(ed.text, "hell");

  // Key preview setting hides the plain popup but long-press alternates stay.
  KeyboardSettings s = kb.settings();
  s.key_preview = false;
  kb.set_settings(s);
  Key e = copy_key(kb, KeyKind::Letter, "e");
  kb.touch_down(e.rect.cx(), e.rect.cy(), 500.0);
  CHECK(!kb.popup().visible);
  kb.tick(900.0);
  kb.touch_move(e.rect.cx() + 0.5, e.rect.cy(), 920.0);
  CHECK(kb.popup().visible);
  CHECK(kb.popup().alt_mode);
  kb.touch_up(e.rect.cx(), e.rect.cy(), 950.0);
}

}  // namespace

int main() {
  std::printf("Wristboard core tests\n");
  test_types();
  test_emoji();
  test_layout();
  test_dictionary();
  test_glide();
  test_settings_serialization();
  test_controller_typing_autocorrect();
  test_controller_editing();
  test_controller_shift_cancel_auto();
  test_controller_spanish_accents();
  test_controller_pages();
  test_toolbar_visibility();
  test_external_text_seed();
  test_controller_glide_and_toolbar();
  test_overlays();
  test_password_and_popup();
  std::printf("\n%d checks, %d failures\n", g_checks, g_fails);
  return g_fails == 0 ? 0 : 1;
}
