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
static Dice            s_die;

// ============================================================
// Animation timer callback
// Fires at ANIM_INTERVAL_MS while a roll is in progress.
// Self-reschedules only as long as the die reports still animating.
// ============================================================
static void anim_timer_callback(void *context) {
  s_anim_timer = NULL;

  bool still_going = dice_animate_step(&s_die);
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

  // Die face + dot colors from current settings
  DieColors die_colors = settings_get_die_colors();
  dice_draw(ctx, &s_die, bounds, die_colors);
}

// Redraw the canvas whenever this window returns to the top of the
// stack — including after the settings menu is popped.
static void window_appear(Window *window) {
  // Sync die type from settings; reset display value if out of range
  DiceType new_type = DIE_TYPE_SEQUENCE[g_settings.die_type_idx];
  if (s_die.type != new_type) {
    s_die.type = new_type;
    int max_val = (int)new_type;
    if (s_die.current_display_value > max_val) {
      s_die.current_display_value = 1;
      s_die.result_value = 1;
    }
    s_die.state = DICE_STATE_IDLE;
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

  dice_start_roll(&s_die);
  s_anim_timer = app_timer_register(ANIM_INTERVAL_MS, anim_timer_callback, NULL);
}

static void up_click_handler(ClickRecognizerRef recognizer, void *context) {
  // TODO: increase the number of active dice
  (void)recognizer;
  (void)context;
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
  s_canvas_layer = layer_create(canvas_bounds);
  layer_set_update_proc(s_canvas_layer, canvas_update_proc);
  layer_add_child(root, s_canvas_layer);

  // Pre-allocate die shape paths sized to this canvas
  dice_paths_create(canvas_bounds);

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

  // Initialise die from settings — die type and face 1 at rest
  s_die = (Dice) {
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

