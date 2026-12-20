// Wristboard cairo renderer: paints the 360x360 keyboard for any controller
// state (shared by the Tizen shells and the host PNG preview tool).
#pragma once

#include <memory>
#include <string>

#include "wristboard/types.h"

// Global cairo type (cairo.h defines `typedef struct _cairo cairo_t;`).
struct _cairo;

namespace wristboard {

class KeyboardController;

class Renderer {
 public:
  Renderer();
  ~Renderer();
  Renderer(const Renderer&) = delete;
  Renderer& operator=(const Renderer&) = delete;

  // Loads Poppins + Noto Sans from `font_dir` and the color emoji font from
  // `emoji_font_path` (e.g. /usr/share/fallback_fonts/BreezeColorEmoji.ttf).
  bool load_fonts(const std::string& font_dir, const std::string& emoji_font_path);

  bool fonts_loaded() const;
  bool emoji_loaded() const;

  // Renders one frame onto a cairo context targeting a 360x360 image surface.
  // `now_ms` drives transient UI (toast).
  void render(::_cairo* cr, const KeyboardController& kb, double now_ms);

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace wristboard
