#include "settings.h"

// ============================================================
// Label tables (shared with menu.c via extern in settings.h)
// ============================================================
const DiceType DIE_TYPE_SEQUENCE[NUM_DIE_TYPES] = {
  DICE_TYPE_D4,
  DICE_TYPE_D6,
  DICE_TYPE_D10,
  DICE_TYPE_D20,
};

const char *DIE_TYPE_LABELS[NUM_DIE_TYPES] = {
  "d4", "d6", "d10", "d20",
};

const char *BG_COLOR_LABELS[NUM_BG_COLORS] = {
  "Green", "Blue", "Red", "Dark", "Yellow", "Orange",
};

const char *DIE_COLOR_LABELS[NUM_DIE_COLORS] = {
  "White", "Yellow", "Blue", "Red", "Green", "Dark",
};

const char *DICE_COUNT_LABELS[MAX_DICE_COUNT] = {
  "1", "2", "3", "4", "5", "6",
};

// ============================================================
// Shared settings instance
// ============================================================
AppSettings g_settings;

// ============================================================
// settings_init — apply defaults
// ============================================================
void settings_init(void) {
  g_settings.die_type_idx  = 1;          // d6
  g_settings.dice_count    = 0;          // 1 die
  g_settings.shake_to_roll = false;
  g_settings.bg_color      = BG_GREEN;
  g_settings.die_color     = DIE_WHITE;
}

// ============================================================
// settings_get_bg_color — map BgColorOption to GColor
// ============================================================
GColor settings_get_bg_color(void) {
  switch (g_settings.bg_color) {
    case BG_GREEN:  return GColorMayGreen;
    case BG_BLUE:   return GColorOxfordBlue;
    case BG_RED:    return GColorDarkCandyAppleRed;
    case BG_DARK:   return GColorBlack;
    case BG_YELLOW: return GColorYellow;
    case BG_ORANGE: return GColorOrange;
    default:        return GColorMayGreen;
  }
}

// ============================================================
// settings_get_die_colors — map DieColorOption to DieColors
// Dark faces get white dots/border; light faces get black.
// ============================================================
DieColors settings_get_die_colors(void) {
  switch (g_settings.die_color) {
    case DIE_WHITE:  return (DieColors){ GColorWhite,            GColorBlack };
    case DIE_YELLOW: return (DieColors){ GColorPastelYellow,     GColorBlack };
    case DIE_BLUE:   return (DieColors){ GColorCobaltBlue,       GColorWhite };
    case DIE_RED:    return (DieColors){ GColorFolly,            GColorWhite };
    case DIE_GREEN:  return (DieColors){ GColorMediumAquamarine, GColorBlack };
    case DIE_DARK:   return (DieColors){ GColorDarkGray,         GColorWhite };
    default:         return (DieColors){ GColorWhite,            GColorBlack };
  }
}
