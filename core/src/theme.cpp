#include "wristboard/theme.h"

namespace wristboard {

namespace {

// Material You dark — GBoard's default dark palette.
const Theme kDark = {
    ThemeId::Dark,
    /*bg*/ hex_rgb(0x0F1218),
    /*text*/ hex_rgb(0xE8EBF0),
    /*text_muted*/ hex_rgb(0x9AA3B2),
    /*preview*/ hex_rgb(0xA8C7FA),
    /*accent*/ hex_rgb(0xA8C7FA),
    /*on_accent*/ hex_rgb(0x0A2A5E),
    /*chip*/ hex_rgb(0x232A36),
    /*chip_icon*/ hex_rgb(0xD3E3FD),
    /*key_pressed*/ hex_rgb(0x2B3342),
    /*key_pressed_text*/ hex_rgb(0xFFFFFF),
    /*popup_bg*/ hex_rgb(0x3B4456),
    /*popup_text*/ hex_rgb(0xFFFFFF),
    /*space_bg*/ hex_rgb(0x222833),
    /*space_text*/ hex_rgb(0xC9D1DD),
    /*suggestion_bg*/ hex_rgb(0x1C222D),
    /*suggestion_text*/ hex_rgb(0xDCE4EF),
    /*suggestion_hi_bg*/ hex_rgb(0x2A3B57),
    /*trail*/ hex_rgb(0xA8C7FA),
    /*pin_key*/ hex_rgb(0x252932),
    /*pin_key_pressed*/ hex_rgb(0x8D939D),
    /*pin_text*/ hex_rgb(0xF2F4F7),
    /*divider*/ hex_rgb(0x2A3140),
    /*scrim*/ rgb(0, 0, 0, 0.62),
    /*sheet_bg*/ hex_rgb(0x181D27),
    /*sheet_item*/ hex_rgb(0x242B38),
    /*sheet_text*/ hex_rgb(0xE8EBF0),
    /*ok*/ hex_rgb(0xA8C7FA),
};

// Pure-black AMOLED palette, matching the GBoard Wear AMOLED look.
const Theme kAmoled = {
    ThemeId::Amoled,
    /*bg*/ hex_rgb(0x000000),
    /*text*/ hex_rgb(0xF2F3F5),
    /*text_muted*/ hex_rgb(0x9AA0A6),
    /*preview*/ hex_rgb(0xE6E9EE),
    /*accent*/ hex_rgb(0x9DBBFF),
    /*on_accent*/ hex_rgb(0x10254C),
    /*chip*/ hex_rgb(0x202226),
    /*chip_icon*/ hex_rgb(0xE6E9EE),
    /*key_pressed*/ hex_rgb(0x26292F),
    /*key_pressed_text*/ hex_rgb(0xFFFFFF),
    /*popup_bg*/ hex_rgb(0x353941),
    /*popup_text*/ hex_rgb(0xFFFFFF),
    /*space_bg*/ hex_rgb(0x1C1E22),
    /*space_text*/ hex_rgb(0xE6E9EE),
    /*suggestion_bg*/ hex_rgb(0x16181C),
    /*suggestion_text*/ hex_rgb(0xE6E9EE),
    /*suggestion_hi_bg*/ hex_rgb(0x24344F),
    /*trail*/ hex_rgb(0x9DBBFF),
    /*pin_key*/ hex_rgb(0x27292E),
    /*pin_key_pressed*/ hex_rgb(0x8C9199),
    /*pin_text*/ hex_rgb(0xFFFFFF),
    /*divider*/ hex_rgb(0x22252B),
    /*scrim*/ rgb(0, 0, 0, 0.66),
    /*sheet_bg*/ hex_rgb(0x111317),
    /*sheet_item*/ hex_rgb(0x22252B),
    /*sheet_text*/ hex_rgb(0xF2F3F5),
    /*ok*/ hex_rgb(0x9DBBFF),
};

// Light theme.
const Theme kLight = {
    ThemeId::Light,
    /*bg*/ hex_rgb(0xF6F8FC),
    /*text*/ hex_rgb(0x1F2430),
    /*text_muted*/ hex_rgb(0x5D6673),
    /*preview*/ hex_rgb(0x0B57D0),
    /*accent*/ hex_rgb(0x0B57D0),
    /*on_accent*/ hex_rgb(0xFFFFFF),
    /*chip*/ hex_rgb(0xE6ECF4),
    /*chip_icon*/ hex_rgb(0x1F2430),
    /*key_pressed*/ hex_rgb(0xD7E0EC),
    /*key_pressed_text*/ hex_rgb(0x0B1220),
    /*popup_bg*/ hex_rgb(0xFFFFFF),
    /*popup_text*/ hex_rgb(0x1F2430),
    /*space_bg*/ hex_rgb(0xE1E8F1),
    /*space_text*/ hex_rgb(0x39424F),
    /*suggestion_bg*/ hex_rgb(0xE9EFF7),
    /*suggestion_text*/ hex_rgb(0x1F2430),
    /*suggestion_hi_bg*/ hex_rgb(0xCFE0FA),
    /*trail*/ hex_rgb(0x0B57D0),
    /*pin_key*/ hex_rgb(0xE8EDF4),
    /*pin_key_pressed*/ hex_rgb(0xB5C1D1),
    /*pin_text*/ hex_rgb(0x1F2430),
    /*divider*/ hex_rgb(0xD5DEEA),
    /*scrim*/ rgb(0, 0, 0, 0.35),
    /*sheet_bg*/ hex_rgb(0xFFFFFF),
    /*sheet_item*/ hex_rgb(0xEDF2F9),
    /*sheet_text*/ hex_rgb(0x1F2430),
    /*ok*/ hex_rgb(0x0B57D0),
};

}  // namespace

const Theme& theme(ThemeId id) {
  switch (id) {
    case ThemeId::Light: return kLight;
    case ThemeId::Amoled: return kAmoled;
    default: return kDark;
  }
}

}  // namespace wristboard
