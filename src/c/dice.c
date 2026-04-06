#include "dice.h"
#include <stdlib.h>
#include <stdio.h>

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
// GPath storage (created once per session in dice_paths_create)
// ============================================================
static GPath  *s_path_d4  = NULL;
static GPath  *s_path_d10 = NULL;

static GPoint  s_d4_pts[3];
static GPoint  s_d10_pts[4];

// D20 uses a PDC (Pebble Draw Command) image loaded from resources
static GDrawCommandImage *s_d20_image = NULL;

// Helper: compute how large the die face will be for given canvas bounds
static int16_t prv_compute_side(GRect canvas_bounds) {
  int16_t short_side = canvas_bounds.size.w < canvas_bounds.size.h
                       ? canvas_bounds.size.w : canvas_bounds.size.h;
  return (short_side * 60) / 100;
}

// ============================================================
// Public: dice_paths_create
// Call once in window_load with the actual canvas bounds.
// ============================================================
void dice_paths_create(GRect canvas_bounds) {
  int16_t side = prv_compute_side(canvas_bounds);
  int16_t R = side / 2;

  // D4 — equilateral triangle, point up
  // Vertices: top centre, bottom-right, bottom-left (wound clockwise)
  for (int i = 0; i < 3; i++) {
    int32_t angle = (TRIG_MAX_ANGLE * i) / 3;  // 0, 120, 240 degrees
    s_d4_pts[i] = GPoint(
      (int16_t)(((int32_t)R * sin_lookup(angle)) / TRIG_MAX_RATIO),
      (int16_t)(-(((int32_t)R * cos_lookup(angle)) / TRIG_MAX_RATIO))
    );
  }
  GPathInfo d4_info = { .num_points = 3, .points = s_d4_pts };
  s_path_d4 = gpath_create(&d4_info);

  // D10 — upright diamond (taller than wide)
  int16_t Rw = (R * 2) / 3;  // horizontal half-width
  s_d10_pts[0] = GPoint(0,   -R);   // top
  s_d10_pts[1] = GPoint(Rw,   0);   // right
  s_d10_pts[2] = GPoint(0,    R);   // bottom
  s_d10_pts[3] = GPoint(-Rw,  0);   // left
  GPathInfo d10_info = { .num_points = 4, .points = s_d10_pts };
  s_path_d10 = gpath_create(&d10_info);

  // D20 — loaded from PDC resource (icosahedron wireframe)
  s_d20_image = gdraw_command_image_create_with_resource(RESOURCE_ID_DIE_D20);
}

// ============================================================
// Public: dice_paths_destroy
// ============================================================
void dice_paths_destroy(void) {
  if (s_path_d4)  { gpath_destroy(s_path_d4);  s_path_d4  = NULL; }
  if (s_path_d10) { gpath_destroy(s_path_d10); s_path_d10 = NULL; }
  if (s_d20_image) { gdraw_command_image_destroy(s_d20_image); s_d20_image = NULL; }
}

// ============================================================
// Internal: draw a numbered polygon (D4, D10, D20)
// path     — pre-created GPath (polygon outline, relative to origin)
// center   — anchor point on canvas
// value    — number to write
// text_dy  — vertical nudge for the number (0 = centered)
// ============================================================
static void prv_draw_numbered(GContext *ctx, GPoint center, GPath *path,
                               int value, GColor face_color, GColor dot_color,
                               int16_t text_dy) {
  if (!path) return;

  gpath_move_to(path, center);

  // Fill face
  graphics_context_set_fill_color(ctx, face_color);
  gpath_draw_filled(ctx, path);

  // Border
  graphics_context_set_stroke_color(ctx, dot_color);
  graphics_context_set_stroke_width(ctx, 2);
  gpath_draw_outline(ctx, path);

  // Number text
  char buf[4];
  snprintf(buf, sizeof(buf), "%d", value);
  GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
  int16_t text_h = 34;   // approximate bounding height for GOTHIC_28
  int16_t text_w = 40;
  GRect text_rect = GRect(
    center.x - text_w / 2,
    center.y - text_h / 2 + text_dy,
    text_w,
    text_h
  );
  graphics_context_set_text_color(ctx, dot_color);
  graphics_draw_text(ctx, buf, font, text_rect,
                     GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
}

// ============================================================
// Internal: recolor callback for PDC draw commands
// ============================================================
static bool prv_recolor_cb(GDrawCommand *cmd, uint32_t index, void *context) {
  DieColors *colors = (DieColors *)context;
  gdraw_command_set_stroke_color(cmd, colors->dot);
  // Only the first command (outer shape) gets a fill
  if (index == 0) {
    gdraw_command_set_fill_color(cmd, colors->face);
  }
  return true;
}

// ============================================================
// Internal: draw the D20 icosahedron from PDC + number overlay
// ============================================================
static void prv_draw_d20(GContext *ctx, GPoint center, int value,
                          DieColors colors) {
  if (!s_d20_image) return;

  // Recolor all commands to match current die color setting
  GDrawCommandList *cmd_list = gdraw_command_image_get_command_list(s_d20_image);
  gdraw_command_list_iterate(cmd_list, prv_recolor_cb, &colors);

  // Centre the PDC image on the canvas
  GSize img_size = gdraw_command_image_get_bounds_size(s_d20_image);
  GPoint offset = GPoint(center.x - img_size.w / 2,
                         center.y - img_size.h / 2);
  gdraw_command_image_draw(ctx, s_d20_image, offset);

  // Draw number text on top (centred in the upper face area)
  char buf[4];
  snprintf(buf, sizeof(buf), "%d", value);
  GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
  int16_t text_h = 34;
  int16_t text_w = 40;
  GRect text_rect = GRect(
    center.x - text_w / 2,
    center.y - text_h / 2 - 2,
    text_w,
    text_h
  );
  graphics_context_set_text_color(ctx, colors.dot);
  graphics_draw_text(ctx, buf, font, text_rect,
                     GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
}

// ============================================================
// Public: dice_draw
// ============================================================
void dice_draw(GContext *ctx, const Dice *dice, GRect canvas_bounds, DieColors colors) {
  int16_t side = prv_compute_side(canvas_bounds);

  // Centre of the canvas area
  GPoint center = GPoint(
    canvas_bounds.origin.x + canvas_bounds.size.w / 2,
    canvas_bounds.origin.y + canvas_bounds.size.h / 2
  );

  int val = dice->current_display_value;

  switch (dice->type) {
    case DICE_TYPE_D4:
      prv_draw_numbered(ctx, center, s_path_d4, val,
                        colors.face, colors.dot, 0);
      break;
    case DICE_TYPE_D6:
      prv_draw_d6(ctx, center, side, val, colors.face, colors.dot);
      break;
    case DICE_TYPE_D10:
      prv_draw_numbered(ctx, center, s_path_d10, val,
                        colors.face, colors.dot, -2);
      break;
    case DICE_TYPE_D20:
      prv_draw_d20(ctx, center, val, colors);
      break;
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
