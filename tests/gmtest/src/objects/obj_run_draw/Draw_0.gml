if (ran) exit;
ran = true;
gmt_run([["drawing", gmt_drawing], ["hulls", gmt_hulls], ["texgroups", gmt_texture_groups]]);
room_goto_next();
