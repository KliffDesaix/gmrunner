// Functions for platforms and services that aren't there on a desktop.
function gmt_platforms() {
    gmt_check("platform.windows", function() { return [win8_device_touchscreen_available(), win8_license_trial_version(), uwp_device_touchscreen_available(), uwp_livetile_badge_clear(), win8_search_disable(), winphone_license_trial_version()]; });
    gmt_check("platform.push", function() {
        var _m = ds_map_create();
        var _r = [push_get_first_local_notification(_m), push_get_next_local_notification(_m), push_get_application_badge_number(), ds_map_size(_m)];
        ds_map_destroy(_m); return _r;
    });
    gmt_check("platform.browser", function() { return [clickable_exists(0), clickable_exists(1), clickable_delete(1)]; });
    gmt_check("platform.ads", function() { return [ads_get_display_width(0), ads_get_display_height(0), ads_engagement_available(), ads_interstitial_available()]; });
    gmt_check("platform.shop", function() { return [iap_status(), analytics_event("gmtest")]; });
    gmt_check("platform.achievements", function() { return [achievement_login_status(), achievement_available(), achievement_logout(), achievement_load_progress()]; });
    gmt_check("platform.music", function() {
        var _r = [audio_music_is_playing(), audio_play_music(snd_beep, false), audio_music_is_playing()];
        array_push(_r, audio_music_gain(0.5, 0), audio_pause_music(), audio_resume_music(), audio_stop_music(), audio_music_is_playing());
        return _r;
    });
}
