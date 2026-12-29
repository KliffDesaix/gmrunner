// Which socket the event is for, by name; ids and ports differ.
var _names = struct_get_names(sock), _who = "?", _id = async_load[? "id"], _keys = ds_map_keys_to_array(async_load), _s = "";
for (var _i = 0; _i < array_length(_names); _i++) if (sock[$ _names[_i]] == _id) _who = _names[_i];
array_sort(_keys, true);
for (var _i = 0; _i < array_length(_keys); _i++) {
    var _k = _keys[_i], _v = async_load[? _k];
    if (_k == "buffer") _v = text(_v, async_load[? "size"]) + "tell " + string(buffer_tell(_v)) + " size " + string(buffer_get_size(_v)) + " kind " + string(buffer_get_type(_v));
    else if (_k == "id" || _k == "socket") { _v = _v >= 0; if (_k == "socket" && async_load[? "type"] == network_type_connect) sock[$ _who + "_peer"] = async_load[? "socket"]; }
    else if (_k == "port" && _v != 26510 && _v != 26511 && _v != 26512 && _v != 26513 && _v != 26514) _v = "some";
    _s += _k + "=" + string(_v) + " ";
}
if (!variable_struct_exists(seen, _who)) seen[$ _who] = [];
array_push(seen[$ _who], _s);
if (async_load[? "type"] == network_type_data) last = async_load[? "buffer"];
