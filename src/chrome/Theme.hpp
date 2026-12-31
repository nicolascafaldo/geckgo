#pragma once

#include <cstdint>

namespace geckgo {

struct Color4f {
  float r = 0.0f;
  float g = 0.0f;
  float b = 0.0f;
  float a = 1.0f;
};

struct ThemePalette {
  Color4f canvas;
  Color4f surface;
  Color4f surface_alt;
  Color4f surface_hover;
  Color4f input_bg;
  Color4f border;
  Color4f text;
  Color4f muted;
  Color4f accent;
  Color4f accent_soft;
  Color4f green;
  Color4f green_soft;
  Color4f warn;
  Color4f warn_soft;
  Color4f deny;
  Color4f deny_soft;
  bool is_dark = true;
};

// Matches nicolascafaldo's iceberg-nm / waytzar / NexShell Obsidian Dark palette
inline constexpr ThemePalette kObsidianDark = {
    .canvas        = {0.067f, 0.075f, 0.094f, 1.0f},  // #111318
    .surface       = {0.102f, 0.118f, 0.157f, 1.0f},  // #1A1E28
    .surface_alt   = {0.082f, 0.094f, 0.125f, 1.0f},  // #151820
    .surface_hover = {0.137f, 0.161f, 0.216f, 1.0f},  // #232937
    .input_bg      = {0.055f, 0.063f, 0.082f, 1.0f},  // #0E1015
    .border        = {0.149f, 0.169f, 0.212f, 1.0f},  // #262B36
    .text          = {0.933f, 0.941f, 0.957f, 1.0f},  // #EEF0F4
    .muted         = {0.557f, 0.592f, 0.651f, 1.0f},  // #8E97A6
    .accent        = {0.208f, 0.518f, 0.894f, 1.0f},  // #3584E4
    .accent_soft   = {0.208f, 0.518f, 0.894f, 0.18f},
    .green         = {0.290f, 0.871f, 0.502f, 1.0f},  // #4ADE80
    .green_soft    = {0.290f, 0.871f, 0.502f, 0.14f},
    .warn          = {0.984f, 0.749f, 0.141f, 1.0f},  // #FBBF24
    .warn_soft     = {0.984f, 0.749f, 0.141f, 0.14f},
    .deny          = {0.973f, 0.443f, 0.443f, 1.0f},  // #F87171
    .deny_soft     = {0.973f, 0.443f, 0.443f, 0.15f},
    .is_dark       = true,
};

// Matches nicolascafaldo's iceberg-nm / waytzar / NexShell Alabaster Light palette
inline constexpr ThemePalette kAlabasterLight = {
    .canvas        = {0.961f, 0.965f, 0.973f, 1.0f},  // #F5F6F8
    .surface       = {1.000f, 1.000f, 1.000f, 1.0f},  // #FFFFFF
    .surface_alt   = {0.941f, 0.949f, 0.965f, 1.0f},  // #F0F2F6
    .surface_hover = {0.910f, 0.922f, 0.945f, 1.0f},  // #E8EBF1
    .input_bg      = {0.969f, 0.973f, 0.980f, 1.0f},  // #F7F8FA
    .border        = {0.886f, 0.898f, 0.925f, 1.0f},  // #E2E5EC
    .text          = {0.078f, 0.090f, 0.122f, 1.0f},  // #14171F
    .muted         = {0.380f, 0.412f, 0.467f, 1.0f},  // #616977
    .accent        = {0.208f, 0.518f, 0.894f, 1.0f},  // #3584E4
    .accent_soft   = {0.208f, 0.518f, 0.894f, 0.12f},
    .green         = {0.086f, 0.639f, 0.290f, 1.0f},  // #16A34A
    .green_soft    = {0.086f, 0.639f, 0.290f, 0.12f},
    .warn          = {0.706f, 0.325f, 0.035f, 1.0f},  // #B45309
    .warn_soft     = {0.851f, 0.467f, 0.024f, 0.12f},
    .deny          = {0.725f, 0.110f, 0.110f, 1.0f},  // #B91C1C
    .deny_soft     = {0.863f, 0.149f, 0.149f, 0.12f},
    .is_dark       = false,
};

}  // namespace geckgo
