if (ran) exit;
ran = true;
gmt_run([["settings", gmt_settings], ["instances", gmt_instances], ["layers", gmt_layers], ["tilemaps", gmt_tilemaps], ["rooms", gmt_rooms], ["collisions", gmt_collisions], ["platforms", gmt_platforms]]);
room_goto_next();
