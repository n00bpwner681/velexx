#include "../momentum_app.h"

#include <furi_hal.h>

enum VariableItemIndex {
    VariableItemIndexRainbowLed,
    VariableItemIndexMenuTheme,
    VariableItemIndexMoreSettings,
};

extern const char* const menu_style_names[MenuStyleCount];

void momentum_app_scene_control_center_var_item_list_callback(void* context, uint32_t index) {
    MomentumApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, index);
}

static void momentum_app_scene_control_center_rainbow_changed(VariableItem* item) {
    MomentumApp* app = variable_item_get_context(item);
    momentum_settings.rainbow_led = variable_item_get_current_value_index(item);
    variable_item_set_current_value_text(item, momentum_settings.rainbow_led ? "ON" : "OFF");
    furi_hal_light_rainbow_set(momentum_settings.rainbow_led);
    app->save_settings = true;
}

static void momentum_app_scene_control_center_theme_changed(VariableItem* item) {
    MomentumApp* app = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);
    momentum_settings.menu_style = index;
    variable_item_set_current_value_text(item, menu_style_names[index]);
    app->save_settings = true;
}

void momentum_app_scene_control_center_on_enter(void* context) {
    MomentumApp* app = context;
    VariableItemList* list = app->var_item_list;
    VariableItem* item;

    variable_item_list_set_header(list, "VELEXX CONTROL CENTER");

    item = variable_item_list_add(
        list,
        "Rainbow LED",
        2,
        momentum_app_scene_control_center_rainbow_changed,
        app);
    variable_item_set_current_value_index(item, momentum_settings.rainbow_led);
    variable_item_set_current_value_text(item, momentum_settings.rainbow_led ? "ON" : "OFF");

    item = variable_item_list_add(
        list,
        "Menu Theme",
        MenuStyleCount,
        momentum_app_scene_control_center_theme_changed,
        app);
    variable_item_set_current_value_index(item, momentum_settings.menu_style);
    variable_item_set_current_value_text(item, menu_style_names[momentum_settings.menu_style]);

    item = variable_item_list_add(list, "More Settings", 0, NULL, app);
    variable_item_set_current_value_text(item, ">");

    variable_item_list_set_enter_callback(
        list, momentum_app_scene_control_center_var_item_list_callback, app);
    variable_item_list_set_selected_item(
        list,
        scene_manager_get_scene_state(app->scene_manager, MomentumAppSceneControlCenter));
    view_dispatcher_switch_to_view(app->view_dispatcher, MomentumAppViewVarItemList);
}

bool momentum_app_scene_control_center_on_event(void* context, SceneManagerEvent event) {
    MomentumApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        scene_manager_set_scene_state(
            app->scene_manager, MomentumAppSceneControlCenter, event.event);
        consumed = true;

        if(event.event == VariableItemIndexMoreSettings) {
            scene_manager_set_scene_state(app->scene_manager, MomentumAppSceneInterface, 0);
            scene_manager_next_scene(app->scene_manager, MomentumAppSceneInterface);
        }
    }

    return consumed;
}

void momentum_app_scene_control_center_on_exit(void* context) {
    MomentumApp* app = context;
    variable_item_list_reset(app->var_item_list);
}
