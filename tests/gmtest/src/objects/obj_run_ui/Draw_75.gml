// The view's layer is on the application surface by now, the GUI's on the screen.
if (room != rm_ui || steps != 6) exit;
gmt_check("draw.ui.view", function() { return gmt_pic(110, 90, function() { draw_surface_part(application_surface, 20, 10, 110, 90, 0, 0); }); });
gmt_check("draw.ui.gui_saved", function() { screen_save_part("gmt_ui.png", 0, 0, 440, 320); return file_exists("gmt_ui.png"); });
gui_shot = sprite_add("gmt_ui.png", 0, false, false, 0, 0);
gmt_check("draw.ui.gui_size", function() { return [sprite_get_width(gui_shot), sprite_get_height(gui_shot)]; });
gmt_check("draw.ui.gui_fixed", function() { return gmt_pic(120, 80, function() { draw_sprite_part(gui_shot, 0, 0, 10, 120, 80, 0, 0); }); });
gmt_check("draw.ui.gui_grow", function() { return gmt_pic(120, 80, function() { draw_sprite_part(gui_shot, 0, 110, 200, 120, 80, 0, 0); }); });
sprite_delete(gui_shot); file_delete("gmt_ui.png");
