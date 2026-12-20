// Wristboard Lab: standalone demo app hosting the same keyboard controller
// and renderer as the system IME, backed by an in-memory text buffer.
#include <Elementary.h>
#include <app.h>
#include <dlog.h>
#include <inputmethod_manager.h>

#include <dlfcn.h>

#include <cstdlib>
#include <memory>
#include <string>

#include "wb_shell.h"
#include "wristboard/editor.h"

namespace {

using wristboard::Editor;
using wristboard::shell::KeyboardSession;
using wristboard::shell::log_error;
using wristboard::shell::log_info;

struct LabState {
  Evas_Object* win = nullptr;
  Evas_Object* conform = nullptr;
  Ecore_Timer* timer = nullptr;
  KeyboardSession session;
  std::string resource_dir;
};

LabState g;

class LabEditor : public Editor {
 public:
  void commit(const std::string& text) override { buffer_ += text; }

  void delete_backward(int count) override {
    for (int i = 0; i < count; ++i) pop_codepoint();
  }

  std::string text_before_cursor() const override { return buffer_; }

  void send_enter() override { buffer_ += "\n"; }

  void hide() override {
    // The demo fills the whole screen, so there is nothing behind the
    // keyboard to reveal; log the request instead.
    log_info("lab: hide requested");
  }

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

LabEditor g_editor;

Eina_Bool on_timer(void*) {
  g.session.tick();
  return ECORE_CALLBACK_RENEW;
}

void start_timer() {
  if (!g.timer) g.timer = ecore_timer_add(0.033, on_timer, nullptr);
}

void stop_timer() {
  if (g.timer) {
    ecore_timer_del(g.timer);
    g.timer = nullptr;
  }
}

void on_delete_request(void*, Evas_Object*, void*) { ui_app_exit(); }

// Opening Wristboard Lab also makes Wristboard the active system keyboard:
// the stock IME Selector on Tizen 4.0 updates its radio button but does not
// always notify ISF to switch. `ime_manager_get_active_ime` is the public
// manager API; the matching "set active" control entry point is not exported
// in the public header, so it is resolved from libscim at runtime.
constexpr const char* kImeAppId = "com.wristboard.tizen";

void activate_system_keyboard() {
  char* active = nullptr;
  if (ime_manager_get_active_ime(&active) == 0 && active) {
    std::string cur(active);
    std::free(active);
    if (cur == kImeAppId) return;
  }
  void* lib = dlopen("libscim-1.0.so.8", RTLD_NOW | RTLD_GLOBAL);
  if (!lib) {
    log_error("activate IME: dlopen(libscim-1.0.so.8) failed");
    return;
  }
  typedef int (*SetActiveImeFn)(const char*);
  auto set_active =
      reinterpret_cast<SetActiveImeFn>(dlsym(lib, "isf_control_set_active_ime"));
  if (set_active) {
    set_active(kImeAppId);
    char* now = nullptr;
    if (ime_manager_get_active_ime(&now) == 0 && now) {
      log_info(std::string("activate IME: active is now ") + now);
      std::free(now);
    } else {
      log_error("activate IME: could not read back active IME");
    }
  } else {
    log_error("activate IME: isf_control_set_active_ime not found");
  }
  dlclose(lib);
}

bool app_create(void*) {
  activate_system_keyboard();
  g.resource_dir = wristboard::shell::resource_dir();
  std::string font_dir = g.resource_dir;
  if (!font_dir.empty() && font_dir.back() != '/') font_dir += '/';
  font_dir += "fonts";
  if (!g.session.init(font_dir)) log_error("session init failed; continuing without fonts");
  g.session.set_editor(&g_editor);

  g.win = elm_win_util_standard_add("com.wristboard.tizen.lab", "Wristboard Lab");
  elm_win_autodel_set(g.win, EINA_TRUE);
  if (elm_win_wm_rotation_supported_get(g.win)) {
    int rotations[4] = {0, 90, 180, 270};
    elm_win_wm_rotation_available_rotations_set(g.win, rotations, 4);
  }
  evas_object_smart_callback_add(g.win, "delete,request", on_delete_request, nullptr);

  g.conform = elm_conformant_add(g.win);
  elm_win_indicator_mode_set(g.win, ELM_WIN_INDICATOR_HIDE);
  evas_object_size_hint_weight_set(g.conform, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
  elm_win_resize_object_add(g.win, g.conform);

  Evas_Object* img = g.session.attach(g.conform);
  if (img) {
    elm_object_content_set(g.conform, img);
    evas_object_show(img);
  }

  evas_object_show(g.conform);
  evas_object_show(g.win);

  start_timer();
  g.session.render();
  log_info("Wristboard Lab created; resource_dir=" + g.resource_dir);
  return true;
}

void app_terminate(void*) {
  stop_timer();
  g.session.shutdown();
}

void app_pause(void*) { stop_timer(); }

void app_resume(void*) {
  start_timer();
  g.session.render();
}

}  // namespace

int main(int argc, char* argv[]) {
  ui_app_lifecycle_callback_s callbacks = {};
  callbacks.create = app_create;
  callbacks.terminate = app_terminate;
  callbacks.pause = app_pause;
  callbacks.resume = app_resume;
  return ui_app_main(argc, argv, &callbacks, nullptr);
}
