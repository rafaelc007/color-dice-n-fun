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
  "White", "Lt. Grey", "Yellow", "Blue", "Red", "Green", "Dark",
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
  g_settings.shake_to_roll = false;
  g_settings.bg_color      = BG_GREEN;
  g_settings.die_color     = DIE_WHITE;
}
