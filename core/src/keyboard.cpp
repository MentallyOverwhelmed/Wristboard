#include "wristboard/keyboard.h"

#include <algorithm>
#include <cmath>

namespace wristboard {

namespace overlay_ui {

const char* const kToggleLabels[kToggleCount] = {
    "Haptics", "Key popup", "Suggestions", "Autocorrect", "Glide typing"};
const char* const kToggleKeys[kToggleCount] = {
    "haptics", "preview", "suggestions", "autocorrect", "glide"};

Rect settings_sheet() { return Rect{62.0, 52.0, 236.0, 256.0}; }

Rect settings_theme_chip(int index) {
  return Rect{72.0 + (double)index * 72.0, 98.0, 68.0, 26.0};
}

Rect settings_toggle_row(int index) {
  return Rect{72.0, 132.0 + (double)index * 28.0, 216.0, 26.0};
}

Rect settings_switch(int index) {
  return Rect{250.0, 137.0 + (double)index * 28.0, 30.0, 16.0};
}

Rect settings_done() { return Rect{136.0, 278.0, 88.0, 24.0}; }

Rect language_sheet() { return Rect{70.0, 104.0, 220.0, 152.0}; }

Rect language_option(int index) {
  return Rect{82.0, 144.0 + (double)index * 52.0, 196.0, 46.0};
}

int language_option_count() { return 2; }

Rect alt_popup_rect(const Rect& key_rect, int option_count) {
  double w = kAltPopupPad * 2.0 + kAltOptionW * (double)option_count;
  double x = key_rect.cx() - w * 0.5;
  if (x < 8.0) x = 8.0;
  if (x + w > 352.0) x = 352.0 - w;
  double y = key_rect.y - kAltPopupH - 6.0;
  if (y < 26.0) y = key_rect.bottom() + 6.0;
  return Rect{x, y, w, kAltPopupH};
}

double alt_option_center_x(const Rect& popup, int index) {
  return popup.x + kAltPopupPad + kAltOptionW * ((double)index + 0.5);
}

}  // namespace overlay_ui

namespace {

bool is_upper_cp(uint32_t cp) {
  if (cp >= 'A' && cp <= 'Z') return true;
  if ((cp >= 0x00C0 && cp <= 0x00DE) && cp != 0x00D7) return true;
  return false;
}

bool is_lower_cp(uint32_t cp) {
  if (cp >= 'a' && cp <= 'z') return true;
  if ((cp >= 0x00DF && cp <= 0x00FF) && cp != 0x00F7) return true;
  return false;
}

bool is_word_cp(uint32_t cp) {
  return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') ||
         ((cp >= 0x00C0 && cp <= 0x00FF) && cp != 0x00D7 && cp != 0x00F7) ||
         cp == '\'';
}

bool is_all_upper(const std::string& word) {
  auto cps = utf8_codepoints(word);
  bool any = false;
  for (uint32_t cp : cps) {
    if (is_lower_cp(cp)) return false;
    if (is_upper_cp(cp)) any = true;
  }
  return any;
}

bool is_first_upper(const std::string& word) {
  auto cps = utf8_codepoints(word);
  return !cps.empty() && is_upper_cp(cps[0]);
}

std::vector<std::string> split_codepoints(const std::string& s) {
  std::vector<std::string> out;
  size_t i = 0;
  while (i < s.size()) {
    size_t start = i;
    utf8_next(s, i);
    out.push_back(s.substr(start, i - start));
  }
  return out;
}

}  // namespace

KeyboardController::KeyboardController()
    : dict_en_(Language::English),
      dict_es_(Language::Spanish),
      glide_en_(dict_en_, Language::English),
      glide_es_(dict_es_, Language::Spanish) {
  rebuild_layout();
}

KeyboardController::~KeyboardController() = default;

void KeyboardController::set_editor(Editor* editor) {
  editor_ = editor;
  after_change();
}

const Dictionary& KeyboardController::dictionary() const {
  return settings_.language == Language::Spanish ? dict_es_ : dict_en_;
}

Dictionary& KeyboardController::dict_mut() {
  return settings_.language == Language::Spanish ? dict_es_ : dict_en_;
}

const GlideDecoder& KeyboardController::glide_decoder() const {
  return settings_.language == Language::Spanish ? glide_es_ : glide_en_;
}

void KeyboardController::rebuild_layout() {
  LayoutInput in;
  in.page = page_;
  in.language = settings_.language;
  in.shift = page_ == Page::Letters && shift_effective();
  in.emoji_category = emoji_category_;
  // Gboard Wear hides the toolbar while suggestions are on screen; the
  // chevron chip can temporarily reveal it (tools_override_).
  in.show_toolbar = page_ != Page::Letters || suggestions_.empty() || tools_override_;
  keys_ = build_layout(in);
}

void KeyboardController::after_change() {
  tools_override_ = false;
  refresh_suggestions();
  rebuild_layout();
}

bool KeyboardController::shift_effective() const {
  if (page_ != Page::Letters) return false;
  if (shift_ == ShiftState::On || shift_ == ShiftState::Caps) return true;
  if (shift_ == ShiftState::Off) return false;
  if (password_mode_ || !editor_) return false;
  return at_sentence_start(editor_->text_before_cursor());
}

bool KeyboardController::shift_held() const {
  return shift_ == ShiftState::On || shift_ == ShiftState::Caps;
}

bool KeyboardController::at_sentence_start(const std::string& text) const {
  auto cps = utf8_codepoints(text);
  int i = (int)cps.size() - 1;
  while (i >= 0 && (cps[i] == ' ' || cps[i] == '\t')) --i;
  if (i < 0) return true;
  uint32_t cp = cps[i];
  return cp == '.' || cp == '!' || cp == '?' || cp == '\n';
}

KeyboardController::WordInfo KeyboardController::trailing_word(const std::string& text) const {
  auto cps = utf8_codepoints(text);
  int end = (int)cps.size();
  int i = end;
  while (i > 0 && is_word_cp(cps[i - 1])) --i;
  WordInfo w;
  w.codepoint_count = end - i;
  for (int k = i; k < end; ++k) utf8_append(&w.word, cps[k]);
  return w;
}

void KeyboardController::refresh_suggestions() {
  suggestions_.clear();
  if (!editor_) return;
  if (password_mode_ || !settings_.suggestions) return;
  if (page_ != Page::Letters) return;
  std::string text = editor_->text_before_cursor();
  WordInfo info = trailing_word(text);
  if (!info.word.empty()) {
    suggestions_ = dictionary().suggestions(info.word, 2);
    return;
  }
  // Next-word prediction: find the word before the trailing whitespace.
  std::string trimmed = text;
  while (!trimmed.empty() &&
         (trimmed.back() == ' ' || trimmed.back() == '\t' || trimmed.back() == '\n')) {
    trimmed.pop_back();
  }
  if (trimmed.empty()) return;
  WordInfo prev = trailing_word(trimmed);
  if (!prev.word.empty() && prev.word.size() <= 24) {
    suggestions_ = dictionary().next_words(prev.word, 2);
  }
}

Rect KeyboardController::suggestion_rect(int index) const {
  int n = (int)suggestions_.size();
  if (index < 0 || index >= n) return Rect{};
  const double gap = 5.0;
  const double h = kSuggestionH;
  const double y = kSuggestionTop;
  double span = kSuggestionX1 - kSuggestionX0;
  double w = (span - gap * (double)(n - 1)) / (double)n;
  return Rect{kSuggestionX0 + (double)index * (w + gap), y, w, h};
}

PopupView KeyboardController::popup() const {
  PopupView p;
  if (!touching_ || !has_active_key_ || gliding_ || overlay_ != Overlay::None) return p;
  const Key& k = active_key_;
  bool is_text_key = (k.kind == KeyKind::Letter || k.kind == KeyKind::Symbol);
  if (!is_text_key) return p;
  if (!alt_mode_ && !settings_.key_preview) return p;
  auto alts = split_codepoints(k.alt);
  p.anchor = k.rect;
  p.alt_mode = alt_mode_ && !alts.empty();
  if (p.alt_mode) {
    p.options.push_back(k.label.empty() ? k.action : k.label);
    for (const auto& a : alts) p.options.push_back(a);
    p.selected = std::max(0, std::min(alt_index_, (int)p.options.size() - 1));
    p.label = p.options[p.selected];
  } else {
    p.label = k.label.empty() ? k.action : k.label;
  }
  p.visible = true;
  return p;
}

std::string KeyboardController::preview_text() const {
  if (!editor_ || password_mode_) return "";
  std::string text = editor_->text_before_cursor();
  if (text.empty()) return "";
  auto cps = utf8_codepoints(text);
  const size_t max_chars = 22;
  size_t start = cps.size() > max_chars ? cps.size() - max_chars : 0;
  std::string out;
  for (size_t i = start; i < cps.size(); ++i) {
    uint32_t cp = cps[i];
    if (cp == '\n' || cp == '\r' || cp == '\t') cp = ' ';
    utf8_append(&out, cp);
  }
  return out;
}

std::string KeyboardController::toast(double now_ms) const {
  return now_ms < toast_until_ms_ ? toast_text_ : "";
}

double KeyboardController::toast_remaining(double now_ms) const {
  return now_ms < toast_until_ms_ ? toast_until_ms_ - now_ms : 0.0;
}

void KeyboardController::show_toast(const std::string& message, double now_ms) {
  toast_text_ = message;
  toast_until_ms_ = now_ms + 1800.0;
  if (editor_) editor_->notify(message);
}

void KeyboardController::pulse(int ms) {
  if (!settings_.haptics) return;
  haptic_pending_ = true;
  haptic_ms_ = ms;
}

bool KeyboardController::take_haptic(int* duration_ms) {
  if (!haptic_pending_) return false;
  if (duration_ms) *duration_ms = haptic_ms_;
  haptic_pending_ = false;
  return true;
}

bool KeyboardController::take_settings_dirty() {
  bool d = settings_dirty_;
  settings_dirty_ = false;
  return d;
}

void KeyboardController::set_language(Language language) {
  if (settings_.language == language) return;
  settings_.language = language;
  settings_dirty_ = true;
  last_shift_ms_ = -10000.0;
  last_shift_canceled_auto_ = false;
  after_change();
}

void KeyboardController::set_theme(ThemeId theme_id) {
  if (settings_.theme == theme_id) return;
  settings_.theme = theme_id;
  settings_dirty_ = true;
}

void KeyboardController::set_settings(const KeyboardSettings& s) {
  settings_ = s;
  after_change();
}

void KeyboardController::apply_settings_string(const std::string& text) {
  settings_ = deserialize_settings(text);
  after_change();
}

void KeyboardController::set_input_mode(InputMode mode) {
  input_mode_ = mode;
  if (mode == InputMode::NumberOnly) {
    page_ = Page::Pin;
  } else if (page_ == Page::Pin) {
    page_ = Page::Letters;
  }
  overlay_ = Overlay::None;
  after_change();
}

void KeyboardController::set_password_mode(bool on) {
  password_mode_ = on;
  after_change();
}

void KeyboardController::reset_context() {
  touching_ = false;
  has_active_key_ = false;
  active_id_ = -1;
  long_press_fired_ = false;
  alt_mode_ = false;
  gliding_ = false;
  glide_path_.clear();
  space_long_fired_ = false;
  backspace_repeat_ = false;
  suggestion_press_ = -1;
  shift_ = ShiftState::Auto;
  last_shift_ms_ = -10000.0;
  last_shift_canceled_auto_ = false;
  last_space_ms_ = -10000.0;
  toast_text_.clear();
  toast_until_ms_ = 0.0;
  overlay_ = Overlay::None;
  tools_override_ = false;
  page_ = input_mode_ == InputMode::NumberOnly ? Page::Pin : Page::Letters;
  haptic_pending_ = false;
  after_change();
}

Key* KeyboardController::key_at(double x, double y) {
  for (auto& k : keys_) {
    if (k.rect.contains(x, y)) return &k;
  }
  return nullptr;
}

const Key* KeyboardController::key_at(double x, double y) const {
  for (const auto& k : keys_) {
    if (k.rect.contains(x, y)) return &k;
  }
  return nullptr;
}

void KeyboardController::open_overlay(Overlay o) {
  overlay_ = o;
  alt_mode_ = false;
  suggestion_press_ = -1;
}

void KeyboardController::close_overlay() {
  overlay_ = Overlay::None;
  touching_ = false;
  has_active_key_ = false;
  active_id_ = -1;
  after_change();
}

void KeyboardController::toggle_setting(int index) {
  switch (index) {
    case 0: settings_.haptics = !settings_.haptics; break;
    case 1: settings_.key_preview = !settings_.key_preview; break;
    case 2: settings_.suggestions = !settings_.suggestions; break;
    case 3: settings_.autocorrect = !settings_.autocorrect; break;
    case 4: settings_.glide = !settings_.glide; break;
    default: return;
  }
  settings_dirty_ = true;
  if (!settings_.haptics) haptic_pending_ = false;
  after_change();
}

void KeyboardController::handle_overlay_down(double x, double y) {
  if (overlay_ == Overlay::Settings) {
    for (int i = 0; i < 3; ++i) {
      if (overlay_ui::settings_theme_chip(i).contains(x, y)) {
        set_theme(i == 0 ? ThemeId::Dark : (i == 1 ? ThemeId::Light : ThemeId::Amoled));
        pulse(10);
        return;
      }
    }
    for (int i = 0; i < overlay_ui::kToggleCount; ++i) {
      if (overlay_ui::settings_toggle_row(i).contains(x, y)) {
        toggle_setting(i);
        pulse(10);
        return;
      }
    }
    if (overlay_ui::settings_done().contains(x, y)) {
      close_overlay();
      pulse(10);
      return;
    }
    if (!overlay_ui::settings_sheet().contains(x, y)) close_overlay();
    return;
  }
  if (overlay_ == Overlay::Language) {
    for (int i = 0; i < overlay_ui::language_option_count(); ++i) {
      if (overlay_ui::language_option(i).contains(x, y)) {
        set_language(i == 1 ? Language::Spanish : Language::English);
        close_overlay();
        pulse(10);
        return;
      }
    }
    if (!overlay_ui::language_sheet().contains(x, y)) close_overlay();
  }
}

void KeyboardController::touch_down(double x, double y, double t_ms) {
  last_t_ms_ = t_ms;
  if (overlay_ != Overlay::None) {
    handle_overlay_down(x, y);
    return;
  }
  touching_ = true;
  down_x_ = x;
  down_y_ = y;
  down_ms_ = t_ms;
  last_move_x_ = x;
  active_id_ = -1;
  has_active_key_ = false;
  long_press_fired_ = false;
  alt_mode_ = false;
  alt_index_ = 0;
  gliding_ = false;
  glide_path_.clear();
  last_glide_sample_x_ = x;
  last_glide_sample_y_ = y;
  space_long_fired_ = false;
  backspace_repeat_ = false;
  suggestion_press_ = -1;

  // Suggestion cards sit in the top strip (Letters page only).
  if (suggestions_visible()) {
    for (int i = 0; i < (int)suggestions_.size(); ++i) {
      if (suggestion_rect(i).contains(x, y)) {
        suggestion_press_ = i;
        pulse(8);
        return;
      }
    }
  }

  Key* k = key_at(x, y);
  if (!k) return;
  KeyKind kind = k->kind;
  if (kind != KeyKind::Shift) last_shift_canceled_auto_ = false;
  active_key_ = *k;
  has_active_key_ = true;
  active_id_ = k->id;

  if (kind == KeyKind::Backspace || kind == KeyKind::PinBackspace) {
    pulse(12);
    do_backspace();
    backspace_repeat_ = true;
    next_repeat_ms_ = t_ms + 420.0;
    return;
  }
  glide_path_.clear();
  if (kind == KeyKind::Letter && page_ == Page::Letters && settings_.glide) {
    glide_path_.push_back(Point{x, y});
  }
  pulse(9);
}

void KeyboardController::touch_move(double x, double y, double t_ms) {
  last_t_ms_ = t_ms;
  if (overlay_ != Overlay::None || !touching_) return;
  if (suggestion_press_ >= 0) {
    if (std::hypot(x - down_x_, y - down_y_) > 16.0) suggestion_press_ = -1;
    return;
  }
  if (!has_active_key_) return;
  last_move_x_ = x;

  if (active_key_.kind == KeyKind::Letter && page_ == Page::Letters && settings_.glide &&
      !alt_mode_) {
    double d = std::hypot(x - last_glide_sample_x_, y - last_glide_sample_y_);
    if (d >= 2.5) {
      glide_path_.push_back(Point{x, y});
      last_glide_sample_x_ = x;
      last_glide_sample_y_ = y;
    }
    if (!gliding_ && glide_path_.size() >= 2) {
      double plen = GlideDecoder::path_length(glide_path_);
      double moved = std::hypot(x - down_x_, y - down_y_);
      if (plen >= 30.0 && moved >= 14.0) {
        gliding_ = true;
        alt_mode_ = false;
      }
    }
    if (gliding_) return;
    // While still a candidate tap, do not cancel the letter press.
    return;
  }

  if (alt_mode_) {
    int n = (int)split_codepoints(active_key_.alt).size() + 1;
    Rect pr = overlay_ui::alt_popup_rect(active_key_.rect, n);
    int best = 0;
    double best_d = 1e9;
    for (int i = 0; i < n; ++i) {
      double cx = overlay_ui::alt_option_center_x(pr, i);
      double dd = std::abs(x - cx);
      if (dd < best_d) {
        best_d = dd;
        best = i;
      }
    }
    if (best != alt_index_) {
      alt_index_ = best;
      if (settings_.key_preview || alt_mode_) pulse(6);
    }
    return;
  }

  // Sliding away from a regular key cancels the press.
  const Rect& r = active_key_.rect;
  double out_x = std::max(r.x - x, x - r.right());
  double out_y = std::max(r.y - y, y - r.bottom());
  double tolerance = active_key_.kind == KeyKind::Space ? 18.0 : 10.0;
  if (out_x > tolerance || out_y > tolerance) {
    has_active_key_ = false;
    active_id_ = -1;
    backspace_repeat_ = false;
    alt_mode_ = false;
  }
}

void KeyboardController::touch_up(double x, double y, double t_ms) {
  last_t_ms_ = t_ms;
  if (!touching_) return;
  touching_ = false;
  if (overlay_ != Overlay::None) {
    has_active_key_ = false;
    active_id_ = -1;
    gliding_ = false;
    glide_path_.clear();
    suggestion_press_ = -1;
    return;
  }
  if (suggestion_press_ >= 0) {
    int idx = suggestion_press_;
    suggestion_press_ = -1;
    if (std::hypot(x - down_x_, y - down_y_) < 20.0 && idx < (int)suggestions_.size()) {
      apply_suggestion(idx);
    }
    return;
  }
  if (gliding_) {
    if (std::hypot(x - last_glide_sample_x_, y - last_glide_sample_y_) > 2.0) {
      glide_path_.push_back(Point{x, y});
    }
    gliding_ = false;
    has_active_key_ = false;
    active_id_ = -1;
    finish_glide();
    return;
  }
  if (!has_active_key_) {
    active_id_ = -1;
    glide_path_.clear();
    return;
  }

  Key k = active_key_;
  bool alt = alt_mode_;
  int ai = alt_index_;
  bool lp = long_press_fired_;
  bool space_lp = space_long_fired_;
  has_active_key_ = false;
  active_id_ = -1;
  alt_mode_ = false;
  long_press_fired_ = false;
  space_long_fired_ = false;
  backspace_repeat_ = false;
  glide_path_.clear();

  switch (k.kind) {
    case KeyKind::Letter:
      commit_letter(k, alt, ai);
      break;
    case KeyKind::Symbol:
      commit_symbol(k, alt, ai);
      break;
    case KeyKind::PinDigit:
      if (editor_ && !k.action.empty()) editor_->commit(k.action);
      after_change();
      break;
    case KeyKind::Space:
      if (!space_lp) handle_space_up(t_ms);
      break;
    case KeyKind::Shift:
      if (!lp) handle_shift_tap();
      break;
    case KeyKind::Backspace:
    case KeyKind::PinBackspace:
      break;
    case KeyKind::ToolbarBack:
      if (!lp) {
        if (suggestions_visible()) {
          // Gboard-style: the chevron switches the strip from suggestion cards
          // to the full toolbar (emoji, symbols, mic, hide).
          tools_override_ = true;
          rebuild_layout();
        } else if (editor_) {
          editor_->hide();
        }
      }
      break;
    case KeyKind::ToolbarEmoji:
      if (!lp) {
        page_ = (page_ == Page::Emoji) ? Page::Letters : Page::Emoji;
        after_change();
      }
      break;
    case KeyKind::ToolbarSymbols:
      if (!lp) {
        if (page_ == Page::Letters || page_ == Page::Emoji) {
          page_ = Page::Symbols;
        } else {
          page_ = Page::Letters;
        }
        after_change();
      }
      break;
    case KeyKind::ToolbarMic:
      if (!lp) {
        show_toast("Voice input isn't available", t_ms);
        pulse(12);
      }
      break;
    case KeyKind::ToolbarAction:
      if (!lp) commit_action();
      break;
    case KeyKind::SymbolsMore:
      if (!lp) {
        page_ = Page::SymbolsMore;
        after_change();
      }
      break;
    case KeyKind::SymbolsBack:
      if (!lp) {
        page_ = Page::Symbols;
        after_change();
      }
      break;
    case KeyKind::EmojiItem:
      if (!lp) {
        commit_text(k.action);
        last_space_ms_ = -10000.0;
        after_change();
      }
      break;
    case KeyKind::EmojiCategory:
      if (!lp && k.index != emoji_category_) {
        emoji_category_ = k.index;
        after_change();
      }
      break;
    case KeyKind::EmojiABC:
      if (!lp) {
        page_ = Page::Letters;
        after_change();
      }
      break;
    case KeyKind::PinDone:
      if (!lp) commit_action();
      break;
  }
}

void KeyboardController::tick(double t_ms) {
  last_t_ms_ = t_ms;
  if (overlay_ != Overlay::None || !touching_ || !has_active_key_) return;
  double held = t_ms - down_ms_;
  const Key& k = active_key_;
  if (backspace_repeat_ && t_ms >= next_repeat_ms_ &&
      (k.kind == KeyKind::Backspace || k.kind == KeyKind::PinBackspace)) {
    do_backspace();
    pulse(6);
    next_repeat_ms_ = t_ms + 75.0;
  }
  if (!long_press_fired_) {
    if ((k.kind == KeyKind::Letter || k.kind == KeyKind::Symbol) && !k.alt.empty() &&
        !gliding_ && !alt_mode_ && held >= 380.0) {
      alt_mode_ = true;
      long_press_fired_ = true;
      alt_index_ = 0;
      pulse(16);
    } else if (k.kind == KeyKind::Space && held >= 520.0) {
      space_long_fired_ = true;
      long_press_fired_ = true;
      pulse(16);
      has_active_key_ = false;
      active_id_ = -1;
      open_overlay(Overlay::Language);
    } else if (k.kind == KeyKind::ToolbarSymbols && held >= 520.0) {
      long_press_fired_ = true;
      pulse(16);
      has_active_key_ = false;
      active_id_ = -1;
      open_overlay(Overlay::Settings);
    }
  }
}

void KeyboardController::commit_text(const std::string& text) {
  if (editor_ && !text.empty()) editor_->commit(text);
}

void KeyboardController::commit_letter(const Key& k, bool alt_mode, int alt_index) {
  std::string text = k.action.empty() ? k.label : k.action;
  if (alt_mode && alt_index > 0) {
    auto alts = split_codepoints(k.alt);
    if (alt_index - 1 < (int)alts.size()) text = alts[alt_index - 1];
  }
  commit_text(text);
  if (shift_ != ShiftState::Caps) shift_ = ShiftState::Auto;
  last_shift_canceled_auto_ = false;
  last_space_ms_ = -10000.0;
  after_change();
}

void KeyboardController::commit_symbol(const Key& k, bool /*alt_mode*/, int alt_index) {
  // alt_index is valid only when alt_mode was active; the caller passes
  // alt_index == 0 otherwise, so checking the index is sufficient.
  std::string text = k.action.empty() ? k.label : k.action;
  if (alt_index > 0) {
    auto alts = split_codepoints(k.alt);
    if (alt_index - 1 < (int)alts.size()) text = alts[alt_index - 1];
  }
  commit_text(text);
  last_space_ms_ = -10000.0;
  after_change();
}

void KeyboardController::do_backspace() {
  if (editor_) editor_->delete_backward(1);
  last_space_ms_ = -10000.0;
  after_change();
}

bool KeyboardController::maybe_autocorrect_word(bool append_space) {
  if (!editor_ || !settings_.autocorrect || password_mode_) return false;
  std::string text = editor_->text_before_cursor();
  WordInfo info = trailing_word(text);
  if (info.word.empty() || !is_word_text(info.word)) return false;
  std::string lower = utf8_lower(info.word);
  if (dictionary().contains(lower)) return false;
  if (utf8_length(lower) < 3) return false;
  std::string corr = dictionary().autocorrect(lower);
  if (corr.empty()) return false;
  std::string out = corr;
  if (is_all_upper(info.word)) {
    out = utf8_upper(corr);
  } else if (is_first_upper(info.word)) {
    out = utf8_upper_first(corr);
  }
  if (out == info.word) return false;
  editor_->delete_backward(info.codepoint_count);
  editor_->commit(out);
  if (append_space) editor_->commit(" ");
  return true;
}

bool KeyboardController::learn_bigram_from_text() {
  if (!editor_ || password_mode_) return false;
  std::string text = editor_->text_before_cursor();
  WordInfo cur = trailing_word(text);
  if (cur.word.empty()) return false;
  std::string rest = text.substr(0, text.size() - cur.word.size());
  while (!rest.empty() &&
         (rest.back() == ' ' || rest.back() == '\t' || rest.back() == '\n')) {
    rest.pop_back();
  }
  WordInfo prev = trailing_word(rest);
  if (prev.word.empty()) return false;
  dict_mut().learn_bigram(prev.word, utf8_lower(cur.word));
  return true;
}

void KeyboardController::handle_space_up(double t_ms) {
  if (!editor_) return;
  std::string text = editor_->text_before_cursor();
  bool double_space = settings_.autocorrect && !password_mode_ &&
                      (t_ms - last_space_ms_) <= 330.0 && text.size() >= 2 &&
                      text.back() == ' ';
  if (double_space) {
    editor_->delete_backward(1);
    editor_->commit(". ");
    pulse(16);
    last_space_ms_ = -10000.0;
    after_change();
    return;
  }
  if (settings_.autocorrect && !password_mode_) {
    maybe_autocorrect_word(false);
  }
  learn_bigram_from_text();
  editor_->commit(" ");
  last_space_ms_ = t_ms;
  after_change();
}

void KeyboardController::apply_suggestion(int index) {
  if (!editor_ || index < 0 || index >= (int)suggestions_.size()) return;
  std::string sug = suggestions_[index];
  if (sug.empty()) return;
  std::string text = editor_->text_before_cursor();
  WordInfo info = trailing_word(text);
  if (!info.word.empty()) {
    std::string rest = text.substr(0, text.size() - info.word.size());
    while (!rest.empty() &&
           (rest.back() == ' ' || rest.back() == '\t' || rest.back() == '\n')) {
      rest.pop_back();
    }
    WordInfo prev = trailing_word(rest);
    std::string out = sug;
    if (is_all_upper(info.word)) out = utf8_upper(sug);
    else if (is_first_upper(info.word)) out = utf8_upper_first(sug);
    editor_->delete_backward(info.codepoint_count);
    editor_->commit(out);
    editor_->commit(" ");
    if (!password_mode_ && !prev.word.empty()) dict_mut().learn_bigram(prev.word, utf8_lower(out));
  } else {
    std::string out = shift_effective() ? utf8_upper_first(sug) : sug;
    editor_->commit(out);
    editor_->commit(" ");
  }
  if (shift_ != ShiftState::Caps) shift_ = ShiftState::Auto;
  last_shift_canceled_auto_ = false;
  last_space_ms_ = -10000.0;
  pulse(10);
  after_change();
}

void KeyboardController::finish_glide() {
  std::vector<Point> path = glide_path_;
  glide_path_.clear();
  gliding_ = false;
  std::string word;
  if (settings_.glide && path.size() >= 2) word = glide_decoder().best_word(path);
  if (word.empty() || !editor_) {
    after_change();
    return;
  }
  bool cap = shift_effective();
  std::string text = editor_->text_before_cursor();
  WordInfo info = trailing_word(text);
  std::string rest = text.substr(0, text.size() - info.word.size());
  while (!rest.empty() &&
         (rest.back() == ' ' || rest.back() == '\t' || rest.back() == '\n')) {
    rest.pop_back();
  }
  WordInfo prev = trailing_word(rest);
  std::string out = cap ? utf8_upper_first(word) : word;
  if (info.codepoint_count > 0) editor_->delete_backward(info.codepoint_count);
  editor_->commit(out);
  editor_->commit(" ");
  if (!password_mode_ && !prev.word.empty()) dict_mut().learn_bigram(prev.word, utf8_lower(out));
  if (shift_ != ShiftState::Caps) shift_ = ShiftState::Auto;
  last_shift_canceled_auto_ = false;
  pulse(12);
  last_space_ms_ = -10000.0;
  after_change();
}

void KeyboardController::commit_action() {
  if (!editor_) return;
  if (page_ == Page::Letters) maybe_autocorrect_word(false);
  editor_->send_enter();
  // The plain check/Done action confirms the field, so dismiss the keyboard
  // like Gboard's check key. Other return-key icons (send/go/next/…) leave
  // the keyboard up for the host-driven flow.
  if (page_ == Page::Pin || return_key_ == ReturnKey::Default ||
      return_key_ == ReturnKey::Done) {
    editor_->hide();
  }
  if (shift_ != ShiftState::Caps) shift_ = ShiftState::Auto;
  last_shift_canceled_auto_ = false;
  last_space_ms_ = -10000.0;
  after_change();
}

void KeyboardController::handle_shift_tap() {
  double t = last_t_ms_;
  bool quick = (t - last_shift_ms_) <= 340.0;
  bool canceled_auto = last_shift_canceled_auto_;
  last_shift_canceled_auto_ = false;
  if (shift_ == ShiftState::Caps) {
    shift_ = ShiftState::Auto;
  } else if (shift_ == ShiftState::On) {
    shift_ = quick ? ShiftState::Caps : ShiftState::Off;
  } else if (shift_ == ShiftState::Off && quick && canceled_auto) {
    // Double-tapping Shift from the auto-capitalized state still enters caps.
    shift_ = ShiftState::Caps;
  } else if (shift_ == ShiftState::Auto && shift_effective()) {
    // Auto-capitalization is visually on at a sentence start: the first tap
    // must cancel it and type lowercase, not set an explicit shift-on state.
    shift_ = ShiftState::Off;
    last_shift_canceled_auto_ = true;
  } else {
    shift_ = ShiftState::On;
  }
  last_shift_ms_ = t;
  pulse(9);
  after_change();
}

void KeyboardController::input_text(const std::string& text) {
  if (text.empty() || !editor_) return;
  editor_->commit(text);
  last_space_ms_ = -10000.0;
  after_change();
}

}  // namespace wristboard
