#pragma once

#include <pebble.h>

// ============================================================
// Dice types
// Add more values here when implementing d4, d10, d20, etc.
// The numeric value equals the number of faces.
// ============================================================
typedef enum {
  DICE_TYPE_D4  = 4,
  DICE_TYPE_D6  = 6,
  DICE_TYPE_D10 = 10,
  DICE_TYPE_D20 = 20,
} DiceType;

// ============================================================
// Animation state machine
// ============================================================
typedef enum {
  DICE_STATE_IDLE,     // At rest — showing a static value, no timer running
  DICE_STATE_ROLLING,  // Animating — face shuffles rapidly then decelerates
  DICE_STATE_RESULT,   // Animation done — final result is displayed
} DiceState;

// ============================================================
// A single die descriptor
// Designed as array-friendly for future multi-dice support.
// ============================================================
typedef struct {
  DiceType  type;
  DiceState state;
  int       current_display_value;  // Value drawn right now (changes during roll)
  int       result_value;           // Final value (chosen at roll start)
  int       anim_tick;              // Tick counter — drives animation pacing
} Dice;

// ============================================================
// Colors passed into the drawing functions
// ============================================================
typedef struct {
  GColor face;  // die body fill
  GColor dot;   // pips + border stroke
} DieColors;

// ============================================================
// Drawing
// Renders the die face centred within canvas_bounds using the
// supplied colors.
// ============================================================
// Renders one die face centred at 'center' within a square cell of 'side' pixels.
void dice_draw(GContext *ctx, const Dice *dice, GPoint center, int16_t side, DieColors colors);

// Call once in window_load with the initial die size in pixels.
// Pre-allocates GPath objects and loads PDC resources.
void dice_paths_create(int16_t side);

// Destroy and re-create only the D4 GPath at a new size.
// Call whenever the layout changes (dice count changes).
void dice_paths_resize_d4(int16_t side);

// Call once in window_unload. Frees all GPath objects and PDC images.
void dice_paths_destroy(void);

// ============================================================
// Animation
// ============================================================

// Kick off a new roll: choose a random result, set state to ROLLING.
void dice_start_roll(Dice *dice);

// Advance one animation tick.
// Returns true while animation is still in progress (caller keeps timer running),
// false when animation is complete (caller should stop the timer).
bool dice_animate_step(Dice *dice);
