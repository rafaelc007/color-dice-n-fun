#include "menu.h"
#include "settings.h"
#include <pebble.h>

// ============================================================
// Number of settings rows
// ============================================================
#define NUM_SETTINGS_ROWS 4

// Row indices — keep in sync with s_items[] order
#define ROW_DICE_COUNT  0
#define ROW_SHAKE       1
#define ROW_BG_COLOR    2
#define ROW_DIE_COLOR   3

// ============================================================
// Module-local state
// ============================================================
static Window           *s_menu_window  = NULL;
static SimpleMenuLayer  *s_menu_layer   = NULL;
static SimpleMenuSection s_sections[1];
static SimpleMenuItem    s_items[NUM_SETTINGS_ROWS];

// Mutable subtitle buffers — SimpleMenuLayer keeps a pointer to these,
// so we write into them and then call menu_layer_reload_data() to refresh.
static char s_subtitles[NUM_SETTINGS_ROWS][16];

// ============================================================
// Internal: fill subtitle buffers from current g_settings
// ============================================================
static void prv_rebuild_subtitles(void) {
  snprintf(s_subtitles[ROW_DICE_COUNT], sizeof(s_subtitles[ROW_DICE_COUNT]),
           "%s", DICE_COUNT_LABELS[g_settings.dice_count]);

  snprintf(s_subtitles[ROW_SHAKE], sizeof(s_subtitles[ROW_SHAKE]),
           "%s", g_settings.shake_to_roll ? "On" : "Off");

  snprintf(s_subtitles[ROW_BG_COLOR], sizeof(s_subtitles[ROW_BG_COLOR]),
           "%s", BG_COLOR_LABELS[g_settings.bg_color]);

  snprintf(s_subtitles[ROW_DIE_COLOR], sizeof(s_subtitles[ROW_DIE_COLOR]),
           "%s", DIE_COLOR_LABELS[g_settings.die_color]);
}

// ============================================================
// SELECT callback — cycles the selected row's option forward
// SimpleMenuItem callback signature: (int index, void *context)
// where index is the row index within its section.
// ============================================================
static void prv_select_cb(int index, void *context) {
  switch (index) {
    case ROW_DICE_COUNT:
      g_settings.dice_count = (g_settings.dice_count + 1) % MAX_DICE_COUNT;
      break;
    case ROW_SHAKE:
      g_settings.shake_to_roll = !g_settings.shake_to_roll;
      break;
    case ROW_BG_COLOR:
      g_settings.bg_color = (BgColorOption)((g_settings.bg_color + 1) % NUM_BG_COLORS);
      break;
    case ROW_DIE_COLOR:
      g_settings.die_color = (DieColorOption)((g_settings.die_color + 1) % NUM_DIE_COLORS);
      break;
    default:
      break;
  }

  // Refresh subtitle text and redraw
  prv_rebuild_subtitles();
  menu_layer_reload_data(simple_menu_layer_get_menu_layer(s_menu_layer));
}

// ============================================================
// Window lifecycle
// ============================================================
static void prv_menu_window_load(Window *window) {
  Layer *root   = window_get_root_layer(window);
  GRect  bounds = layer_get_bounds(root);

  // Populate subtitle buffers from current settings
  prv_rebuild_subtitles();

  // Build menu items
  s_items[ROW_DICE_COUNT] = (SimpleMenuItem) {
    .title    = "Number of Dice",
    .subtitle = s_subtitles[ROW_DICE_COUNT],
    .callback = prv_select_cb,
  };
  s_items[ROW_SHAKE] = (SimpleMenuItem) {
    .title    = "Shake to Roll",
    .subtitle = s_subtitles[ROW_SHAKE],
    .callback = prv_select_cb,
  };
  s_items[ROW_BG_COLOR] = (SimpleMenuItem) {
    .title    = "Background",
    .subtitle = s_subtitles[ROW_BG_COLOR],
    .callback = prv_select_cb,
  };
  s_items[ROW_DIE_COLOR] = (SimpleMenuItem) {
    .title    = "Dice Color",
    .subtitle = s_subtitles[ROW_DIE_COLOR],
    .callback = prv_select_cb,
  };

  // Single section containing all rows
  s_sections[0] = (SimpleMenuSection) {
    .title     = "Settings",
    .items     = s_items,
    .num_items = NUM_SETTINGS_ROWS,
  };

  // Create the SimpleMenuLayer — it installs its own click config
  s_menu_layer = simple_menu_layer_create(bounds, window,
                                          s_sections, 1, NULL);
  layer_add_child(root, simple_menu_layer_get_layer(s_menu_layer));
}

static void prv_menu_window_unload(Window *window) {
  simple_menu_layer_destroy(s_menu_layer);
  s_menu_layer = NULL;

  // Destroy the window itself; zero the pointer so future pushes work
  window_destroy(s_menu_window);
  s_menu_window = NULL;
}

// ============================================================
// Public: menu_window_push
// ============================================================
void menu_window_push(void) {
  // Guard: don't push if already showing
  if (s_menu_window) {
    return;
  }

  s_menu_window = window_create();
  window_set_window_handlers(s_menu_window, (WindowHandlers) {
    .load   = prv_menu_window_load,
    .unload = prv_menu_window_unload,
  });
  window_stack_push(s_menu_window, true /* animated */);
}
