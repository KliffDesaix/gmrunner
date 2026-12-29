if (file_exists("gmt_loading.txt")) {
    gmt_save_after(buffer_round ? "save.buffer" : "save.file");
    if (buffer_round) { gmt_finish(); exit; }
    steps = 20;  // on to the buffer
}
steps++;
switch (steps) {
    case 2:
        random_set_seed(1234); irandom(5);
        gmt_check("save.returns", function() { return game_save("gmt_state.sav"); });
        after_save = 1;
        break;
    case 3: gmt_check("save.exists", function() { return file_exists("gmt_state.sav"); }); break;
    case 4: gmt_save_change(); break;
    case 5: gmt_save_mark(); gmt_check("save.load_returns", function() { return game_load("gmt_state.sav"); }); gmt_log("save.load_goes_on", 1); break;
    case 10: file_delete("gmt_loading.txt"); gmt_log("save.file_not_loaded", 1); steps = 20; break;
    case 22: buffer_round = true; random_set_seed(1234); irandom(5); gmt_check("save.buffer_returns", function() { return game_save_buffer(global.gmt_save_buffer); }); after_save = 2; break;
    case 24: gmt_check("save.buffer_size", function() { return [buffer_get_size(global.gmt_save_buffer) > 1, buffer_tell(global.gmt_save_buffer) > 0]; }); gmt_save_change(); break;
    case 25: gmt_save_mark(); gmt_check("save.load_buffer_returns", function() { return game_load_buffer(global.gmt_save_buffer); }); break;
    case 30: file_delete("gmt_loading.txt"); gmt_log("save.buffer_not_loaded", 1); gmt_finish(); break;
}
