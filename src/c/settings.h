#pragma once

#include <pebble.h>
#include "dice.h"

// ============================================================
// Settings option enums
// ============================================================

// Ordered sequence of die types available to the user.
// Use the index into DIE_TYPE_SEQUENCE[] within AppSettings,
// since DiceType values are non-contiguous (4, 6, 10, 20).
#define NUM_DIE_TYPES 4
extern const DiceType DIE_TYPE_SEQUENCE[NUM_DIE_TYPES];  // { D4, D6, D10, D20 }
extern const char    *DIE_TYPE_LABELS[NUM_DIE_TYPES];    // { "d4", "d6", "d10", "d20" }

typedef enum {
  BG_GREEN = 0,
  BG_BLUE,
  BG_RED,
  BG_DARK,
  BG_YELLOW,
  BG_ORANGE,
  NUM_BG_COLORS,
} BgColorOption;

extern const char *BG_COLOR_LABELS[NUM_BG_COLORS];

typedef enum {
  DIE_WHITE = 0,
  DIE_YELLOW,
  DIE_BLUE,
  DIE_RED,
  DIE_GREEN,
  DIE_DARK,
  NUM_DIE_COLORS,
} DieColorOption;

extern const char *DIE_COLOR_LABELS[NUM_DIE_COLORS];

#define MAX_DICE_COUNT 6
extern const char *DICE_COUNT_LABELS[MAX_DICE_COUNT];  // { "1" .. "6" }

// ============================================================
// App settings aggregate
// ============================================================
typedef struct {
  int           die_type_idx;   // index into DIE_TYPE_SEQUENCE[]
  int           dice_count;     // 0-based index into DICE_COUNT_LABELS (0 = 1 die)
  bool          shake_to_roll;
  BgColorOption bg_color;
  DieColorOption die_color;
} AppSettings;

// Single shared settings instance — defined in settings.c
extern AppSettings g_settings;

// Set g_settings to sensible defaults: d6, no shake, green bg, white die.
void settings_init(void);

// Return the GColor corresponding to g_settings.bg_color.
GColor settings_get_bg_color(void);

// Return the DieColors (face + dot) corresponding to g_settings.die_color.
DieColors settings_get_die_colors(void);
