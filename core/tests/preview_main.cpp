// Host PNG preview generator: renders key Wristboard states to build/preview/.
#include <cairo.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "wristboard/keyboard.h"
#include "wristboard/render.h"

using namespace wristboard;

namespace {

class BufferEditor : public Editor {
 public:
  std::string text;
  int enters = 0;

  void commit(const std::string& t) override { text += t; }
  void delete_backward(int count) override { utf8_pop_back(&text, count); }
  std::string text_before_cursor() const override { return text; }
  void send_enter() override {
    text += "\n";
    ++enters;
  }
};

const Key* find_key(const KeyboardController& kb, KeyKind kind, const std::string& label = "") {
  for (const Key& k : kb.keys()) {
    if (k.kind == kind && (label.empty() || k.label == label || k.lower == label)) return &k;
  }
  return nullptr;
}

const Key* find_letter(const KeyboardController& kb, const std::string& lower) {
  for (const Key& k : kb.keys()) {
    if (k.kind == KeyKind::Letter && k.lower == lower) return &k;
  }
  return nullptr;
}

void tap(KeyboardController& kb, const Key& k, double t) {
  double x = k.rect.cx(), y = k.rect.cy();
  kb.touch_down(x, y, t);
  kb.touch_up(x, y, t + 40.0);
}

}  // namespace

int main(int argc, char** argv) {
  std::string font_dir = "tizen-app/res/fonts";
  std::string emoji_font;
  std::string out_dir = "build/preview";
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--fonts" && i + 1 < argc) font_dir = argv[++i];
    else if (a == "--emoji" && i + 1 < argc) emoji_font = argv[++i];
    else if (a == "--out" && i + 1 < argc) out_dir = argv[++i];
    else if (a == "--help" || a == "-h") {
      std::printf("usage: wb_preview [--fonts DIR] [--emoji FILE] [--out DIR]\n");
      return 0;
    }
  }

  Renderer renderer;
  bool fonts_ok = renderer.load_fonts(font_dir, emoji_font);
  std::printf("fonts=%s emoji=%s\n", fonts_ok ? "ok" : "fallback-sans",
              renderer.emoji_loaded() ? "ok" : "missing");

  int saved = 0;
  auto save = [&](const std::string& name, KeyboardController& kb, double now_ms) {
    cairo_surface_t* surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 360, 360);
    cairo_t* cr = cairo_create(surf);
    renderer.render(cr, kb, now_ms);
    cairo_destroy(cr);
    std::string path = out_dir + "/" + name;
    cairo_status_t st = cairo_surface_write_to_png(surf, path.c_str());
    cairo_surface_destroy(surf);
    if (st == CAIRO_STATUS_SUCCESS) {
      ++saved;
      std::printf("wrote %s\n", path.c_str());
    } else {
      std::fprintf(stderr, "failed to write %s\n", path.c_str());
    }
  };

  // 01 — Dark letters, typing with suggestions (mirrors the Gboard Wear hero shot).
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    ed.text = "Hello how are you";
    kb.reset_context();
    save("01_letters_dark.png", kb, 1000.0);
  }

  // 02 — Dark letters with prefix suggestions ("Hel" -> hello, help, ...).
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    ed.text = "Hel";
    kb.reset_context();
    save("02_letters_suggestions.png", kb, 1000.0);
  }

  // 03 — Spanish layout (10-key second row with ñ).
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    kb.set_language(Language::Spanish);
    ed.text = "Hola, ¿cómo est";
    kb.reset_context();
    save("03_letters_spanish.png", kb, 1000.0);
  }

  // 04 — Light theme idle keyboard with toolbar visible.
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    kb.set_theme(ThemeId::Light);
    ed.text = "";
    kb.reset_context();
    save("04_letters_light.png", kb, 1000.0);
  }

  // 05 — AMOLED theme while composing (prefix suggestions).
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    kb.set_theme(ThemeId::Amoled);
    ed.text = "Good morn";
    kb.reset_context();
    save("05_letters_amoled.png", kb, 1000.0);
  }

  // 06 — Pressed key popup + suggestions.
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    ed.text = "Hel";
    kb.reset_context();
    const Key* k = find_letter(kb, "l");
    if (k) {
      kb.touch_down(k->rect.cx(), k->rect.cy(), 500.0);
      save("06_key_popup.png", kb, 520.0);
      kb.touch_up(k->rect.cx(), k->rect.cy(), 560.0);
    }
  }

  // 07 — Long-press alternates popup (e -> é è ê ë), second option selected.
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    kb.set_language(Language::Spanish);
    ed.text = "caf";
    kb.reset_context();
    const Key* k = find_letter(kb, "e");
    if (k) {
      double x = k->rect.cx(), y = k->rect.cy();
      kb.touch_down(x, y, 500.0);
      kb.tick(920.0);  // held > 380 ms -> alt popup
      kb.touch_move(x + 30.0, y, 940.0);
      save("07_alt_popup.png", kb, 960.0);
      kb.touch_up(x + 30.0, y, 980.0);
    }
  }

  // 08 — Symbols page.
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    ed.text = "";
    kb.reset_context();
    const Key* k = find_key(kb, KeyKind::ToolbarSymbols);
    if (k) tap(kb, *k, 500.0);
    save("08_symbols.png", kb, 600.0);
  }

  // 09 — Second symbols page.
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    ed.text = "";
    kb.reset_context();
    const Key* syms = find_key(kb, KeyKind::ToolbarSymbols);
    if (syms) tap(kb, *syms, 500.0);
    const Key* more = find_key(kb, KeyKind::SymbolsMore);
    if (more) tap(kb, *more, 600.0);
    save("09_symbols_more.png", kb, 700.0);
  }

  // 10 — Emoji page (smileys).
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    ed.text = "";
    kb.reset_context();
    const Key* emoji = find_key(kb, KeyKind::ToolbarEmoji);
    if (emoji) tap(kb, *emoji, 500.0);
    save("10_emoji.png", kb, 600.0);
  }

  // 11 — Emoji page, hearts category, light theme.
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    kb.set_theme(ThemeId::Light);
    kb.reset_context();
    const Key* emoji = find_key(kb, KeyKind::ToolbarEmoji);
    if (emoji) tap(kb, *emoji, 500.0);
    for (const Key& k : kb.keys()) {
      if (k.kind == KeyKind::EmojiCategory && k.index == 2) {
        tap(kb, k, 600.0);
        break;
      }
    }
    save("11_emoji_hearts_light.png", kb, 700.0);
  }

  // 12 — PIN page (numeric input mode).
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    kb.set_input_mode(InputMode::NumberOnly);
    kb.reset_context();
    const Key* one = find_key(kb, KeyKind::PinDigit, "1");
    if (one) tap(kb, *one, 500.0);
    save("12_pin.png", kb, 600.0);
  }

  // 13 — Language overlay (long-press space).
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    ed.text = "Hello";
    kb.reset_context();
    const Key* space = find_key(kb, KeyKind::Space);
    if (space) {
      kb.touch_down(space->rect.cx(), space->rect.cy(), 500.0);
      kb.tick(1060.0);
      kb.touch_up(space->rect.cx(), space->rect.cy(), 1100.0);
    }
    save("13_language_overlay.png", kb, 1150.0);
  }

  // 14 — Settings overlay (long-press ?123).
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    ed.text = "";
    kb.reset_context();
    const Key* syms = find_key(kb, KeyKind::ToolbarSymbols);
    if (syms) {
      kb.touch_down(syms->rect.cx(), syms->rect.cy(), 500.0);
      kb.tick(1060.0);
      kb.touch_up(syms->rect.cx(), syms->rect.cy(), 1100.0);
    }
    save("14_settings_overlay.png", kb, 1150.0);
  }

  // 15 — Glide trail mid-swipe across "hello".
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    ed.text = "";
    kb.reset_context();
    const std::string word = "hello";
    std::vector<Point> centers;
    for (char c : word) {
      const Key* k = find_letter(kb, std::string(1, c));
      if (!k) continue;
      centers.push_back(Point{k->rect.cx(), k->rect.cy()});
    }
    if (centers.size() == word.size()) {
      double t = 500.0;
      kb.touch_down(centers[0].x, centers[0].y, t);
      // Go through h, e, l and halfway to o.
      std::vector<Point> stops = {centers[0], centers[1], centers[2], centers[3], centers[4]};
      for (size_t s = 1; s < stops.size(); ++s) {
        Point a = stops[s - 1], b = stops[s];
        int steps = 6;
        for (int i = 1; i <= steps; ++i) {
          double f = (double)i / (double)steps;
          t += 16.0;
          kb.touch_move(a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, t);
        }
      }
      save("15_glide_trail.png", kb, t);
      kb.touch_up(stops.back().x, stops.back().y, t + 20.0);
    }
  }

  // 16 — Amoled emoji page.
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    kb.set_theme(ThemeId::Amoled);
    kb.reset_context();
    const Key* emoji = find_key(kb, KeyKind::ToolbarEmoji);
    if (emoji) tap(kb, *emoji, 500.0);
    save("16_emoji_amoled.png", kb, 600.0);
  }

  // 17 — Toast (mic tapped).
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    ed.text = "";
    kb.reset_context();
    const Key* mic = find_key(kb, KeyKind::ToolbarMic);
    if (mic) tap(kb, *mic, 500.0);
    save("17_toast.png", kb, 700.0);
  }

  // 18 — Emoji rendered inside the preview line (colour fallback).
  {
    BufferEditor ed;
    KeyboardController kb;
    kb.set_editor(&ed);
    ed.text = "Hi ";
    kb.reset_context();
    const Key* emoji = find_key(kb, KeyKind::ToolbarEmoji);
    if (emoji) tap(kb, *emoji, 500.0);
    const Key* first = find_key(kb, KeyKind::EmojiItem);
    if (first) tap(kb, *first, 600.0);
    const Key* abc = find_key(kb, KeyKind::EmojiABC);
    if (abc) tap(kb, *abc, 700.0);
    save("18_preview_emoji.png", kb, 800.0);
  }

  std::printf("saved %d previews to %s\n", saved, out_dir.c_str());
  return saved > 0 ? 0 : 1;
}
