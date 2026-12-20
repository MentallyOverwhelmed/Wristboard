// Wristboard visual themes: Material You dark (default), AMOLED and light.
#pragma once

#include "wristboard/types.h"

namespace wristboard {

struct Theme {
  ThemeId id;
  Color bg;
  Color text;            // key letters, primary text
  Color text_muted;      // secondary text, dividers labels
  Color preview;         // preview line text
  Color accent;          // blue action button + highlights
  Color on_accent;       // icon color on accent
  Color chip;            // toolbar chip background
  Color chip_icon;       // toolbar chip icon color
  Color key_pressed;     // pressed key background
  Color key_pressed_text;
  Color popup_bg;        // key preview bubble background
  Color popup_text;
  Color space_bg;
  Color space_text;
  Color suggestion_bg;   // suggestion card background
  Color suggestion_text;
  Color suggestion_hi_bg;
  Color trail;           // glide trail color
  Color pin_key;         // PIN keypad key background
  Color pin_key_pressed;
  Color pin_text;
  Color divider;
  Color scrim;           // overlay scrim
  Color sheet_bg;        // settings sheet background
  Color sheet_item;
  Color sheet_text;
  Color ok;              // active toggle
};

const Theme& theme(ThemeId id);

}  // namespace wristboard
