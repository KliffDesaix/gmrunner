steps++;
if (steps == 1) {
    gmt_run([["phys.room", gmt_physics_room]]);
    try { watched = gmt_physics_setup(); } catch (_e) { gmt_log("phys.setup.stopped", _e.message); watched = {}; }
    gmt_run([["phys.particles", gmt_physics_particles]]);
}
var _w = watched, _names = variable_struct_get_names(_w); array_sort(_names, true);
if (variable_struct_exists(_w, "forced")) with (_w.forced) {
    if (other.steps < 5) physics_apply_force(x, y, 40, -90);
    if (other.steps == 6) physics_apply_torque(50);
    if (other.steps == 7) physics_apply_local_force(5, 0, 0, -60);
}
if (steps <= 5 || steps == 10 || steps == 20 || steps == 40 || steps == 80) {
    var _s = [];
    for (var _i = 0; _i < array_length(_names); _i++) array_push(_s, _names[_i] + ": " + gmt_physics_state(_w[$ _names[_i]]));
    gmt_log("phys.at_" + string(steps), _s);
    gmt_check("phys.particles_at_" + string(steps), gmt_physics_particle_data);
}
if (steps == 40) { gmt_run([["phys.joints", gmt_physics_joints]]); physics_joint_delete(global.j_distance); physics_world_gravity(2, 5); }
if (steps == 60) {
    gmt_check("phys.particles.regions", function() {
        var _r = [physics_particle_count()]; physics_particle_delete_region_circle(470, 100, 5); array_push(_r, physics_particle_count());
        physics_particle_delete_region_box(480, 200, 100, 300); array_push(_r, physics_particle_count()); physics_particle_delete(0); return _r;
    });
    physics_pause_enable(true);
}
if (steps == 62) { gmt_log("phys.paused", gmt_physics_state(obj_phy_ball)); physics_pause_enable(false); }
if (steps == 90) { gmt_log("phys.events", global.events); room_goto_next(); }
