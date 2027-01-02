// Functions of platforms and services gmRunner doesn't run on: they are known, so that a game asking
// for one is no surprise, and answer as GameMaker does where the platform or service isn't there.
#include "runtime/Builtins.h"

namespace gm {

// ---- Rollback multiplayer. GameMaker has it in games on GX.games only: its runners for all other
// platforms accept the settings and refuse to create a game.
GMFN(rollback_setting) { GM_UNUSED_FN_ARGS; return Value(); }
GMFN(rollback_create_game) {
    GM_UNUSED_FN_ARGS;
    rt.vm.error("Multiplayer rollback is only supported in the operagx target.");
    return Value();
}
GMFN(rollback_join_game) { GM_UNUSED_FN_ARGS; return boolV(false); }  // no invitation
GMFN(rollback_get_input) {
    GM_UNUSED_FN_ARGS;
    rt.vm.error("Do not read player input before the game has started.");
    return Value();
}
GMFN(rollback_get_info) {
    GM_UNUSED_FN_ARGS;
    rt.vm.error("Do not read player info before the game has started.");
    return Value();
}
GMFN(rollback_chat) {
    GM_UNUSED_FN_ARGS;
    rt.vm.error("Could not call rollback_chat before fully connected to the game. Try waiting for the rollback_game_info event.");
    return Value();
}

GMFN(platform_nothing) { GM_UNUSED_FN_ARGS; return Value(); }
GMFN(platform_no) { GM_UNUSED_FN_ARGS; return Value(0.0); }
GMFN(window_device) { GM_UNUSED_FN_ARGS; return Value::ptr(nullptr); }  // the Direct3D device

void registerPlatformBuiltins(Runner& rt) {
    GMREG(rollback_create_game); GMREG(rollback_join_game); GMREG(rollback_get_input);
    GMREG(rollback_get_info); GMREG(rollback_chat); GMREG(window_device);
    for (const char* n : {
        "rollback_define_player", "rollback_define_input", "rollback_define_mock_input", "rollback_define_input_frame_delay",
        "rollback_define_extra_network_latency", "rollback_use_manual_start", "rollback_start_game", "rollback_leave_game",
        "rollback_use_player_prefs", "rollback_set_player_prefs", "rollback_get_player_prefs", "rollback_use_random_input",
        "rollback_display_events", "rollback_sync_on_frame"})
        rt.vm.registerBuiltin(n, fn_rollback_setting);
    rt.vm.registerBuiltin("iap_status", fn_platform_nothing);
    // Stores, tiles, notifications, buttons in a browser...
    for (const char* n : {
        "achievement_event", "achievement_get_challenges", "achievement_get_info", "achievement_get_pic",
        "achievement_load_friends", "achievement_load_leaderboard", "achievement_load_progress",
        "achievement_login", "achievement_logout", "achievement_post_score", "achievement_reset",
        "achievement_send_challenge", "achievement_show", "achievement_show_achievements",
        "achievement_show_challenge_notifications", "achievement_show_leaderboards", "ads_disable",
        "ads_enable", "ads_engagement_active", "ads_engagement_available", "ads_engagement_launch",
        "ads_event", "ads_event_preload", "ads_get_display_height", "ads_get_display_width",
        "ads_interstitial_available", "ads_interstitial_display", "ads_move", "ads_set_reward_callback",
        "ads_setup", "analytics_event", "analytics_event_ext", "audio_music_gain",
        "audio_music_is_playing", "audio_pause_music", "audio_play_music", "audio_resume_music",
        "audio_stop_music", "clickable_add", "clickable_add_ext", "clickable_change",
        "clickable_change_ext", "clickable_delete", "clickable_exists", "clickable_set_style",
        "cloud_file_save", "cloud_string_save", "cloud_synchronise", "gx_share", "iap_acquire",
        "iap_activate", "iap_consume", "iap_enumerate_products", "iap_product_details",
        "iap_purchase_details", "iap_restore_all", "push_cancel_local_notification",
        "push_get_application_badge_number", "push_get_first_local_notification",
        "push_get_next_local_notification", "push_local_notification", "push_set_application_badge_number",
        "shop_leave_rating", "uwp_appbar_add_element", "uwp_appbar_enable", "uwp_appbar_remove_element",
        "uwp_device_touchscreen_available", "uwp_livetile_badge_clear", "uwp_livetile_badge_notification",
        "uwp_livetile_notification_begin", "uwp_livetile_notification_end",
        "uwp_livetile_notification_expiry", "uwp_livetile_notification_image_add",
        "uwp_livetile_notification_secondary_begin", "uwp_livetile_notification_tag",
        "uwp_livetile_notification_template_add", "uwp_livetile_notification_text_add",
        "uwp_livetile_queue_enable", "uwp_livetile_tile_clear", "uwp_secondarytile_badge_clear",
        "uwp_secondarytile_badge_notification", "uwp_secondarytile_delete", "uwp_secondarytile_pin",
        "uwp_secondarytile_tile_clear", "wallpaper_set_config", "wallpaper_set_subscriptions",
        "win8_appbar_add_element", "win8_appbar_enable", "win8_appbar_remove_element",
        "win8_device_touchscreen_available", "win8_license_initialize_sandbox",
        "win8_license_trial_version", "win8_livetile_badge_clear", "win8_livetile_badge_notification",
        "win8_livetile_notification_begin", "win8_livetile_notification_end",
        "win8_livetile_notification_expiry", "win8_livetile_notification_image_add",
        "win8_livetile_notification_secondary_begin", "win8_livetile_notification_tag",
        "win8_livetile_notification_text_add", "win8_livetile_queue_enable", "win8_livetile_tile_clear",
        "win8_livetile_tile_notification", "win8_search_add_suggestions", "win8_search_disable",
        "win8_search_enable", "win8_secondarytile_badge_notification", "win8_secondarytile_delete",
        "win8_secondarytile_pin", "win8_settingscharm_add_entry", "win8_settingscharm_add_html_entry",
        "win8_settingscharm_add_xaml_entry", "win8_settingscharm_get_xaml_property",
        "win8_settingscharm_remove_entry", "win8_settingscharm_set_xaml_property", "win8_share_file",
        "win8_share_image", "win8_share_screenshot", "win8_share_text", "win8_share_url",
        "winphone_license_trial_version", "winphone_tile_back_content", "winphone_tile_back_content_wide",
        "winphone_tile_back_image", "winphone_tile_back_image_wide", "winphone_tile_back_title",
        "winphone_tile_background_color", "winphone_tile_background_colour", "winphone_tile_count",
        "winphone_tile_cycle_images", "winphone_tile_front_image", "winphone_tile_front_image_small",
        "winphone_tile_front_image_wide", "winphone_tile_icon_image",
        "winphone_tile_small_background_image", "winphone_tile_small_icon_image", "winphone_tile_title",
        "winphone_tile_wide_content"})
        rt.vm.registerBuiltin(n, fn_platform_no);
    if (rt.dw.gen.before2024) rt.vm.registerBuiltin("analytics_event", fn_platform_nothing);
}

}  // namespace gm
