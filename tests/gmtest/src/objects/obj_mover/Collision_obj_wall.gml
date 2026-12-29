if (seen++ > 6) exit;
note("wall " + gmt_nums([x, y, xprevious, yprevious, hspeed, vspeed, other.x]));
if (seen > 2) move_bounce_solid(true);
