// Wristboard keyboard controller: touch state machine for the 360x360 watch
// keyboard (letters, symbols, emoji, PIN, toolbar, suggestions, glide, long
// press accents, language and settings overlays).
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "wristboard/dictionary.h"
#include "wristboard/editor.h"
#include "wristboard/glide.h"
#include "wristboard/layout.h"
#include "wristboard/settings.h"
#include "wristboard/theme.h"
#include "wristboard/types.h"

namespace wristboard {

enum class Overlay { None, Language, Settings };

struct PopupView {
  bool visible = false;
  bool alt_mode = false;
  std::string label;                 // highlighted character
  Rect anchor;                       // key rectangle the popup belongs to
  std::vector<std::string> options;  // alt_mode: base + alternates
  int selected = 0;
};

// Geometry of the two overlays, shared by the controller (hit testing) and the
// renderer.
namespace overlay_ui {

constexpr int kToggleCount = 5;
extern const char* const kToggleLabels[kToggleCount];
extern const char* const kToggleKeys[kToggleCount];

Rect settings_sheet();
Rect settings_theme_chip(int index);   // 0 Dark, 1 Light, 2 AMOLED
Rect settings_toggle_row(int index);   // 0..kToggleCount-1
Rect settings_done();
Rect settings_switch(int index);       // visual switch pill inside the row

Rect language_sheet();
Rect language_option(int index);       // 0 English, 1 Español
int language_option_count();

constexpr double kAltOptionW = 32.0;
constexpr double kAltPopupH = 44.0;
constexpr double kAltPopupPad = 7.0;
// Horizontal alternates popup anchored above `key_rect`.
Rect alt_popup_rect(const Rect& key_rect, int option_count);
// Center x of option `index` inside the alternates popup.
double alt_option_center_x(const Rect& popup_rect, int index);

}  // namespace overlay_ui

class KeyboardController {
 public:
  KeyboardController();
  ~KeyboardController();

  void set_editor(Editor* editor);
  Editor* editor() const { return editor_; }

  // ---- input events (timestamps in milliseconds, monotonic) ----
  void touch_down(double x, double y, double t_ms);
  void touch_move(double x, double y, double t_ms);
  void touch_up(double x, double y, double t_ms);
  void tick(double t_ms);

  // Hardware / host text insertion (used by tests and IME key pass-through).
  void input_text(const std::string& text);

  // ---- context from the host (IME) ----
  void set_return_key(ReturnKey key) { return_key_ = key; }
  void set_input_mode(InputMode mode);
  void set_password_mode(bool on);
  void reset_context();
  // The host replaced the text around the caret (e.g. surrounding-text
  // callback after focusing an existing field): recompute suggestions,
  // auto-capitalisation and the layout without editing the buffer.
  void external_text_changed() { after_change(); }

  // ---- settings / persistent state ----
  const KeyboardSettings& settings() const { return settings_; }
  void set_language(Language language);
  void set_theme(ThemeId theme);
  void set_settings(const KeyboardSettings& s);
  std::string settings_string() const { return serialize_settings(settings_); }
  void apply_settings_string(const std::string& text);
  bool take_settings_dirty();

  // ---- feedback for the shell ----
  // Returns true and fills `duration_ms` when a haptic pulse is pending.
  bool take_haptic(int* duration_ms);
  bool haptic_pending() const { return haptic_pending_; }

  // ---- state for the renderer ----
  const Theme& active_theme() const { return theme(settings_.theme); }
  Language language() const { return settings_.language; }
  ThemeId theme_id() const { return settings_.theme; }
  Page page() const { return page_; }
  ReturnKey return_key() const { return return_key_; }
  InputMode input_mode() const { return input_mode_; }
  bool password_mode() const { return password_mode_; }
  bool shift_effective() const;
  bool caps_lock() const { return shift_ == ShiftState::Caps; }
  bool shift_held() const;

  const std::vector<Key>& keys() const { return keys_; }
  bool touching() const { return touching_; }
  int pressed_key_id() const { return active_id_; }
  int emoji_category() const { return emoji_category_; }
  Overlay overlay() const { return overlay_; }

  PopupView popup() const;
  const std::vector<Point>& glide_path() const { return glide_path_; }
  bool gliding() const { return gliding_; }

  const auto& suggestions() const { return suggestions_; }
  // True while suggestion cards occupy the strip next to the action button
  // (the emoji / symbols / mic chips are hidden in that state).
  bool suggestions_visible() const {
    return page_ == Page::Letters && !suggestions_.empty() && !tools_override_;
  }
  bool tools_override() const { return tools_override_; }
  Rect suggestion_rect(int index) const;

  // Trailing text for the preview line (empty when nothing to show).
  std::string preview_text() const;

  // Transient notice (e.g. "Voice input isn't available").
  std::string toast(double now_ms) const;
  double toast_remaining(double now_ms) const;

  const Dictionary& dictionary() const;
  Dictionary& dict_mut();
  const GlideDecoder& glide_decoder() const;

 private:
  // Auto means "derive capitalization from the sentence context"; Off is an
  // explicit lowercase override, On is one-shot uppercase and Caps is lock.
  enum class ShiftState { Auto, Off, On, Caps };

  struct WordInfo {
    std::string word;
    int codepoint_count = 0;
  };

  KeyboardController(const KeyboardController&) = delete;
  KeyboardController& operator=(const KeyboardController&) = delete;

  // Core helpers.
  void rebuild_layout();
  void after_change();
  void refresh_suggestions();
  WordInfo trailing_word(const std::string& text) const;
  bool at_sentence_start(const std::string& text) const;
  Key* key_at(double x, double y);
  const Key* key_at(double x, double y) const;
  void pulse(int ms);
  void show_toast(const std::string& message, double now_ms);
  double now() const { return last_t_ms_; }

  // Editing actions.
  void commit_text(const std::string& text);
  void commit_letter(const Key& k, bool alt_mode, int alt_index);
  void commit_symbol(const Key& k, bool alt_mode, int alt_index);
  void do_backspace();
  void handle_space_up(double t_ms);
  bool maybe_autocorrect_word(bool append_space);
  bool learn_bigram_from_text();
  void apply_suggestion(int index);
  void finish_glide();
  void commit_action();
  void handle_shift_tap();
  void open_overlay(Overlay o);
  void close_overlay();
  void handle_overlay_down(double x, double y);
  void toggle_setting(int index);

  // Data.
  Editor* editor_ = nullptr;
  KeyboardSettings settings_;
  bool settings_dirty_ = false;

  Dictionary dict_en_;
  Dictionary dict_es_;
  GlideDecoder glide_en_;
  GlideDecoder glide_es_;

  Page page_ = Page::Letters;
  ReturnKey return_key_ = ReturnKey::Default;
  InputMode input_mode_ = InputMode::Text;
  bool password_mode_ = false;
  ShiftState shift_ = ShiftState::Auto;
  int emoji_category_ = 0;
  Overlay overlay_ = Overlay::None;

  std::vector<Key> keys_;
  std::vector<std::string> suggestions_;
  PopupView popup_cache_;

  // Touch state.
  bool touching_ = false;
  double down_x_ = 0.0, down_y_ = 0.0, down_ms_ = 0.0;
  double last_t_ms_ = 0.0;
  double last_move_x_ = 0.0;
  int active_id_ = -1;
  Key active_key_;
  bool has_active_key_ = false;
  bool long_press_fired_ = false;
  bool alt_mode_ = false;
  int alt_index_ = 0;
  bool gliding_ = false;
  bool tools_override_ = false;
  std::vector<Point> glide_path_;
  double last_glide_sample_x_ = 0.0, last_glide_sample_y_ = 0.0;
  bool space_long_fired_ = false;
  bool backspace_repeat_ = false;
  double next_repeat_ms_ = 0.0;
  int suggestion_press_ = -1;
  double last_space_ms_ = -10000.0;
  double last_shift_ms_ = -10000.0;
  bool last_shift_canceled_auto_ = false;

  // Feedback.
  bool haptic_pending_ = false;
  int haptic_ms_ = 0;
  std::string toast_text_;
  double toast_until_ms_ = 0.0;
};

}  // namespace wristboard
