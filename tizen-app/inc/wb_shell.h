// Shared Tizen shell helpers: clock, logging, settings file, haptics, the
// cairo -> Evas image frame and the input session used by both the IME and the
// Lab app.
#pragma once

#include <Ecore.h>
#include <Evas.h>
#include <cairo.h>
#include <device/haptic.h>

#include <cstdint>
#include <string>

#include "wristboard/editor.h"
#include "wristboard/keyboard.h"
#include "wristboard/render.h"

namespace wristboard {
namespace shell {

uint64_t now_ms();
void log_info(const std::string& msg);
void log_error(const std::string& msg);

// Paths supplied by the Tizen app framework.
std::string resource_dir();
std::string data_dir();

// Reads/writes the small settings string under data_dir()/settings.conf.
std::string load_settings();
void save_settings(const std::string& text);

// Emoji font: prefers the device's color emoji fallback font.
std::string emoji_font_path();

class Haptics {
 public:
  Haptics();
  ~Haptics();
  Haptics(const Haptics&) = delete;
  Haptics& operator=(const Haptics&) = delete;

  void start();
  void vibrate(int duration_ms);
  void stop();

 private:
  haptic_device_h handle_ = nullptr;
  bool open_ = false;
};

// Owns a cairo surface and the Evas image that shows it.
class Frame {
 public:
  Frame();
  ~Frame();
  Frame(const Frame&) = delete;
  Frame& operator=(const Frame&) = delete;

  // Loads bundled fonts and the system emoji font. Returns true if the
  // Poppins faces loaded (cairo "Sans" fallback otherwise).
  bool init(int width, int height, const std::string& font_dir);

  // Creates the Evas image using the evas of `win`. Caller is responsible for
  // stacking (resize object / content set) and showing it.
  Evas_Object* attach(Evas_Object* win);

  // Renders the controller and copies the pixels into the Evas image.
  bool draw(const KeyboardController& kb, uint64_t now_ms);

  Evas_Object* image() const { return img_; }
  Renderer& renderer() { return renderer_; }
  int width() const { return width_; }
  int height() const { return height_; }

 private:
  Renderer renderer_;
  cairo_surface_t* surface_ = nullptr;
  cairo_t* cr_ = nullptr;
  Evas_Object* img_ = nullptr;
  int width_ = 0;
  int height_ = 0;
};

// Glue between one Evas window and one KeyboardController: owns the frame,
// controller, haptics and settings persistence, converts Evas pointer events
// into 360x360 touch coordinates, and renders when state changes.
class KeyboardSession {
 public:
  KeyboardSession();
  ~KeyboardSession();
  KeyboardSession(const KeyboardSession&) = delete;
  KeyboardSession& operator=(const KeyboardSession&) = delete;

  // Loads saved settings, initialises fonts/emoji and opens the haptic device.
  // `font_dir` is the packaged res/fonts directory.
  bool init(const std::string& font_dir);

  // Creates the image inside `win` and hooks pointer events. Returns the
  // image (not yet shown; the caller decides size hints / show).
  Evas_Object* attach(Evas_Object* win);

  void set_editor(Editor* editor);
  KeyboardController& kb() { return kb_; }
  const KeyboardController& kb() const { return kb_; }

  // Pointer handlers in 360x360 logical coordinates.
  void pointer_down(double x, double y);
  void pointer_move(double x, double y);
  void pointer_up(double x, double y);

  // Periodic tick (30 Hz timer): long-press timers, key repeat, transient UI.
  void tick();

  // Immediate repaint.
  void render();

  void shutdown();

 private:
  void map_point(double* x, double* y) const;
  void drain_feedback();

  Frame frame_;
  KeyboardController kb_;
  Haptics haptics_;
  Editor* editor_ = nullptr;
  Evas_Object* img_ = nullptr;
  bool toast_active_ = false;
  bool initialized_ = false;
};

}  // namespace shell
}  // namespace wristboard
