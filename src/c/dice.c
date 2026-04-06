#include "dice.h"
#include <stdlib.h>

// ============================================================
// Animation timing (at a fixed 50 ms timer interval)
//
//  FAST phase  — 12 ticks × 50 ms = 600 ms  (face changes every tick)
//  SLOW phase  —  8 ticks × 50 ms = 400 ms  (face changes every 2nd tick)
//  Total animation: 20 ticks = 1 000 ms
// ============================================================
#define ANIM_FAST_TICKS   12
#define ANIM_SLOW_TICKS    8
#define ANIM_TOTAL_TICKS  (ANIM_FAST_TICKS + ANIM_SLOW_TICKS)  // 20

// ============================================================
// D6 dot layout
//
// Columns:  L = -1 (left)   C = 0 (centre)   R = +1 (right)
// Rows:     T = -1 (top)    M =  0 (middle)   B = +1 (bottom)
//
// A position of (col, row) maps to screen coords:
//   x = face_centre.x + col * pitch
//   y = face_centre.y + row * pitch
// where pitch = face_side / 6.
// ============================================================
typedef struct { int8_t col; int8_t row; } DotSpec;

#define L (-1)
#define C  (0)
#define R (+1)
#define T (-1)
#define M  (0)
#define B (+1)

static const int s_d6_num_dots[6] = { 1, 2, 3, 4, 5, 6 };

static const DotSpec s_d6_dots[6][6] = {
  /* 1 */ { {C,M}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0} },
  /* 2 */ { {R,T}, {L,B}, {0,0}, {0,0}, {0,0}, {0,0} },
  /* 3 */ { {R,T}, {C,M}, {L,B}, {0,0}, {0,0}, {0,0} },
  /* 4 */ { {L,T}, {R,T}, {L,B}, {R,B}, {0,0}, {0,0} },
  /* 5 */ { {L,T}, {R,T}, {C,M}, {L,B}, {R,B}, {0,0} },
  /* 6 */ { {L,T}, {R,T}, {L,M}, {R,M}, {L,B}, {R,B} },
};

#undef L
#undef C
#undef R
#undef T
#undef M
#undef B

// ============================================================
// Internal: draw a D6 face centred at (cx, cy) with given side
// ============================================================
static void prv_draw_d6(GContext *ctx, GPoint center, int16_t side, int value,
                        GColor face_color, GColor dot_color) {
  if (value < 1 || value > 6) return;

  int16_t half   = side / 2;
  int16_t pitch  = side / 6;   // dot grid spacing (~1/3 of half-side)
  int16_t dot_r  = side / 12;  // dot radius (~4% of side per direction)
  if (dot_r < 2) dot_r = 2;
  int16_t corner = side / 8;   // face corner rounding

  GRect face = GRect(center.x - half, center.y - half, side, side);

  // Die face fill
  graphics_context_set_fill_color(ctx, face_color);
  graphics_fill_rect(ctx, face, corner, GCornersAll);

  // Border stroke
  graphics_context_set_stroke_color(ctx, dot_color);
  graphics_context_set_stroke_width(ctx, 2);
  graphics_draw_round_rect(ctx, face, corner);

  // Pip dots
  graphics_context_set_fill_color(ctx, dot_color);
  int ndots = s_d6_num_dots[value - 1];
  for (int i = 0; i < ndots; i++) {
    GPoint dp = GPoint(
      center.x + s_d6_dots[value - 1][i].col * pitch,
      center.y + s_d6_dots[value - 1][i].row * pitch
    );
    graphics_fill_circle(ctx, dp, (uint16_t)dot_r);
  }
}

// ============================================================
// Public: dice_draw
// ============================================================
void dice_draw(GContext *ctx, const Dice *dice, GRect canvas_bounds, DieColors colors) {
  // Die face: 60 % of the shortest canvas dimension
  int16_t short_side = canvas_bounds.size.w < canvas_bounds.size.h
                       ? canvas_bounds.size.w : canvas_bounds.size.h;
  int16_t side = (short_side * 60) / 100;

  // Centre of the canvas area
  GPoint center = GPoint(
    canvas_bounds.origin.x + canvas_bounds.size.w / 2,
    canvas_bounds.origin.y + canvas_bounds.size.h / 2
  );

  switch (dice->type) {
    case DICE_TYPE_D6:
      prv_draw_d6(ctx, center, side, dice->current_display_value,
                  colors.face, colors.dot);
      break;
    // future dice types handled here
    default:
      break;
  }
}

// ============================================================
// Public: dice_start_roll
// ============================================================
void dice_start_roll(Dice *dice) {
  int max_value = (int)dice->type;  // e.g. 6 for DICE_TYPE_D6
  dice->result_value = (rand() % max_value) + 1;
  dice->anim_tick    = 0;
  dice->state        = DICE_STATE_ROLLING;
  // Give an immediate visual jump on the first tick
  dice->current_display_value = (rand() % max_value) + 1;
}

// ============================================================
// Public: dice_animate_step
// Returns true while the animation is still running.
// ============================================================
bool dice_animate_step(Dice *dice) {
  if (dice->state != DICE_STATE_ROLLING) {
    return false;
  }

  int max_value = (int)dice->type;
  dice->anim_tick++;

  // Decide whether to update the displayed face this tick
  bool update_face = false;
  if (dice->anim_tick <= ANIM_FAST_TICKS) {
    update_face = true;                          // every tick during fast phase
  } else if (dice->anim_tick <= ANIM_TOTAL_TICKS) {
    update_face = (dice->anim_tick % 2 == 0);   // every other tick during slow phase
  }

  if (update_face) {
    if (dice->anim_tick < ANIM_TOTAL_TICKS) {
      // Still shuffling — pick a value different from the current one
      int next;
      do {
        next = (rand() % max_value) + 1;
      } while (next == dice->current_display_value && max_value > 1);
      dice->current_display_value = next;
    } else {
      // Final tick — land on the pre-chosen result
      dice->current_display_value = dice->result_value;
    }
  }

  if (dice->anim_tick >= ANIM_TOTAL_TICKS) {
    dice->current_display_value = dice->result_value;
    dice->state = DICE_STATE_RESULT;
    return false;  // animation complete — caller stops timer
  }

  return true;  // still animating — caller reschedules timer
}
