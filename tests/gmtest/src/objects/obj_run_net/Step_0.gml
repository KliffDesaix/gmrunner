// A stage every 15 steps: long enough for the loopback interface, and the same on both runners.
steps++;
if (steps % 15 != 0) exit;
stage++;
switch (stage) {
    case 1:
        gmt_check("net.send", function() {
            var _b = packet("hello"), _r = [];
            array_push(_r, network_send_packet(sock.client, _b, buffer_tell(_b)), network_send_packet(sock.client, _b, 3), network_send_raw(sock.raw_client, _b, 6), network_send_udp(sock.udp_client, "127.0.0.1", port + 2, _b, 6), network_send_udp_raw(sock.udp_client, "127.0.0.1", port + 2, _b, 4));
            array_push(_r, network_send_packet(sock.refused, _b, 6));
            if (variable_struct_exists(sock, "server_peer")) array_push(_r, network_send_packet(sock.server_peer, _b, 5));
            if (variable_struct_exists(sock, "raw_server_peer")) array_push(_r, network_send_raw(sock.raw_server_peer, _b, 2));
            buffer_delete(_b);
            return _r;
        });
        gmt_check("net.web_send", function() {
            var _b = packet("hello"), _r = [network_send_packet(sock.web, _b, 6), network_send_raw(sock.web_raw, _b, 3), network_send_raw(sock.web_raw, _b, 5, network_send_text)];
            if (variable_struct_exists(sock, "web_server_peer")) array_push(_r, network_send_packet(sock.web_server_peer, _b, 4));
            if (variable_struct_exists(sock, "web_raw_server_peer")) array_push(_r, network_send_raw(sock.web_raw_server_peer, _b, 2), network_send_raw(sock.web_raw_server_peer, _b, 5, network_send_text));
            buffer_delete(_b);
            return _r;
        });
        break;
    case 2:
        gmt_check("net.buffer_after_event", function() { return buffer_exists(last); });
        gmt_check("net.big", function() { var _b = buffer_create(40000, buffer_fixed, 1); buffer_fill(_b, 0, buffer_u8, 7, 40000); var _r = network_send_packet(sock.client, _b, 40000); buffer_delete(_b); return _r; });
        break;
    case 3:
        network_destroy(sock.web); network_destroy(sock.web_raw);
        network_destroy(sock.client); if (variable_struct_exists(sock, "raw_server_peer")) network_destroy(sock.raw_server_peer);
        break;
    case 4:
        network_set_config(network_config_use_non_blocking_socket, 1);
        gmt_check("net.non_blocking", function() { sock.late = network_create_socket(network_socket_tcp); return network_connect(sock.late, "127.0.0.1", port) >= 0; });
        break;
    case 6:
        network_set_config(network_config_use_non_blocking_socket, 0);
        network_destroy(sock.server);
        break;
    case 7:
        var _names = variable_struct_get_names(seen); array_sort(_names, true);
        for (var _i = 0; _i < array_length(_names); _i++) gmt_log("net.seen." + _names[_i], gmt_show(seen[$ _names[_i]]));
        network_destroy(sock.raw_server); network_destroy(sock.udp); network_destroy(sock.web_server); network_destroy(sock.web_raw_server); network_destroy(sock.udp_client); network_destroy(sock.late);
        room_goto_next();
        break;
}
