// Sounds in audio groups, which GameMaker keeps in files of their own next to the game. Each sound
// has a length of its own, so that a mix-up shows.
function gmt_audio() {
    gmt_check("audio.group.names", function() { return [audio_group_name(audiogroup_default), audio_group_name(ag_Mixed), audio_group_name(ag_second)]; });
    gmt_check("audio.group.of_sound", function() {
        var _r = [], _s = [snd_default, snd_mixed, snd_second];
        for (var _i = 0; _i < 3; _i++) array_push(_r, audio_group_name(audio_sound_get_audio_group(_s[_i])));
        return _r;
    });
    gmt_check("audio.group.default", function() { return [audio_group_is_loaded(audiogroup_default), audio_sound_length(snd_default)]; });
    // GameMaker loads them in the background: gmt_audio_loaded looks at them some rooms later.
    // (Not in a test, so that a run that goes on after a crash loads them too.)
    audio_group_load(ag_Mixed);
    audio_group_load(ag_second);
}

function gmt_audio_loaded() {
    gmt_check("audio.group.loaded", function() { return [audio_group_is_loaded(ag_Mixed), audio_group_is_loaded(ag_second), audio_group_load_progress(ag_Mixed)]; });
    gmt_check("audio.group.lengths", function() { return [audio_sound_length(snd_default), audio_sound_length(snd_mixed), audio_sound_length(snd_second)]; });
    gmt_check("audio.group.plays", function() {
        var _r = [], _s = [snd_default, snd_mixed, snd_second];
        for (var _i = 0; _i < 3; _i++) {
            var _p = audio_play_sound(_s[_i], 1, false, 0);  // silent
            array_push(_r, _p >= 0, audio_is_playing(_p));
            audio_stop_sound(_p);
        }
        return _r;
    });
}
