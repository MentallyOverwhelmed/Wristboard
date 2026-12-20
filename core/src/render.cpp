#include "wristboard/render.h"

#include "wristboard/keyboard.h"

#include <cairo.h>
#include <cairo-ft.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace wristboard {

namespace {

constexpr double kPi = 3.14159265358979323846;

enum FontSlot { kSemiBold = 0, kMedium = 1, kRegular = 2, kSlotCount = 3 };

struct EmojiBitmap {
  int w = 0;
  int h = 0;
  std::vector<unsigned char> bgra;  // premultiplied BGRA
};

void set_color(cairo_t* cr, const Color& c, double alpha = 1.0) {
  cairo_set_source_rgba(cr, c.r, c.g, c.b, c.a * alpha);
}

Rect inflate(const Rect& r, double dx, double dy) {
  return Rect{r.x - dx, r.y - dy, r.w + 2 * dx, r.h + 2 * dy};
}

Rect popup_rect_for(const Rect& key_rect) {
  const double w = 46.0;
  const double h = 50.0;
  double x = key_rect.cx() - w * 0.5;
  if (x < 12.0) x = 12.0;
  if (x + w > 348.0) x = 348.0 - w;
  double y = key_rect.y - h - 6.0;
  if (y < 28.0) y = key_rect.bottom() + 6.0;
  return Rect{x, y, w, h};
}

}  // namespace

struct Renderer::Impl {
  FT_Library ft = nullptr;
  FT_Face primary_ft[kSlotCount] = {};
  FT_Face fallback_ft[kSlotCount] = {};
  cairo_font_face_t* face[kSlotCount] = {};
  cairo_font_face_t* fallback_face[kSlotCount] = {};
  FT_Face emoji_ft = nullptr;
  bool emoji_is_color = false;
  std::unordered_map<uint64_t, EmojiBitmap> emoji_cache;
  cairo_font_options_t* font_options = nullptr;

  // ---------- path helpers ----------

  static void rrect(cairo_t* cr, const Rect& r, double radius) {
    double rad = std::min(radius, std::min(r.w, r.h) * 0.5);
    if (rad < 0.01) rad = 0.0;
    cairo_new_sub_path(cr);
    cairo_arc(cr, r.right() - rad, r.y + rad, rad, -kPi / 2.0, 0.0);
    cairo_arc(cr, r.right() - rad, r.bottom() - rad, rad, 0.0, kPi / 2.0);
    cairo_arc(cr, r.x + rad, r.bottom() - rad, rad, kPi / 2.0, kPi);
    cairo_arc(cr, r.x + rad, r.y + rad, rad, kPi, 3.0 * kPi / 2.0);
    cairo_close_path(cr);
  }

  static void fill_rrect(cairo_t* cr, const Rect& r, double radius, const Color& c,
                         double alpha = 1.0) {
    cairo_new_path(cr);
    rrect(cr, r, radius);
    set_color(cr, c, alpha);
    cairo_fill(cr);
  }

  static void stroke_rrect(cairo_t* cr, const Rect& r, double radius, const Color& c,
                           double line_w, double alpha = 1.0) {
    cairo_new_path(cr);
    rrect(cr, r, radius);
    set_color(cr, c, alpha);
    cairo_set_line_width(cr, line_w);
    cairo_stroke(cr);
  }

  static void fill_circle(cairo_t* cr, double cx, double cy, double r, const Color& c,
                          double alpha = 1.0) {
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, r, 0.0, 2.0 * kPi);
    set_color(cr, c, alpha);
    cairo_fill(cr);
  }

  // ---------- text ----------

  bool has_glyph(int slot, uint32_t cp) const {
    return primary_ft[slot] && FT_Get_Char_Index(primary_ft[slot], cp) != 0;
  }

  bool fallback_has_glyph(int slot, uint32_t cp) const {
    return fallback_ft[slot] && FT_Get_Char_Index(fallback_ft[slot], cp) != 0;
  }

  struct TextRun {
    cairo_font_face_t* face;
    std::string text;
  };

  std::vector<TextRun> shape(int slot, const std::string& text) const {
    std::vector<TextRun> runs;
    size_t i = 0;
    while (i < text.size()) {
      size_t start = i;
      uint32_t cp = utf8_next(text, i);
      bool use_fallback = !has_glyph(slot, cp) && fallback_has_glyph(slot, cp);
      cairo_font_face_t* f = use_fallback ? fallback_face[slot] : face[slot];
      if (!runs.empty() && runs.back().face == f) {
        runs.back().text.append(text, start, i - start);
      } else {
        runs.push_back(TextRun{f, text.substr(start, i - start)});
      }
    }
    return runs;
  }

  double text_width(cairo_t* cr, int slot, double px, const std::string& text) const {
    if (text.empty()) return 0.0;
    cairo_save(cr);
    double total = 0.0;
    if (!ft || !face[slot]) {
      cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                             slot == kSemiBold ? CAIRO_FONT_WEIGHT_BOLD
                                               : CAIRO_FONT_WEIGHT_NORMAL);
      cairo_set_font_size(cr, px);
      cairo_text_extents_t ext;
      cairo_text_extents(cr, text.c_str(), &ext);
      total = ext.x_advance;
    } else {
      for (const auto& run : shape(slot, text)) {
        if (run.face) {
          cairo_set_font_face(cr, run.face);
          cairo_set_font_size(cr, px);
        }
        cairo_text_extents_t ext;
        cairo_text_extents(cr, run.text.c_str(), &ext);
        total += ext.x_advance;
      }
    }
    cairo_restore(cr);
    return total;
  }

  // align: 0 left, 1 center, 2 right (relative to x); y is the baseline.
  void draw_text(cairo_t* cr, int slot, double px, const std::string& text, double x,
                 double baseline_y, const Color& col, int align = 1, double alpha = 1.0) const {
    if (text.empty()) return;
    cairo_save(cr);
    set_color(cr, col, alpha);
    double w = text_width(cr, slot, px, text);
    double start = x;
    if (align == 1) start = x - w * 0.5;
    else if (align == 2) start = x - w;
    if (!ft || !face[slot]) {
      cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                             slot == kSemiBold ? CAIRO_FONT_WEIGHT_BOLD
                                               : CAIRO_FONT_WEIGHT_NORMAL);
      cairo_set_font_size(cr, px);
      cairo_move_to(cr, start, baseline_y);
      cairo_show_text(cr, text.c_str());
      cairo_restore(cr);
      return;
    }
    for (const auto& run : shape(slot, text)) {
      if (run.face) {
        cairo_set_font_face(cr, run.face);
        cairo_set_font_size(cr, px);
      }
      cairo_text_extents_t ext;
      cairo_text_extents(cr, run.text.c_str(), &ext);
      cairo_move_to(cr, start, baseline_y);
      cairo_show_text(cr, run.text.c_str());
      start += ext.x_advance;
    }
    cairo_restore(cr);
  }

  // Draws text centered in `r`, shrinking to fit `max_w` if needed.
  void draw_text_fit(cairo_t* cr, int slot, double px, const std::string& text, double cx,
                     double baseline_y, double max_w, const Color& col, double alpha = 1.0) const {
    double size = px;
    double w = text_width(cr, slot, size, text);
    if (w > max_w && w > 0.0) size = std::max(7.0, size * max_w / w);
    draw_text(cr, slot, size, text, cx, baseline_y, col, 1, alpha);
  }

  // ---------- emoji ----------

  const EmojiBitmap* emoji_bitmap_for(uint32_t cp, double px) {
    if (!emoji_ft || cp == 0) return nullptr;
    int size10 = (int)std::lround(px * 10.0);
    if (size10 < 60) size10 = 60;
    uint64_t key = ((uint64_t)cp << 20) | (uint64_t)size10;
    auto it = emoji_cache.find(key);
    if (it != emoji_cache.end()) return &it->second;
    if (emoji_cache.size() > 240) emoji_cache.clear();

    FT_UInt gi = FT_Get_Char_Index(emoji_ft, cp);
    if (gi == 0) return nullptr;
    if (FT_Load_Glyph(emoji_ft, gi, FT_LOAD_COLOR | FT_LOAD_RENDER) != 0) return nullptr;
    FT_GlyphSlot slot = emoji_ft->glyph;
    const FT_Bitmap& bm = slot->bitmap;
    if (bm.width == 0 || bm.rows == 0) return nullptr;

    // Visual glyph occupies roughly 104 px inside the 136x128 strike bitmap.
    double scale = (double)size10 / 10.0 / 104.0;
    int dw = std::max(1, (int)std::lround((double)bm.width * scale));
    int dh = std::max(1, (int)std::lround((double)bm.rows * scale));

    EmojiBitmap out;
    out.w = dw;
    out.h = dh;
    out.bgra.assign((size_t)dw * (size_t)dh * 4, 0);

    if (bm.pixel_mode == FT_PIXEL_MODE_BGRA) {
      for (int y = 0; y < dh; ++y) {
        int sy0 = (int)((double)y * (double)bm.rows / (double)dh);
        int sy1 = std::max(sy0 + 1, (int)((double)(y + 1) * (double)bm.rows / (double)dh));
        if (sy1 > (int)bm.rows) sy1 = bm.rows;
        for (int x = 0; x < dw; ++x) {
          int sx0 = (int)((double)x * (double)bm.width / (double)dw);
          int sx1 = std::max(sx0 + 1, (int)((double)(x + 1) * (double)bm.width / (double)dw));
          if (sx1 > (int)bm.width) sx1 = bm.width;
          int acc[4] = {0, 0, 0, 0};
          int n = 0;
          for (int sy = sy0; sy < sy1; ++sy) {
            const unsigned char* row = bm.buffer + (long)sy * bm.pitch;
            for (int sx = sx0; sx < sx1; ++sx) {
              const unsigned char* p = row + sx * 4;
              acc[0] += p[0];
              acc[1] += p[1];
              acc[2] += p[2];
              acc[3] += p[3];
              ++n;
            }
          }
          if (n > 0) {
            unsigned char* d = &out.bgra[((size_t)y * (size_t)dw + (size_t)x) * 4];
            d[0] = (unsigned char)(acc[0] / n);
            d[1] = (unsigned char)(acc[1] / n);
            d[2] = (unsigned char)(acc[2] / n);
            d[3] = (unsigned char)(acc[3] / n);
          }
        }
      }
    } else if (bm.pixel_mode == FT_PIXEL_MODE_GRAY) {
      // Monochrome bitmap emoji font (e.g. SECEmoji): keep alpha mask only;
      // draw_emoji() tints it.
      for (int y = 0; y < dh; ++y) {
        int sy = std::min((int)bm.rows - 1, (int)((double)y * (double)bm.rows / (double)dh));
        const unsigned char* row = bm.buffer + (long)sy * bm.pitch;
        for (int x = 0; x < dw; ++x) {
          int sx = std::min((int)bm.width - 1, (int)((double)x * (double)bm.width / (double)dw));
          unsigned char a = row[sx];
          unsigned char* d = &out.bgra[((size_t)y * (size_t)dw + (size_t)x) * 4];
          d[0] = d[1] = d[2] = d[3] = a;  // premultiplied white
        }
      }
    } else {
      return nullptr;
    }

    auto inserted = emoji_cache.emplace(key, std::move(out));
    return &inserted.first->second;
  }

  bool draw_emoji_cp(cairo_t* cr, uint32_t cp, double cx, double cy, double px,
                     const Color& tint) {
    if (!emoji_ft || cp == 0) return false;
    const EmojiBitmap* bm = emoji_bitmap_for(cp, px);
    if (!bm) return false;
    cairo_surface_t* target = cairo_get_target(cr);
    if (!target || cairo_surface_get_type(target) != CAIRO_SURFACE_TYPE_IMAGE) return false;
    int sw = cairo_image_surface_get_width(target);
    int sh = cairo_image_surface_get_height(target);
    int stride = cairo_image_surface_get_stride(target);
    int x0 = (int)std::lround(cx - bm->w * 0.5);
    int y0 = (int)std::lround(cy - bm->h * 0.5);

    cairo_surface_flush(target);
    unsigned char* data = cairo_image_surface_get_data(target);
    bool mono = !emoji_is_color;
    for (int y = 0; y < bm->h; ++y) {
      int dy = y0 + y;
      if (dy < 0 || dy >= sh) continue;
      const unsigned char* src = &bm->bgra[(size_t)y * (size_t)bm->w * 4];
      unsigned char* dst = data + (long)dy * stride;
      for (int x = 0; x < bm->w; ++x) {
        int dx = x0 + x;
        if (dx < 0 || dx >= sw) continue;
        const unsigned char* s = src + (size_t)x * 4;
        int sa = s[3];
        if (sa == 0) continue;
        int sb, sg, sr;
        if (mono) {
          sb = (int)tint.b * sa;
          sg = (int)tint.g * sa;
          sr = (int)tint.r * sa;
        } else {
          sb = s[0];
          sg = s[1];
          sr = s[2];
        }
        unsigned char* d = dst + (long)dx * 4;
        int inv = 255 - sa;
        d[0] = (unsigned char)std::min(255, sb + (int)d[0] * inv / 255);
        d[1] = (unsigned char)std::min(255, sg + (int)d[1] * inv / 255);
        d[2] = (unsigned char)std::min(255, sr + (int)d[2] * inv / 255);
        d[3] = (unsigned char)std::min(255, sa + (int)d[3] * inv / 255);
      }
    }
    cairo_surface_mark_dirty(target);
    return true;
  }

  bool draw_emoji(cairo_t* cr, const std::string& utf8, double cx, double cy, double px,
                  const Color& tint) {
    if (!emoji_ft || utf8.empty()) return false;
    size_t i = 0;
    uint32_t cp = utf8_next(utf8, i);
    return draw_emoji_cp(cr, cp, cx, cy, px, tint);
  }

  // ---------- rich text (font run + colour emoji fallback) ----------

  struct RichSeg {
    bool emoji = false;
    uint32_t cp = 0;
    std::string text;
    double w = 0.0;
  };

  bool emoji_has_cp(uint32_t cp) const {
    return emoji_ft && FT_Get_Char_Index(emoji_ft, cp) != 0;
  }

  std::vector<RichSeg> rich_segments(cairo_t* cr, int slot, double px,
                                     const std::string& text) const {
    std::vector<RichSeg> segs;
    size_t i = 0;
    while (i < text.size()) {
      size_t start = i;
      uint32_t cp = utf8_next(text, i);
      bool missing = !has_glyph(slot, cp) && !fallback_has_glyph(slot, cp);
      if (missing && emoji_has_cp(cp)) {
        RichSeg s;
        s.emoji = true;
        s.cp = cp;
        s.w = px * 1.32;
        segs.push_back(s);
      } else if (!segs.empty() && !segs.back().emoji) {
        segs.back().text.append(text, start, i - start);
        segs.back().w = text_width(cr, slot, px, segs.back().text);
      } else {
        RichSeg s;
        s.text = text.substr(start, i - start);
        s.w = text_width(cr, slot, px, s.text);
        segs.push_back(s);
      }
    }
    return segs;
  }

  double rich_width(cairo_t* cr, int slot, double px, const std::string& text) const {
    double total = 0.0;
    for (const auto& s : rich_segments(cr, slot, px, text)) total += s.w;
    return total;
  }

  void draw_rich_text(cairo_t* cr, int slot, double px, const std::string& text, double x,
                      double baseline_y, const Color& col, int align = 1,
                      double alpha = 1.0) const {
    if (text.empty()) return;
    auto segs = rich_segments(cr, slot, px, text);
    double total = 0.0;
    for (const auto& s : segs) total += s.w;
    double cur = x;
    if (align == 1) cur = x - total * 0.5;
    else if (align == 2) cur = x - total;
    for (const auto& s : segs) {
      if (s.emoji) {
        double cx = cur + s.w * 0.5;
        double cy = baseline_y - px * 0.34;
        Impl* self = const_cast<Impl*>(this);
        if (!self->draw_emoji_cp(cr, s.cp, cx, cy, px * 1.12, col)) {
          draw_text(cr, slot, px, "?", cx, baseline_y, col, 1, alpha);
        }
      } else {
        draw_text(cr, slot, px, s.text, cur, baseline_y, col, 0, alpha);
      }
      cur += s.w;
    }
  }

  // ---------- icons ----------

  static void draw_chevron_left(cairo_t* cr, double cx, double cy, const Color& col,
                                double s = 1.0) {
    cairo_save(cr);
    set_color(cr, col);
    cairo_set_line_width(cr, 2.2 * s);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_move_to(cr, cx + 2.6 * s, cy - 5.0 * s);
    cairo_line_to(cr, cx - 2.8 * s, cy);
    cairo_line_to(cr, cx + 2.6 * s, cy + 5.0 * s);
    cairo_stroke(cr);
    cairo_restore(cr);
  }

  static void draw_smiley(cairo_t* cr, double cx, double cy, const Color& col) {
    cairo_save(cr);
    set_color(cr, col);
    cairo_set_line_width(cr, 1.7);
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, 6.5, 0.0, 2.0 * kPi);
    cairo_stroke(cr);
    fill_circle(cr, cx - 2.35, cy - 1.9, 1.05, col);
    fill_circle(cr, cx + 2.35, cy - 1.9, 1.05, col);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy + 0.4, 3.5, 0.18 * kPi, 0.82 * kPi);
    cairo_stroke(cr);
    cairo_restore(cr);
  }

  static void draw_mic(cairo_t* cr, double cx, double cy, const Color& col) {
    cairo_save(cr);
    set_color(cr, col);
    cairo_set_line_width(cr, 1.8);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    Rect cap{cx - 2.9, cy - 7.2, 5.8, 10.8};
    cairo_new_path(cr);
    rrect(cr, cap, 2.9);
    cairo_stroke(cr);
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy - 1.2, 5.3, 0.02 * kPi, 0.98 * kPi);
    cairo_stroke(cr);
    cairo_move_to(cr, cx, cy + 4.1);
    cairo_line_to(cr, cx, cy + 6.9);
    cairo_move_to(cr, cx - 2.9, cy + 6.9);
    cairo_line_to(cr, cx + 2.9, cy + 6.9);
    cairo_stroke(cr);
    cairo_restore(cr);
  }

  static void draw_check(cairo_t* cr, double cx, double cy, const Color& col, double s = 1.0) {
    cairo_save(cr);
    set_color(cr, col);
    cairo_set_line_width(cr, 2.4 * s);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_move_to(cr, cx - 5.2 * s, cy + 0.2 * s);
    cairo_line_to(cr, cx - 1.6 * s, cy + 3.9 * s);
    cairo_line_to(cr, cx + 5.4 * s, cy - 4.2 * s);
    cairo_stroke(cr);
    cairo_restore(cr);
  }

  static void draw_send(cairo_t* cr, double cx, double cy, const Color& col) {
    cairo_save(cr);
    set_color(cr, col);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_move_to(cr, cx - 7.4, cy + 0.4);
    cairo_line_to(cr, cx + 7.8, cy - 6.2);
    cairo_line_to(cr, cx + 3.0, cy + 6.6);
    cairo_line_to(cr, cx - 0.6, cy + 2.2);
    cairo_close_path(cr);
    cairo_fill(cr);
    cairo_restore(cr);
  }

  static void draw_arrow_right(cairo_t* cr, double cx, double cy, const Color& col) {
    cairo_save(cr);
    set_color(cr, col);
    cairo_set_line_width(cr, 2.3);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_move_to(cr, cx - 6.0, cy);
    cairo_line_to(cr, cx + 6.0, cy);
    cairo_move_to(cr, cx + 1.4, cy - 4.6);
    cairo_line_to(cr, cx + 6.0, cy);
    cairo_line_to(cr, cx + 1.4, cy + 4.6);
    cairo_stroke(cr);
    cairo_restore(cr);
  }

  void draw_action_icon(cairo_t* cr, double cx, double cy, ReturnKey rk, const Color& col) const {
    switch (rk) {
      case ReturnKey::Send:
        draw_send(cr, cx, cy, col);
        break;
      case ReturnKey::Go:
      case ReturnKey::Next:
      case ReturnKey::Search:
      case ReturnKey::Join:
      case ReturnKey::Login:
      case ReturnKey::SignIn:
        draw_arrow_right(cr, cx, cy, col);
        break;
      case ReturnKey::Done:
      case ReturnKey::Default:
      default:
        draw_check(cr, cx, cy, col);
        break;
    }
  }

  static void draw_shift_icon(cairo_t* cr, double cx, double cy, bool filled, const Color& col) {
    cairo_save(cr);
    cairo_move_to(cr, cx, cy - 8.4);
    cairo_line_to(cr, cx + 8.2, cy + 0.4);
    cairo_line_to(cr, cx + 3.6, cy + 0.4);
    cairo_line_to(cr, cx + 3.6, cy + 7.6);
    cairo_line_to(cr, cx - 3.6, cy + 7.6);
    cairo_line_to(cr, cx - 3.6, cy + 0.4);
    cairo_line_to(cr, cx - 8.2, cy + 0.4);
    cairo_close_path(cr);
    set_color(cr, col);
    if (filled) {
      cairo_fill(cr);
    } else {
      cairo_set_line_width(cr, 1.9);
      cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
      cairo_stroke(cr);
    }
    cairo_restore(cr);
  }

  static void draw_backspace_icon(cairo_t* cr, double cx, double cy, const Color& col) {
    cairo_save(cr);
    set_color(cr, col);
    cairo_set_line_width(cr, 1.9);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(cr, cx - 9.4, cy);
    cairo_line_to(cr, cx - 4.2, cy - 6.2);
    cairo_line_to(cr, cx + 6.2, cy - 6.2);
    cairo_curve_to(cr, cx + 8.6, cy - 6.2, cx + 9.6, cy - 5.2, cx + 9.6, cy - 3.0);
    cairo_line_to(cr, cx + 9.6, cy + 3.0);
    cairo_curve_to(cr, cx + 9.6, cy + 5.2, cx + 8.6, cy + 6.2, cx + 6.2, cy + 6.2);
    cairo_line_to(cr, cx - 4.2, cy + 6.2);
    cairo_close_path(cr);
    cairo_stroke(cr);
    cairo_set_line_width(cr, 1.7);
    cairo_move_to(cr, cx - 1.2, cy - 2.4);
    cairo_line_to(cr, cx + 3.4, cy + 2.4);
    cairo_move_to(cr, cx + 3.4, cy - 2.4);
    cairo_line_to(cr, cx - 1.2, cy + 2.4);
    cairo_stroke(cr);
    cairo_restore(cr);
  }

  // ---------- page pieces ----------

  void draw_handle(cairo_t* cr, const Theme& th) {
    Rect pill{161.0, 14.0, 38.0, 5.0};
    fill_rrect(cr, pill, 2.5, th.text, th.id == ThemeId::Light ? 0.55 : 0.85);
  }

  void draw_preview(cairo_t* cr, const KeyboardController& kb, const Theme& th) {
    std::string text = kb.preview_text();
    if (text.empty()) return;
    cairo_save(cr);
    double size = 19.0;
    double w = rich_width(cr, kMedium, size, text);
    if (w > 204.0) size = std::max(9.0, size * 204.0 / w);
    draw_rich_text(cr, kMedium, size, text, kScreenCx, kPreviewBaseline, th.preview, 1);
    cairo_restore(cr);
  }

  void draw_suggestions(cairo_t* cr, const KeyboardController& kb, const Theme& th) {
    const auto& sug = kb.suggestions();
    for (int i = 0; i < (int)sug.size(); ++i) {
      Rect r = kb.suggestion_rect(i);
      bool first = i == 0;
      fill_rrect(cr, r, 11.0, first ? th.suggestion_hi_bg : th.suggestion_bg);
      if (first) {
        stroke_rrect(cr, inflate(r, -0.7, -0.7), 11.0, th.accent, 1.4, 0.8);
      }
      draw_text_fit(cr, first ? kSemiBold : kMedium, 15.0, sug[i], r.cx(), r.cy() + 5.2,
                    r.w - 10.0, first ? th.accent : th.suggestion_text);
    }
  }

  void draw_toolbar_key(cairo_t* cr, const Key& k, bool pressed, const KeyboardController& kb,
                        const Theme& th) {
    const Rect& r = k.rect;
    if (k.kind == KeyKind::ToolbarAction) {
      fill_rrect(cr, r, r.h * 0.5, th.accent, pressed ? 0.82 : 1.0);
      cairo_save(cr);
      cairo_translate(cr, r.cx(), r.cy());
      cairo_scale(cr, 1.35, 1.35);
      draw_action_icon(cr, 0.0, 0.0, kb.return_key(), th.on_accent);
      cairo_restore(cr);
      return;
    }
    Color bg = pressed ? th.key_pressed : th.chip;
    Color fg = pressed ? th.key_pressed_text : th.chip_icon;
    fill_rrect(cr, r, r.h * 0.5, bg);
    switch (k.kind) {
      case KeyKind::ToolbarBack:
        draw_chevron_left(cr, r.cx(), r.cy(), fg, 1.3);
        break;
      case KeyKind::ToolbarEmoji:
        cairo_save(cr);
        cairo_translate(cr, r.cx(), r.cy());
        cairo_scale(cr, 1.28, 1.28);
        draw_smiley(cr, 0.0, 0.0, fg);
        cairo_restore(cr);
        break;
      case KeyKind::ToolbarMic:
        cairo_save(cr);
        cairo_translate(cr, r.cx(), r.cy());
        cairo_scale(cr, 1.28, 1.28);
        draw_mic(cr, 0.0, 0.0, fg);
        cairo_restore(cr);
        break;
      case KeyKind::ToolbarSymbols:
        draw_text(cr, kSemiBold, 13.5, k.label, r.cx(), r.cy() + 4.8, fg, 1);
        break;
      default:
        break;
    }
  }

  void draw_letter_key(cairo_t* cr, const Key& k, bool pressed, const Theme& th) {
    if (pressed) fill_rrect(cr, k.rect, 14.0, th.key_pressed);
    double px = 26.0;
    if (utf8_length(k.label) > 1) px = 18.5;
    draw_text(cr, kSemiBold, px, k.label, k.rect.cx(), k.rect.cy() + 9.2,
              pressed ? th.key_pressed_text : th.text, 1);
  }

  void draw_symbol_key(cairo_t* cr, const Key& k, bool pressed, const Theme& th) {
    if (pressed) fill_rrect(cr, k.rect, 14.0, th.key_pressed);
    double px = 22.0;
    if (utf8_length(k.label) > 1) px = 17.0;
    draw_text(cr, kSemiBold, px, k.label, k.rect.cx(), k.rect.cy() + 7.8,
              pressed ? th.key_pressed_text : th.text, 1);
  }

  void draw_space_key(cairo_t* cr, const Key& k, bool pressed, const KeyboardController& kb,
                      const Theme& th) {
    fill_rrect(cr, k.rect, k.rect.h * 0.5, pressed ? th.key_pressed : th.space_bg);
    Color fg = pressed ? th.key_pressed_text : th.space_text;
    draw_text(cr, kMedium, 15.0, language_code(kb.language()), k.rect.cx(), k.rect.cy() + 5.2, fg,
              1);
  }

  void draw_shift_key(cairo_t* cr, const Key& k, bool pressed, const KeyboardController& kb,
                      const Theme& th) {
    if (pressed) fill_rrect(cr, k.rect, 15.0, th.key_pressed);
    bool up = kb.shift_effective();
    Color col = up ? (kb.caps_lock() ? th.accent : th.text) : th.text;
    if (pressed) col = th.key_pressed_text;
    cairo_save(cr);
    cairo_translate(cr, k.rect.cx(), k.rect.cy());
    cairo_scale(cr, 1.45, 1.45);
    draw_shift_icon(cr, 0.0, 0.0, up, col);
    cairo_restore(cr);
  }

  void draw_backspace_key(cairo_t* cr, const Key& k, bool pressed, const Theme& th) {
    if (pressed) fill_rrect(cr, k.rect, 15.0, th.key_pressed);
    cairo_save(cr);
    cairo_translate(cr, k.rect.cx(), k.rect.cy());
    cairo_scale(cr, 1.45, 1.45);
    draw_backspace_icon(cr, 0.0, 0.0, pressed ? th.key_pressed_text : th.text);
    cairo_restore(cr);
  }

  void draw_chip_key(cairo_t* cr, const Key& k, bool pressed, const Theme& th, double px) {
    fill_rrect(cr, k.rect, k.rect.h * 0.5, pressed ? th.key_pressed : th.chip);
    draw_text(cr, kSemiBold, px, k.label, k.rect.cx(), k.rect.cy() + px * 0.35,
              pressed ? th.key_pressed_text : th.chip_icon, 1);
  }

  void draw_emoji_category(cairo_t* cr, const Key& k, bool pressed, const KeyboardController& kb,
                           const Theme& th) {
    bool selected = k.index == kb.emoji_category();
    Rect r = k.rect;
    fill_rrect(cr, r, 11.0, pressed ? th.key_pressed : (selected ? th.suggestion_hi_bg : th.chip));
    if (selected) stroke_rrect(cr, inflate(r, -0.6, -0.6), 11.0, th.accent, 1.4, 0.85);
    if (!draw_emoji(cr, k.label, r.cx(), r.cy(), 21.5, selected ? th.accent : th.chip_icon)) {
      draw_text(cr, kRegular, 13.0, "?", r.cx(), r.cy() + 4.4, th.chip_icon, 1);
    }
  }

  void draw_emoji_item(cairo_t* cr, const Key& k, bool pressed, const Theme& th) {
    if (pressed) fill_rrect(cr, k.rect, 14.0, th.key_pressed);
    double px = pressed ? 36.0 : 33.0;
    if (!draw_emoji(cr, k.action, k.rect.cx(), k.rect.cy(), px, th.text)) {
      fill_rrect(cr, inflate(k.rect, -10.0, -10.0), 6.0, th.chip);
    }
  }

  void draw_pin_key(cairo_t* cr, const Key& k, bool pressed, const Theme& th) {
    if (k.kind == KeyKind::PinDigit) {
      fill_rrect(cr, k.rect, 17.0, pressed ? th.pin_key_pressed : th.pin_key);
      draw_text(cr, kMedium, 30.0, k.label, k.rect.cx(), k.rect.cy() + 10.5, th.pin_text, 1);
    } else if (k.kind == KeyKind::PinBackspace) {
      if (pressed) fill_rrect(cr, k.rect, 17.0, th.pin_key_pressed);
      cairo_save(cr);
      cairo_translate(cr, k.rect.cx(), k.rect.cy());
      cairo_scale(cr, 1.45, 1.45);
      draw_backspace_icon(cr, 0.0, 0.0, th.pin_text);
      cairo_restore(cr);
    } else if (k.kind == KeyKind::PinDone) {
      fill_rrect(cr, k.rect, 17.0, th.accent, pressed ? 0.82 : 1.0);
      draw_check(cr, k.rect.cx(), k.rect.cy(), th.on_accent, 1.5);
    }
  }

  void draw_key(cairo_t* cr, const Key& k, bool pressed, const KeyboardController& kb,
                const Theme& th) {
    switch (k.kind) {
      case KeyKind::ToolbarBack:
      case KeyKind::ToolbarEmoji:
      case KeyKind::ToolbarSymbols:
      case KeyKind::ToolbarMic:
      case KeyKind::ToolbarAction:
        draw_toolbar_key(cr, k, pressed, kb, th);
        break;
      case KeyKind::Letter:
        draw_letter_key(cr, k, pressed, th);
        break;
      case KeyKind::Symbol:
        draw_symbol_key(cr, k, pressed, th);
        break;
      case KeyKind::Space:
        draw_space_key(cr, k, pressed, kb, th);
        break;
      case KeyKind::Shift:
        draw_shift_key(cr, k, pressed, kb, th);
        break;
      case KeyKind::Backspace:
        draw_backspace_key(cr, k, pressed, th);
        break;
      case KeyKind::SymbolsMore:
      case KeyKind::SymbolsBack:
      case KeyKind::EmojiABC:
        draw_chip_key(cr, k, pressed, th, 13.5);
        break;
      case KeyKind::EmojiCategory:
        draw_emoji_category(cr, k, pressed, kb, th);
        break;
      case KeyKind::EmojiItem:
        draw_emoji_item(cr, k, pressed, th);
        break;
      case KeyKind::PinDigit:
      case KeyKind::PinBackspace:
      case KeyKind::PinDone:
        draw_pin_key(cr, k, pressed, th);
        break;
    }
  }

  void draw_glide_trail(cairo_t* cr, const KeyboardController& kb, const Theme& th) {
    const auto& pts = kb.glide_path();
    if (pts.size() < 2) return;
    cairo_save(cr);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    // Soft outer glow then the crisp trail.
    for (int pass = 0; pass < 2; ++pass) {
      cairo_new_path(cr);
      cairo_move_to(cr, pts[0].x, pts[0].y);
      for (size_t i = 1; i < pts.size(); ++i) {
        if (i + 1 < pts.size()) {
          double mx = (pts[i].x + pts[i + 1].x) * 0.5;
          double my = (pts[i].y + pts[i + 1].y) * 0.5;
          cairo_curve_to(cr, pts[i].x, pts[i].y, pts[i].x, pts[i].y, mx, my);
        } else {
          cairo_line_to(cr, pts[i].x, pts[i].y);
        }
      }
      if (pass == 0) {
        set_color(cr, th.trail, 0.22);
        cairo_set_line_width(cr, 11.0);
      } else {
        set_color(cr, th.trail, 0.82);
        cairo_set_line_width(cr, 5.0);
      }
      cairo_stroke(cr);
    }
    fill_circle(cr, pts.back().x, pts.back().y, 5.2, th.trail, 0.9);
    cairo_restore(cr);
  }

  void draw_popup(cairo_t* cr, const KeyboardController& kb, const Theme& th) {
    PopupView p = kb.popup();
    if (!p.visible) return;
    cairo_save(cr);
    if (p.alt_mode && p.options.size() > 1) {
      int n = (int)p.options.size();
      Rect pr = overlay_ui::alt_popup_rect(p.anchor, n);
      fill_rrect(cr, Rect{pr.x + 1.0, pr.y + 3.0, pr.w, pr.h}, 15.0, rgb(0, 0, 0), 0.28);
      fill_rrect(cr, pr, 15.0, th.popup_bg);
      stroke_rrect(cr, inflate(pr, -0.5, -0.5), 15.0, th.popup_text, 1.0, 0.12);
      double sel_cx = overlay_ui::alt_option_center_x(pr, p.selected);
      Rect sel{sel_cx - 13.5, pr.y + 4.0, 27.0, pr.h - 8.0};
      fill_rrect(cr, sel, 10.0, th.accent, 0.26);
      for (int i = 0; i < n; ++i) {
        double cx = overlay_ui::alt_option_center_x(pr, i);
        Color col = (i == p.selected) ? th.accent : th.popup_text;
        draw_text(cr, kSemiBold, 20.5, p.options[i], cx, pr.cy() + 7.2, col, 1);
      }
    } else {
      Rect pr = popup_rect_for(p.anchor);
      fill_rrect(cr, Rect{pr.x + 1.0, pr.y + 3.0, pr.w, pr.h}, 15.0, rgb(0, 0, 0), 0.28);
      fill_rrect(cr, pr, 15.0, th.popup_bg);
      double px = utf8_length(p.label) > 1 ? 17.0 : 25.0;
      draw_text(cr, kSemiBold, px, p.label, pr.cx(), pr.cy() + 8.8, th.popup_text, 1);
    }
    cairo_restore(cr);
  }

  void draw_toast(cairo_t* cr, const KeyboardController& kb, const Theme& th, double now_ms) {
    std::string msg = kb.toast(now_ms);
    if (msg.empty()) return;
    double alpha = std::min(1.0, kb.toast_remaining(now_ms) / 220.0);
    Rect r{60.0, 54.0, 240.0, 34.0};
    fill_rrect(cr, r, 17.0, th.sheet_bg, 0.94 * alpha);
    stroke_rrect(cr, inflate(r, -0.5, -0.5), 17.0, th.sheet_text, 1.0, 0.16 * alpha);
    draw_text_fit(cr, kMedium, 12.5, msg, r.cx(), r.cy() + 4.5, r.w - 22.0, th.sheet_text, alpha);
  }

  void draw_language_overlay(cairo_t* cr, const KeyboardController& kb, const Theme& th) {
    fill_rrect(cr, Rect{0, 0, 360, 360}, 0.0, th.scrim);
    Rect sheet = overlay_ui::language_sheet();
    fill_rrect(cr, Rect{sheet.x + 1.0, sheet.y + 4.0, sheet.w, sheet.h}, 22.0, rgb(0, 0, 0), 0.3);
    fill_rrect(cr, sheet, 22.0, th.sheet_bg);
    stroke_rrect(cr, inflate(sheet, -0.5, -0.5), 22.0, th.divider, 1.0, 0.9);
    draw_text(cr, kSemiBold, 15.5, "Language", kScreenCx, 131.0, th.sheet_text, 1);
    for (int i = 0; i < overlay_ui::language_option_count(); ++i) {
      Rect r = overlay_ui::language_option(i);
      bool active = (i == 1) ? kb.language() == Language::Spanish
                             : kb.language() == Language::English;
      fill_rrect(cr, r, 15.0, active ? th.accent : th.sheet_item);
      Color fg = active ? th.on_accent : th.sheet_text;
      draw_text(cr, kMedium, 15.0, language_name(i == 1 ? Language::Spanish : Language::English),
                r.cx() - (active ? 9.0 : 0.0), r.cy() + 5.3, fg, 1);
      if (active) draw_check(cr, r.right() - 24.0, r.cy(), fg, 0.9);
    }
  }

  void draw_settings_overlay(cairo_t* cr, const KeyboardController& kb, const Theme& th) {
    fill_rrect(cr, Rect{0, 0, 360, 360}, 0.0, th.scrim);
    Rect sheet = overlay_ui::settings_sheet();
    fill_rrect(cr, Rect{sheet.x + 1.0, sheet.y + 4.0, sheet.w, sheet.h}, 22.0, rgb(0, 0, 0), 0.3);
    fill_rrect(cr, sheet, 22.0, th.sheet_bg);
    stroke_rrect(cr, inflate(sheet, -0.5, -0.5), 22.0, th.divider, 1.0, 0.9);
    draw_text(cr, kSemiBold, 16.0, "Wristboard", kScreenCx, 77.0, th.sheet_text, 1);

    draw_text(cr, kMedium, 10.5, "THEME", 74.0, 93.0, th.text_muted, 0);
    const char* theme_labels[3] = {"Dark", "Light", "AMOLED"};
    ThemeId ids[3] = {ThemeId::Dark, ThemeId::Light, ThemeId::Amoled};
    for (int i = 0; i < 3; ++i) {
      Rect r = overlay_ui::settings_theme_chip(i);
      bool active = kb.theme_id() == ids[i];
      fill_rrect(cr, r, 13.0, active ? th.accent : th.sheet_item);
      draw_text(cr, kMedium, 11.5, theme_labels[i], r.cx(), r.cy() + 4.1,
                active ? th.on_accent : th.sheet_text, 1);
    }

    const KeyboardSettings& s = kb.settings();
    bool values[overlay_ui::kToggleCount] = {s.haptics, s.key_preview, s.suggestions,
                                             s.autocorrect, s.glide};
    for (int i = 0; i < overlay_ui::kToggleCount; ++i) {
      Rect row = overlay_ui::settings_toggle_row(i);
      fill_rrect(cr, row, 9.0, th.sheet_item);
      draw_text(cr, kMedium, 12.5, overlay_ui::kToggleLabels[i], row.x + 12.0, row.cy() + 4.4,
                th.sheet_text, 0);
      Rect sw = overlay_ui::settings_switch(i);
      bool on = values[i];
      fill_rrect(cr, sw, sw.h * 0.5, on ? th.ok : th.chip);
      double knob_x = on ? sw.right() - 8.0 : sw.x + 8.0;
      fill_circle(cr, knob_x, sw.cy(), 6.0, on ? th.on_accent : th.text_muted);
    }

    Rect done = overlay_ui::settings_done();
    fill_rrect(cr, done, done.h * 0.5, th.accent);
    draw_text(cr, kSemiBold, 12.5, "Done", done.cx(), done.cy() + 4.4, th.on_accent, 1);
  }

  void render_page(cairo_t* cr, const KeyboardController& kb, const Theme& th) {
    Page page = kb.page();
    if (page == Page::Pin) {
      draw_text(cr, kSemiBold, 21.0, "PIN", kScreenCx, 57.0, th.text, 1);
    }

    if (page == Page::Letters && kb.suggestions_visible()) draw_suggestions(cr, kb, th);

    int pressed = kb.pressed_key_id();
    for (const Key& k : kb.keys()) draw_key(cr, k, k.id == pressed, kb, th);

    if (page == Page::Letters || page == Page::Symbols || page == Page::SymbolsMore) {
      draw_glide_trail(cr, kb, th);
      draw_popup(cr, kb, th);
    }
  }

  void render(cairo_t* cr, const KeyboardController& kb, double now_ms) {
    const Theme& th = kb.active_theme();
    cairo_save(cr);
    cairo_set_antialias(cr, CAIRO_ANTIALIAS_DEFAULT);
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgb(cr, th.bg.r, th.bg.g, th.bg.b);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    if (font_options) cairo_set_font_options(cr, font_options);

    draw_handle(cr, th);
    if (kb.page() != Page::Pin) draw_preview(cr, kb, th);
    render_page(cr, kb, th);
    draw_toast(cr, kb, th, now_ms);

    if (kb.overlay() == Overlay::Language) {
      draw_language_overlay(cr, kb, th);
    } else if (kb.overlay() == Overlay::Settings) {
      draw_settings_overlay(cr, kb, th);
    }
    cairo_restore(cr);
  }
};

Renderer::Renderer() : impl_(new Impl()) {}

Renderer::~Renderer() {
  if (!impl_) return;
  for (int i = 0; i < kSlotCount; ++i) {
    if (impl_->face[i]) cairo_font_face_destroy(impl_->face[i]);
    if (impl_->fallback_face[i]) cairo_font_face_destroy(impl_->fallback_face[i]);
    if (impl_->primary_ft[i]) FT_Done_Face(impl_->primary_ft[i]);
    if (impl_->fallback_ft[i]) FT_Done_Face(impl_->fallback_ft[i]);
  }
  if (impl_->emoji_ft) FT_Done_Face(impl_->emoji_ft);
  if (impl_->font_options) cairo_font_options_destroy(impl_->font_options);
  if (impl_->ft) FT_Done_FreeType(impl_->ft);
}

bool Renderer::load_fonts(const std::string& font_dir, const std::string& emoji_font_path) {
  Impl& im = *impl_;
  if (!im.ft && FT_Init_FreeType(&im.ft) != 0) return false;

  im.font_options = cairo_font_options_create();
  cairo_font_options_set_antialias(im.font_options, CAIRO_ANTIALIAS_GRAY);
  cairo_font_options_set_hint_style(im.font_options, CAIRO_HINT_STYLE_SLIGHT);
  cairo_font_options_set_hint_metrics(im.font_options, CAIRO_HINT_METRICS_ON);

  const char* primary_files[kSlotCount] = {"Poppins-SemiBold.ttf", "Poppins-Medium.ttf",
                                           "Poppins-Regular.ttf"};
  const char* fallback_files[kSlotCount] = {"NotoSans-Bold.ttf", "NotoSans-Regular.ttf",
                                            "NotoSans-Regular.ttf"};

  for (int i = 0; i < kSlotCount; ++i) {
    std::string p = font_dir + "/" + primary_files[i];
    if (FT_New_Face(im.ft, p.c_str(), 0, &im.primary_ft[i]) == 0) {
      im.face[i] = cairo_ft_font_face_create_for_ft_face(im.primary_ft[i], 0);
    } else {
      im.primary_ft[i] = nullptr;
    }
    std::string fb = font_dir + "/" + fallback_files[i];
    if (FT_New_Face(im.ft, fb.c_str(), 0, &im.fallback_ft[i]) == 0) {
      im.fallback_face[i] = cairo_ft_font_face_create_for_ft_face(im.fallback_ft[i], 0);
    } else {
      im.fallback_ft[i] = nullptr;
    }
  }

  if (im.emoji_ft) {
    FT_Done_Face(im.emoji_ft);
    im.emoji_ft = nullptr;
  }
  if (!emoji_font_path.empty() && FT_New_Face(im.ft, emoji_font_path.c_str(), 0, &im.emoji_ft) == 0) {
    // Emoji fonts ship as fixed-size color bitmap strikes; select the strike
    // explicitly (FT_Set_Pixel_Sizes fails on bitmap-only faces).
    if (FT_Select_Size(im.emoji_ft, 0) != 0) {
      FT_Done_Face(im.emoji_ft);
      im.emoji_ft = nullptr;
    }
  } else {
    im.emoji_ft = nullptr;
  }
  im.emoji_cache.clear();
  im.emoji_is_color = false;
  if (im.emoji_ft) {
    // Probe one glyph to see whether the strike is color (BGRA) or gray.
    FT_UInt gi = FT_Get_Char_Index(im.emoji_ft, 0x1F600);
    if (gi != 0 && FT_Load_Glyph(im.emoji_ft, gi, FT_LOAD_COLOR | FT_LOAD_RENDER) == 0) {
      im.emoji_is_color = im.emoji_ft->glyph->bitmap.pixel_mode == FT_PIXEL_MODE_BGRA;
    }
    if (!im.emoji_is_color) im.emoji_cache.clear();
  }
  return im.ft != nullptr && im.face[kSemiBold] != nullptr;
}

bool Renderer::fonts_loaded() const { return impl_->ft != nullptr && impl_->face[0] != nullptr; }

bool Renderer::emoji_loaded() const { return impl_->emoji_ft != nullptr; }

void Renderer::render(::_cairo* cr, const KeyboardController& kb, double now_ms) {
  impl_->render(cr, kb, now_ms);
}

}  // namespace wristboard
