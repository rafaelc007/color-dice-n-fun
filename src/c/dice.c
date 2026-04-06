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

static GPoint  s_d4_pts[3];

// D10 and D20 use PDC (Pebble Draw Command) images loaded from resources
static GDrawCommandImage *s_d10_image = NULL;
static GDrawCommandImage *s_d20_image = NULL;

// ============================================================
// Internal: build the D4 GPath for a given die side length
// ============================================================
static void prv_build_d4_path(int16_t side) {
  int16_t R = side / 2;
  for (int i = 0; i < 3; i++) {
    int32_t angle = (TRIG_MAX_ANGLE * i) / 3;
    s_d4_pts[i] = GPoint(
      (int16_t)(((int32_t)R * sin_lookup(angle)) / TRIG_MAX_RATIO),
      (int16_t)(-(((int32_t)R * cos_lookup(angle)) / TRIG_MAX_RATIO))
    );
  }
  GPathInfo d4_info = { .num_points = 3, .points = s_d4_pts };
  s_path_d4 = gpath_create(&d4_info);
}

// ============================================================
// Public: dice_paths_create
// Call once in window_load with the initial die side in pixels.
// ============================================================
void dice_paths_create(int16_t side) {
  int16_t R = side / 2;
  (void)R;

  prv_build_d4_path(side);

  // D10 — loaded from PDC resource (faceted gem wireframe)
  s_d10_image = gdraw_command_image_create_with_resource(RESOURCE_ID_DIE_D10);

  // D20 — loaded from PDC resource (icosahedron wireframe)
  s_d20_image = gdraw_command_image_create_with_resource(RESOURCE_ID_DIE_D20);
}

// ============================================================
// Public: dice_paths_resize_d4
// Destroy and re-create the D4 GPath at a new size.
// ============================================================
void dice_paths_resize_d4(int16_t side) {
  if (s_path_d4) { gpath_destroy(s_path_d4); s_path_d4 = NULL; }
  prv_build_d4_path(side);
}

// ============================================================
// Public: dice_paths_destroy
// ============================================================
void dice_paths_destroy(void) {
  if (s_path_d4)  { gpath_destroy(s_path_d4);  s_path_d4  = NULL; }
  if (s_d10_image) { gdraw_command_image_destroy(s_d10_image); s_d10_image = NULL; }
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
// Scaling context passed to iterate callbacks
// ============================================================
typedef struct {
  GPoint img_centre;  // centre of the image in image-local coords
  int32_t num;        // scale numerator
  int32_t den;        // scale denominator
  bool    restore;    // true = undo the last scaling pass
  GPoint  saved[64];  // original points (max 64 per command)
  int     save_idx;   // rolling index into saved[]
} ScaleCtx;

static bool prv_scale_cmd_cb(GDrawCommand *cmd, uint32_t index, void *context) {
  ScaleCtx *sc = (ScaleCtx *)context;
  uint16_t npts = gdraw_command_get_num_points(cmd);
  for (uint16_t p = 0; p < npts; p++) {
    GPoint pt = gdraw_command_get_point(cmd, p);
    if (sc->restore) {
      gdraw_command_set_point(cmd, p, sc->saved[sc->save_idx++]);
    } else {
      if (sc->save_idx < 64) sc->saved[sc->save_idx++] = pt;
      GPoint scaled = GPoint(
        sc->img_centre.x + (int16_t)(((int32_t)(pt.x - sc->img_centre.x) * sc->num) / sc->den),
        sc->img_centre.y + (int16_t)(((int32_t)(pt.y - sc->img_centre.y) * sc->num) / sc->den)
      );
      gdraw_command_set_point(cmd, p, scaled);
    }
  }
  return true;
}

// ============================================================
// Internal: draw a PDC die at target_side pixels with number overlay
// ============================================================
static void prv_draw_pdc(GContext *ctx, GDrawCommandImage *image, GPoint center,
                          int16_t target_side, int value, DieColors colors,
                          int16_t text_dy) {
  if (!image) return;

  GDrawCommandList *cmd_list = gdraw_command_image_get_command_list(image);
  gdraw_command_list_iterate(cmd_list, prv_recolor_cb, &colors);

  GSize img_size = gdraw_command_image_get_bounds_size(image);

  // Determine native "long side" of the PDC image
  int16_t native = img_size.w > img_size.h ? img_size.w : img_size.h;
  bool needs_scale = (target_side > 0 && target_side != native && native > 0);

  ScaleCtx sc;
  if (needs_scale) {
    sc.img_centre = GPoint(img_size.w / 2, img_size.h / 2);
    sc.num     = (int32_t)target_side;
    sc.den     = (int32_t)native;
    sc.restore = false;
    sc.save_idx = 0;
    gdraw_command_list_iterate(cmd_list, prv_scale_cmd_cb, &sc);
    // img_size intentionally NOT updated: scaled points remain in the
    // original coordinate space, so the draw offset must use the original size.
  }

  GPoint offset = GPoint(center.x - img_size.w / 2,
                         center.y - img_size.h / 2);
  gdraw_command_image_draw(ctx, image, offset);

  if (needs_scale) {
    sc.restore  = true;
    sc.save_idx = 0;
    gdraw_command_list_iterate(cmd_list, prv_scale_cmd_cb, &sc);
  }

  // Number text — scale font box with die size
  char buf[4];
  snprintf(buf, sizeof(buf), "%d", value);
  int16_t font_size = (target_side > 60) ? 34 : (target_side > 30 ? 24 : 18);
  GFont font = (target_side > 60)
    ? fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD)
    : (target_side > 30
        ? fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD)
        : fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD));
  int16_t text_w = (target_side > 60) ? 40 : target_side;
  GRect text_rect = GRect(center.x - text_w / 2,
                          center.y - font_size / 2 + text_dy,
                          text_w, font_size + 6);
  graphics_context_set_text_color(ctx, colors.dot);
  graphics_draw_text(ctx, buf, font, text_rect,
                     GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
}

// ============================================================
// Public: dice_draw
// center — where to place the die on the canvas
// side   — bounding square size in pixels
// ============================================================
void dice_draw(GContext *ctx, const Dice *dice, GPoint center, int16_t side,
               DieColors colors) {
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
      prv_draw_pdc(ctx, s_d10_image, center, side, val, colors, -2);
      break;
    case DICE_TYPE_D20:
      prv_draw_pdc(ctx, s_d20_image, center, side, val, colors, -2);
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
