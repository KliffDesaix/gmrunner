// A state is saved, changed and loaded again: first with a file, then with a buffer. The file
// gmt_loading.txt says that the loading has been asked for: the saved variables can't know.
// No functions in variables here: GameMaker crashes when one is called after game_load.
if (file_exists("gmt_loading.txt")) file_delete("gmt_loading.txt");
steps = 0; buffer_round = false; after_save = 0;
thing = instance_create_layer(300, 200, "Instances", obj_saved);
global.gmt_saved = "before"; global.gmt_late = undefined;
global.gmt_save_list = ds_list_create();
global.gmt_save_buffer = buffer_create(1, buffer_grow, 1);
