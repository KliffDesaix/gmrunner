// On the UI layers from the first room on, before anything else of the tests may have run.
if (!variable_global_exists("gmt_ui_log")) global.gmt_ui_log = [];
array_push(global.gmt_ui_log, object_get_name(object_index) + " " + layer_get_name(layer) + " " + room_get_name(room) + " " + string(variable_instance_exists(id, "given")));
steps = 0; draws = 0; guis = 0;
