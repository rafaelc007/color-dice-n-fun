#include <pebble.h>
#include "dice.h"
#include "settings.h"
#include "menu.h"

// ============================================================
// Resource IDs (auto-generated from package.json media names)
//   "ICON_UP"     → RESOURCE_ID_ICON_UP
//   "ICON_SELECT" → RESOURCE_ID_ICON_SELECT
//   "ICON_DOWN"   → RESOURCE_ID_ICON_DOWN
// ============================================================

// ============================================================
// Animation interval
// Only runs while a roll is in progress — never continuously.
// 50 ms ≈ 20 fps; battery impact is negligible for a ~1 s burst.
// ============================================================
#define ANIM_INTERVAL_MS 50
#define MAX_DICE 6

// ============================================================
// App globals
// ============================================================
static Window         *s_window;
static Layer          *s_canvas_layer;
static ActionBarLayer *s_action_bar;

static GBitmap        *s_icon_up;
static GBitmap        *s_icon_select;
static GBitmap        *s_icon_down;

static AppTimer       *s_anim_timer;
static Dice            s_dice[MAX_DICE];
static int             s_dice_count = 1;
static GRect           s_canvas_bounds;  // stored for use in button handlers

// ============================================================
// Layout helper
// Divides canvas into a grid of cells, one per die.
// Fills centers_out[] with the centre of each cell.
// Returns the die side length (60% of smaller cell dimension).
// ============================================================
static int16_t prv_compute_layout(int count, GRect canvas, GPoint centers_out[MAX_DICE]) {
  int cols = (count <= 2) ? 1 : 2;
  int rows = (count + cols - 1) / cols;
  int16_t cell_w = canvas.size.w / cols;
  int16_t cell_h = canvas.size.h / rows;
  int16_t min_cell = (cell_w < cell_h) ? cell_w : cell_h;
  int16_t side = (min_cell * 79) / 100;
  for (int i = 0; i < count; i++) {
    int col = i % cols;
    int row = i / cols;
    centers_out[i] = GPoint(
      canvas.origin.x + col * cell_w + cell_w / 2,
      canvas.origin.y + row * cell_h + cell_h / 2
    );
  }
  return side;
}

// ============================================================
// Animation timer callback
// Fires at ANIM_INTERVAL_MS while a roll is in progress.
// Self-reschedules only as long as the die reports still animating.
// ============================================================
static void anim_timer_callback(void *context) {
  s_anim_timer = NULL;

  bool still_going = false;
  for (int i = 0; i < s_dice_count; i++) {
    still_going |= dice_animate_step(&s_dice[i]);
  }
  layer_mark_dirty(s_canvas_layer);

  if (still_going) {
    s_anim_timer = app_timer_register(ANIM_INTERVAL_MS, anim_timer_callback, NULL);
  }
}

// ============================================================
// Canvas draw procedure
// ============================================================
static void canvas_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);

  // Background from current settings
  graphics_context_set_fill_color(ctx, settings_get_bg_color());
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  // Compute layout and draw each die
  GPoint centers[MAX_DICE];
  DieColors die_colors = settings_get_die_colors();
  int16_t side = prv_compute_layout(s_dice_count, bounds, centers);
  for (int i = 0; i < s_dice_count; i++) {
    dice_draw(ctx, &s_dice[i], centers[i], side, die_colors);
  }
}

// Redraw the canvas whenever this window returns to the top of the
// stack — including after the settings menu is popped.
static void window_appear(Window *window) {
  DiceType new_type = DIE_TYPE_SEQUENCE[g_settings.die_type_idx];
  int new_count = g_settings.dice_count + 1;  // settings uses 0-based index

  // Sync dice count from settings
  if (new_count != s_dice_count) {
    DiceType cur_type = s_dice[0].type;
    if (new_count > s_dice_count) {
      // Add dice
      for (int i = s_dice_count; i < new_count; i++) {
        s_dice[i] = (Dice) {
          .type                  = cur_type,
          .state                 = DICE_STATE_IDLE,
          .current_display_value = 1,
          .result_value          = 1,
          .anim_tick             = 0,
        };
      }
    }
    s_dice_count = new_count;
    GPoint tmp[MAX_DICE];
    int16_t side = prv_compute_layout(s_dice_count, s_canvas_bounds, tmp);
    dice_paths_resize_d4(side);
  }

  // Sync die type from settings on all active dice
  if (s_dice[0].type != new_type) {
    int max_val = (int)new_type;
    for (int i = 0; i < s_dice_count; i++) {
      s_dice[i].type = new_type;
      if (s_dice[i].current_display_value > max_val) {
        s_dice[i].current_display_value = 1;
        s_dice[i].result_value = 1;
      }
      s_dice[i].state = DICE_STATE_IDLE;
    }
  }

  layer_mark_dirty(s_canvas_layer);
}

// ============================================================
// Button handlers
// ============================================================
static void select_click_handler(ClickRecognizerRef recognizer, void *context) {
  // Cancel any in-flight animation before starting a new roll
  if (s_anim_timer) {
    app_timer_cancel(s_anim_timer);
    s_anim_timer = NULL;
  }

  for (int i = 0; i < s_dice_count; i++) {
    dice_start_roll(&s_dice[i]);
  }
  s_anim_timer = app_timer_register(ANIM_INTERVAL_MS, anim_timer_callback, NULL);
}

static void up_click_handler(ClickRecognizerRef recognizer, void *context) {
  // Cycle to the next die type
  g_settings.die_type_idx = (g_settings.die_type_idx + 1) % NUM_DIE_TYPES;
  DiceType new_type = DIE_TYPE_SEQUENCE[g_settings.die_type_idx];
  int max_val = (int)new_type;
  for (int i = 0; i < s_dice_count; i++) {
    s_dice[i].type = new_type;
    if (s_dice[i].current_display_value > max_val) {
      s_dice[i].current_display_value = 1;
      s_dice[i].result_value = 1;
    }
    s_dice[i].state = DICE_STATE_IDLE;
  }
  // Resize D4 path to current layout side
  GPoint tmp[MAX_DICE];
  int16_t side = prv_compute_layout(s_dice_count, s_canvas_bounds, tmp);
  dice_paths_resize_d4(side);
  layer_mark_dirty(s_canvas_layer);
}

static void down_click_handler(ClickRecognizerRef recognizer, void *context) {
  menu_window_push();
}

static void click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click_handler);
  window_single_click_subscribe(BUTTON_ID_UP,     up_click_handler);
  window_single_click_subscribe(BUTTON_ID_DOWN,   down_click_handler);
}

// ============================================================
// Window lifecycle
// ============================================================
static void window_load(Window *window) {
  Layer *root   = window_get_root_layer(window);
  GRect  bounds = layer_get_bounds(root);

  // Canvas occupies everything to the left of the action bar
  GRect canvas_bounds = GRect(0, 0, bounds.size.w - ACTION_BAR_WIDTH, bounds.size.h);
  s_canvas_bounds = canvas_bounds;  // store for button handlers
  s_canvas_layer = layer_create(canvas_bounds);
  layer_set_update_proc(s_canvas_layer, canvas_update_proc);
  layer_add_child(root, s_canvas_layer);

  // Pre-allocate die shape paths sized for a single die
  GPoint tmp[MAX_DICE];
  int16_t init_side = prv_compute_layout(1, canvas_bounds, tmp);
  dice_paths_create(init_side);

  // Load icon bitmaps from resources
  s_icon_up     = gbitmap_create_with_resource(RESOURCE_ID_ICON_UP);
  s_icon_select = gbitmap_create_with_resource(RESOURCE_ID_ICON_SELECT);
  s_icon_down   = gbitmap_create_with_resource(RESOURCE_ID_ICON_DOWN);

  // ActionBarLayer – self-positions on the right edge of the window
  s_action_bar = action_bar_layer_create();
  action_bar_layer_set_background_color(s_action_bar, GColorBlack);
  action_bar_layer_set_icon(s_action_bar, BUTTON_ID_UP,     s_icon_up);
  action_bar_layer_set_icon(s_action_bar, BUTTON_ID_SELECT, s_icon_select);
  action_bar_layer_set_icon(s_action_bar, BUTTON_ID_DOWN,   s_icon_down);
  action_bar_layer_set_click_config_provider(s_action_bar, click_config_provider);
  action_bar_layer_add_to_window(s_action_bar, window);

  // Initialise dice array — start with one die at rest
  s_dice_count = 1;
  s_dice[0] = (Dice) {
    .type                  = DIE_TYPE_SEQUENCE[g_settings.die_type_idx],
    .state                 = DICE_STATE_IDLE,
    .current_display_value = 1,
    .result_value          = 1,
    .anim_tick             = 0,
  };
}

static void window_unload(Window *window) {
  // Stop animation timer if running
  if (s_anim_timer) {
    app_timer_cancel(s_anim_timer);
    s_anim_timer = NULL;
  }

  dice_paths_destroy();
  layer_destroy(s_canvas_layer);

  action_bar_layer_remove_from_window(s_action_bar);
  action_bar_layer_destroy(s_action_bar);

  gbitmap_destroy(s_icon_up);
  gbitmap_destroy(s_icon_select);
  gbitmap_destroy(s_icon_down);
}

// ============================================================
// App lifecycle
// ============================================================
static void init(void) {
  srand((unsigned int)time(NULL));
  settings_init();

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load   = window_load,
    .appear = window_appear,
    .unload = window_unload,
  });
  window_stack_push(s_window, true);
}

static void deinit(void) {
  window_destroy(s_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
  return 0;
}

