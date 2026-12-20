#include "wb_shell.h"

#include <appfw/app_common.h>
#include <dlog.h>

#include <time.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <vector>

namespace wristboard {
namespace shell {

namespace {

const char* kLogTag = "Wristboard";

std::string app_path(char* (*fn)()) {
  char* p = fn();
  if (!p) return "";
  std::string out = p;
  std::free(p);
  return out;
}

bool file_readable(const std::string& path) { return ::access(path.c_str(), R_OK) == 0; }

}  // namespace

uint64_t now_ms() {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000L);
}

void log_info(const std::string& msg) { dlog_print(DLOG_INFO, kLogTag, "%s", msg.c_str()); }

void log_error(const std::string& msg) { dlog_print(DLOG_ERROR, kLogTag, "%s", msg.c_str()); }

std::string resource_dir() { return app_path(app_get_resource_path); }
std::string data_dir() { return app_path(app_get_data_path); }

std::string load_settings() {
  std::string dir = data_dir();
  if (dir.empty()) return "";
  std::ifstream in(dir + "/settings.conf");
  if (!in) return "";
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

void save_settings(const std::string& text) {
  std::string dir = data_dir();
  if (dir.empty()) return;
  std::ofstream out(dir + "/settings.conf", std::ios::trunc);
  if (!out) {
    log_error("failed to write settings");
    return;
  }
  out << text;
}

std::string emoji_font_path() {
  static const char* const kCandidates[] = {
      "/usr/share/fallback_fonts/BreezeColorEmoji.ttf",
      "/usr/share/fallback_fonts/SECEmoji.ttf",
      "/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf",
  };
  for (const char* p : kCandidates) {
    if (file_readable(p)) return p;
  }
  return "";
}

// ---------- Haptics ----------

Haptics::Haptics() = default;

Haptics::~Haptics() { stop(); }

void Haptics::start() {
  if (open_) return;
  haptic_device_h h = nullptr;
  int err = device_haptic_open(0, &h);
  if (err == 0 && h) {
    handle_ = h;
    open_ = true;
  } else {
    log_error("haptic open failed: " + std::to_string(err));
  }
}

void Haptics::vibrate(int duration_ms) {
  if (!open_ || !handle_) return;
  if (duration_ms <= 0) return;
  if (duration_ms > 60) duration_ms = 60;
  haptic_effect_h effect = nullptr;
  device_haptic_vibrate(handle_, duration_ms, 70, &effect);
}

void Haptics::stop() {
  if (open_ && handle_) {
    device_haptic_close(handle_);
  }
  open_ = false;
  handle_ = nullptr;
}

// ---------- Frame ----------

Frame::Frame() = default;

Frame::~Frame() {
  if (cr_) cairo_destroy(cr_);
  if (surface_) cairo_surface_destroy(surface_);
}

bool Frame::init(int width, int height, const std::string& font_dir) {
  width_ = width > 0 ? width : 360;
  height_ = height > 0 ? height : 360;
  bool fonts_ok = renderer_.load_fonts(font_dir, emoji_font_path());
  log_info(std::string("fonts=") + (fonts_ok ? "ok" : "fallback-sans") +
           " emoji=" + (renderer_.emoji_loaded() ? "ok" : "missing") + " font_dir=" + font_dir);
  surface_ = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width_, height_);
  if (cairo_surface_status(surface_) != CAIRO_STATUS_SUCCESS) {
    log_error("cairo surface allocation failed");
    cairo_surface_destroy(surface_);
    surface_ = nullptr;
    return false;
  }
  cr_ = cairo_create(surface_);
  return true;
}

Evas_Object* Frame::attach(Evas_Object* win) {
  if (!win || img_) return img_;
  img_ = evas_object_image_add(evas_object_evas_get(win));
  evas_object_image_size_set(img_, width_, height_);
  evas_object_image_fill_set(img_, 0, 0, width_, height_);
  evas_object_image_colorspace_set(img_, EVAS_COLORSPACE_ARGB8888);
  evas_object_image_alpha_set(img_, EINA_FALSE);
  evas_object_size_hint_weight_set(img_, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
  evas_object_size_hint_align_set(img_, EVAS_HINT_FILL, EVAS_HINT_FILL);
  return img_;
}

bool Frame::draw(const KeyboardController& kb, uint64_t now_ms) {
  if (!cr_ || !surface_) return false;
  renderer_.render(cr_, kb, (double)now_ms);
  cairo_surface_flush(surface_);
  if (!img_) return true;
  const int w = width_;
  const int h = height_;
  const int stride = cairo_image_surface_get_stride(surface_);
  const unsigned char* src = cairo_image_surface_get_data(surface_);
  if (!src) return false;
  unsigned char* dst = static_cast<unsigned char*>(evas_object_image_data_get(img_, EINA_TRUE));
  if (!dst) return false;
  if (stride == w * 4) {
    std::memcpy(dst, src, (size_t)w * (size_t)h * 4U);
  } else {
    for (int y = 0; y < h; ++y) {
      std::memcpy(dst + (size_t)y * (size_t)w * 4U, src + (size_t)y * (size_t)stride,
                  (size_t)w * 4U);
    }
  }
  evas_object_image_data_set(img_, dst);
  evas_object_image_data_update_add(img_, 0, 0, w, h);
  return true;
}

// ---------- KeyboardSession ----------

namespace {

void session_mouse_down(void* data, Evas*, Evas_Object*, void* event_info) {
  auto* self = static_cast<KeyboardSession*>(data);
  auto* ev = static_cast<Evas_Event_Mouse_Down*>(event_info);
  self->pointer_down(ev->canvas.x, ev->canvas.y);
}

void session_mouse_move(void* data, Evas*, Evas_Object*, void* event_info) {
  auto* self = static_cast<KeyboardSession*>(data);
  auto* ev = static_cast<Evas_Event_Mouse_Move*>(event_info);
  self->pointer_move(ev->cur.canvas.x, ev->cur.canvas.y);
}

void session_mouse_up(void* data, Evas*, Evas_Object*, void* event_info) {
  auto* self = static_cast<KeyboardSession*>(data);
  auto* ev = static_cast<Evas_Event_Mouse_Up*>(event_info);
  self->pointer_up(ev->canvas.x, ev->canvas.y);
}

void session_multi_down(void* data, Evas*, Evas_Object*, void* event_info) {
  auto* self = static_cast<KeyboardSession*>(data);
  auto* ev = static_cast<Evas_Event_Multi_Down*>(event_info);
  if (ev->device != 0) return;
  self->pointer_down((double)ev->canvas.x + ev->canvas.xsub,
                     (double)ev->canvas.y + ev->canvas.ysub);
}

void session_multi_move(void* data, Evas*, Evas_Object*, void* event_info) {
  auto* self = static_cast<KeyboardSession*>(data);
  auto* ev = static_cast<Evas_Event_Multi_Move*>(event_info);
  if (ev->device != 0) return;
  self->pointer_move((double)ev->cur.canvas.x + ev->cur.canvas.xsub,
                     (double)ev->cur.canvas.y + ev->cur.canvas.ysub);
}

void session_multi_up(void* data, Evas*, Evas_Object*, void* event_info) {
  auto* self = static_cast<KeyboardSession*>(data);
  auto* ev = static_cast<Evas_Event_Multi_Up*>(event_info);
  if (ev->device != 0) return;
  self->pointer_up((double)ev->canvas.x + ev->canvas.xsub,
                   (double)ev->canvas.y + ev->canvas.ysub);
}

}  // namespace

KeyboardSession::KeyboardSession() = default;

KeyboardSession::~KeyboardSession() { shutdown(); }

bool KeyboardSession::init(const std::string& font_dir) {
  if (initialized_) return true;
  kb_.apply_settings_string(load_settings());
  if (!frame_.init(360, 360, font_dir)) {
    log_error("frame init failed");
    return false;
  }
  haptics_.start();
  initialized_ = true;
  return true;
}

Evas_Object* KeyboardSession::attach(Evas_Object* win) {
  img_ = frame_.attach(win);
  if (!img_) return nullptr;
  evas_object_event_callback_add(img_, EVAS_CALLBACK_MOUSE_DOWN, session_mouse_down, this);
  evas_object_event_callback_add(img_, EVAS_CALLBACK_MOUSE_MOVE, session_mouse_move, this);
  evas_object_event_callback_add(img_, EVAS_CALLBACK_MOUSE_UP, session_mouse_up, this);
  evas_object_event_callback_add(img_, EVAS_CALLBACK_MULTI_DOWN, session_multi_down, this);
  evas_object_event_callback_add(img_, EVAS_CALLBACK_MULTI_MOVE, session_multi_move, this);
  evas_object_event_callback_add(img_, EVAS_CALLBACK_MULTI_UP, session_multi_up, this);
  return img_;
}

void KeyboardSession::set_editor(Editor* editor) {
  editor_ = editor;
  kb_.set_editor(editor);
}

void KeyboardSession::map_point(double* x, double* y) const {
  if (!img_) return;
  int ix = 0, iy = 0, iw = 0, ih = 0;
  evas_object_geometry_get(img_, &ix, &iy, &iw, &ih);
  const int rw = frame_.width();
  const int rh = frame_.height();
  if (iw > 0 && iw != rw) *x = *x * (double)rw / (double)iw;
  if (ih > 0 && ih != rh) *y = *y * (double)rh / (double)ih;
}

void KeyboardSession::drain_feedback() {
  int ms = 0;
  while (kb_.take_haptic(&ms)) {
    haptics_.vibrate(ms);
  }
  if (kb_.take_settings_dirty()) {
    save_settings(kb_.settings_string());
  }
}

void KeyboardSession::pointer_down(double x, double y) {
  map_point(&x, &y);
  kb_.touch_down(x, y, (double)now_ms());
  drain_feedback();
  render();
}

void KeyboardSession::pointer_move(double x, double y) {
  map_point(&x, &y);
  kb_.touch_move(x, y, (double)now_ms());
  drain_feedback();
  render();
}

void KeyboardSession::pointer_up(double x, double y) {
  map_point(&x, &y);
  kb_.touch_up(x, y, (double)now_ms());
  drain_feedback();
  render();
}

void KeyboardSession::tick() {
  const double now = (double)now_ms();
  kb_.tick(now);
  drain_feedback();
  const bool toast = kb_.toast_remaining(now) > 0.0;
  if (kb_.touching() || toast != toast_active_) {
    render();
  }
  toast_active_ = toast;
}

void KeyboardSession::render() {
  if (!initialized_) return;
  frame_.draw(kb_, now_ms());
}

void KeyboardSession::shutdown() {
  haptics_.stop();
  initialized_ = false;
}

}  // namespace shell
}  // namespace wristboard
