// Wristboard IME shell (Tizen 4.0 wearable): hosts the shared KeyboardSession
// as a system input method and bridges the Editor interface to the Tizen IME
// C API (ime_commit_string / ime_send_key_event / request hide).
#include <Elementary.h>
#include <Ecore_IMF.h>
#include <dlog.h>
#include <inputmethod.h>

#include <cstdlib>
#include <cstring>
#include <string>

#include "wb_shell.h"
#include "wristboard/editor.h"

// Exported by libcapi-ui-inputmethod on Tizen 4.0 wearables but missing from
// the public header; asks the IME framework to hide the panel.
extern "C" int ime_request_hide(void);

namespace {

using wristboard::Editor;
using wristboard::InputMode;
using wristboard::ReturnKey;
using wristboard::shell::KeyboardSession;
using wristboard::shell::log_error;
using wristboard::shell::log_info;

struct ImeState {
  KeyboardSession session;
  Ecore_Timer* timer = nullptr;
  Evas_Object* win = nullptr;
  bool created = false;
};

ImeState g;

class ImeEditor : public Editor {
 public:
  void commit(const std::string& text) override {
    if (text.empty()) return;
    int err = ime_commit_string(text.c_str());
    if (err != 0) log_error("ime_commit_string failed: " + std::to_string(err));
    buffer_ += text;
  }

  void delete_backward(int count) override {
    if (count <= 0) return;
    // Deleting through the surrounding-text request is ordered with
    // ime_commit_string() by the IME framework, so a word replacement
    // (delete old word, commit new one) can't race. Backspace key events
    // are delivered on a separate input path and may arrive after the
    // commits; keep them only as a fallback for widgets without support.
    int err = ime_delete_surrounding_text(-count, count);
    if (err != 0) {
      log_error("ime_delete_surrounding_text(-" + std::to_string(count) + "," +
                std::to_string(count) + ") failed: " + std::to_string(err) +
                "; falling back to BackSpace key events");
      for (int i = 0; i < count; ++i) {
        ime_send_key_event(IME_KEY_BackSpace, IME_KEY_MASK_PRESSED, true);
        ime_send_key_event(IME_KEY_BackSpace, IME_KEY_MASK_RELEASED, true);
      }
    }
    for (int i = 0; i < count; ++i) pop_codepoint();
  }

  std::string text_before_cursor() const override { return buffer_; }

  void send_enter() override {
    ime_send_key_event(IME_KEY_Return, IME_KEY_MASK_PRESSED, true);
    ime_send_key_event(IME_KEY_Return, IME_KEY_MASK_RELEASED, true);
    buffer_ += "\n";
  }

  void hide() override {
    // Ask the framework to hide the input panel; if that fails, hide the
    // window directly so the key never appears dead.
    int err = ime_request_hide();
    log_info("ime_request_hide -> " + std::to_string(err));
    if (err != 0 && g.win) evas_object_hide(g.win);
  }

  void reset() { buffer_.clear(); }
  void seed(const std::string& before_cursor) { buffer_ = before_cursor; }

 private:
  void pop_codepoint() {
    if (buffer_.empty()) return;
    size_t i = buffer_.size();
    while (i > 0 && (static_cast<unsigned char>(buffer_[i - 1]) & 0xC0) == 0x80) --i;
    if (i > 0) --i;
    buffer_.erase(i);
  }

  std::string buffer_;
};

ImeEditor g_editor;

ReturnKey map_return_key(Ecore_IMF_Input_Panel_Return_Key_Type type) {
  switch (type) {
    case ECORE_IMF_INPUT_PANEL_RETURN_KEY_TYPE_DONE:
      return ReturnKey::Done;
    case ECORE_IMF_INPUT_PANEL_RETURN_KEY_TYPE_GO:
      return ReturnKey::Go;
    case ECORE_IMF_INPUT_PANEL_RETURN_KEY_TYPE_JOIN:
      return ReturnKey::Join;
    case ECORE_IMF_INPUT_PANEL_RETURN_KEY_TYPE_LOGIN:
      return ReturnKey::Login;
    case ECORE_IMF_INPUT_PANEL_RETURN_KEY_TYPE_NEXT:
      return ReturnKey::Next;
    case ECORE_IMF_INPUT_PANEL_RETURN_KEY_TYPE_SEARCH:
      return ReturnKey::Search;
    case ECORE_IMF_INPUT_PANEL_RETURN_KEY_TYPE_SEND:
      return ReturnKey::Send;
    case ECORE_IMF_INPUT_PANEL_RETURN_KEY_TYPE_SIGNIN:
      return ReturnKey::SignIn;
    default:
      return ReturnKey::Default;
  }
}

void apply_context(ime_context_h context) {
  Ecore_IMF_Input_Panel_Layout layout = ECORE_IMF_INPUT_PANEL_LAYOUT_NORMAL;
  if (context && ime_context_get_layout(context, &layout) != IME_ERROR_NONE) {
    layout = ECORE_IMF_INPUT_PANEL_LAYOUT_NORMAL;
  }
  bool password = false;
  if (context) ime_context_get_password_mode(context, &password);
  Ecore_IMF_Input_Panel_Return_Key_Type rk = ECORE_IMF_INPUT_PANEL_RETURN_KEY_TYPE_DEFAULT;
  if (context) ime_context_get_return_key_type(context, &rk);

  g.session.kb().reset_context();
  g.session.kb().set_input_mode(
      layout == ECORE_IMF_INPUT_PANEL_LAYOUT_NUMBERONLY ? InputMode::NumberOnly : InputMode::Text);
  g.session.kb().set_password_mode(password);
  g.session.kb().set_return_key(map_return_key(rk));
  log_info("context layout=" + std::to_string((int)layout) + " password=" + (password ? "1" : "0") +
           " return_key=" + std::to_string((int)rk));
}

Eina_Bool on_timer(void*) {
  g.session.tick();
  return ECORE_CALLBACK_RENEW;
}

// ---------- IME callbacks ----------

void ime_app_create_cb(void* /*user_data*/) {
  g.win = ime_get_main_window();
  if (!g.win) {
    log_error("ime_get_main_window returned null");
    return;
  }
  int w = 0, h = 0;
  elm_win_screen_size_get(g.win, nullptr, nullptr, &w, &h);
  if (w <= 0) w = 360;
  if (h <= 0) h = 360;
  // Full-screen keyboard: the watch screen is square so portrait and
  // landscape requests are identical.
  int err = ime_set_size(w, h, h, w);
  log_info("ime_set_size(" + std::to_string(w) + "," + std::to_string(h) + ") -> " +
           std::to_string(err));

  std::string res = wristboard::shell::resource_dir();
  if (!res.empty() && res.back() != '/') res += '/';
  std::string font_dir = res + "fonts";

  bool ok = g.session.init(font_dir);
  g.session.set_editor(&g_editor);
  if (!ok) log_error("session init failed; continuing with fallback rendering");

  Evas_Object* img = g.session.attach(g.win);
  if (img) {
    elm_win_resize_object_add(g.win, img);
    evas_object_show(img);
  } else {
    log_error("failed to attach keyboard image");
  }

  g.timer = ecore_timer_add(0.033, on_timer, nullptr);
  g.created = true;
  g.session.render();
  log_info("IME created");
}

void ime_app_terminate_cb(void* /*user_data*/) {
  log_info("ime_app_terminate_cb");
  if (g.timer) {
    ecore_timer_del(g.timer);
    g.timer = nullptr;
  }
  g.session.shutdown();
  g.created = false;
}

void ime_app_show_cb(int ic, ime_context_h context, void* /*user_data*/) {
  log_info("ime_app_show_cb ic=" + std::to_string(ic));
  if (!g.win) g.win = ime_get_main_window();
  apply_context(context);
  g_editor.reset();
  int req = ime_request_surrounding_text(-1, 0);
  log_info("ime_request_surrounding_text -> " + std::to_string(req));
  if (g.win) evas_object_show(g.win);
  g.session.render();
}

void ime_app_hide_cb(int ic, void* /*user_data*/) {
  log_info("ime_app_hide_cb ic=" + std::to_string(ic));
  if (g.win) evas_object_hide(g.win);
}

void on_focus_in(int ic, void* /*user_data*/) {
  log_info("focus_in ic=" + std::to_string(ic));
}

void on_focus_out(int ic, void* /*user_data*/) {
  log_info("focus_out ic=" + std::to_string(ic));
}

void on_surrounding_text(int /*context_id*/, const char* text, int cursor_pos,
                                     void* /*user_data*/) {
  std::string t = text ? text : "";
  size_t pos = cursor_pos > 0 ? (size_t)cursor_pos : 0;
  if (pos > t.size()) pos = t.size();
  while (pos > 0 && pos < t.size() &&
         (static_cast<unsigned char>(t[pos]) & 0xC0) == 0x80) {
    --pos;  // never split a UTF-8 sequence
  }
  g_editor.seed(t.substr(0, pos));
  g.session.kb().external_text_changed();
  g.session.render();
  log_info("surrounding_text len=" + std::to_string(t.size()) + " cursor=" +
           std::to_string(cursor_pos));
}

void on_input_context_reset(void* /*user_data*/) {
  g_editor.reset();
  g.session.kb().reset_context();
  g.session.render();
}

void on_layout_set(Ecore_IMF_Input_Panel_Layout layout, void* /*user_data*/) {
  log_info("layout_set " + std::to_string((int)layout));
  g.session.kb().reset_context();
  g.session.kb().set_input_mode(
      layout == ECORE_IMF_INPUT_PANEL_LAYOUT_NUMBERONLY ? InputMode::NumberOnly : InputMode::Text);
  g.session.render();
}

void on_return_key_type_set(Ecore_IMF_Input_Panel_Return_Key_Type type, void* /*user_data*/) {
  g.session.kb().set_return_key(map_return_key(type));
  g.session.render();
}

void on_return_key_state_set(bool disabled, void* /*user_data*/) {
  log_info(std::string("return_key_state disabled=") + (disabled ? "1" : "0"));
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  log_info("Wristboard IME starting");

  ime_callback_s basic_callback = {};
  basic_callback.create = ime_app_create_cb;
  basic_callback.terminate = ime_app_terminate_cb;
  basic_callback.show = ime_app_show_cb;
  basic_callback.hide = ime_app_hide_cb;

  ime_event_set_focus_in_cb(on_focus_in, nullptr);
  ime_event_set_focus_out_cb(on_focus_out, nullptr);
  ime_event_set_surrounding_text_updated_cb(on_surrounding_text, nullptr);
  ime_event_set_input_context_reset_cb(on_input_context_reset, nullptr);
  ime_event_set_layout_set_cb(on_layout_set, nullptr);
  ime_event_set_return_key_type_set_cb(on_return_key_type_set, nullptr);
  ime_event_set_return_key_state_set_cb(on_return_key_state_set, nullptr);

  int err = ime_run(&basic_callback, nullptr);
  log_info("ime_run exited: " + std::to_string(err));
  return 0;
}
