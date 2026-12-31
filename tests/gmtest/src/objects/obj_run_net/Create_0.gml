gmt_run([["audio_loaded", gmt_audio_loaded]]);  // the groups have had some rooms' time to load

// A server and its clients in the same game, talking over the loopback interface. What each
// socket sees is kept by socket: the order between them is up to the system.
steps = 0; stage = 0; waited = 0;
seen = { server: [], client: [], raw_server: [], raw_client: [], udp: [], refused: [] };
sock = {};
text = function(_buffer, _size) {
    var _s = "";
    for (var _i = 0; _i < min(_size, 20); _i++) _s += string(buffer_peek(_buffer, _i, buffer_u8)) + " ";
    return _s;
};
packet = function(_text) { var _b = buffer_create(1, buffer_grow, 1); buffer_write(_b, buffer_string, _text); return _b; };
gmt_check("net.constants", function() { return [network_socket_tcp, network_socket_udp, network_type_connect, network_type_disconnect, network_type_data, network_type_non_blocking_connect, network_config_connect_timeout, network_config_use_non_blocking_socket]; });
gmt_check("net.resolve", function() { return [network_resolve("localhost"), network_resolve("127.0.0.1")]; });
gmt_check("net.setup", function() {
    // The ports of a run that has just ended stay taken for a while: then the next ten are used.
    for (port = 26510; port < 26710; port += 10) { sock.server = network_create_server(network_socket_tcp, port, 2); if (sock.server >= 0) break; }
    sock.raw_server = network_create_server_raw(network_socket_tcp, port + 1, 4); sock.udp = network_create_server(network_socket_udp, port + 2, 4);
    sock.client = network_create_socket(network_socket_tcp); sock.raw_client = network_create_socket(network_socket_tcp); sock.udp_client = network_create_socket(network_socket_udp); sock.refused = network_create_socket(network_socket_tcp);
    return [sock.server >= 0, sock.raw_server >= 0, sock.udp >= 0, sock.client >= 0, network_create_server(network_socket_tcp, port, 2)];
});
gmt_check("net.connect", function() { return [network_connect(sock.client, "127.0.0.1", port) >= 0, network_connect_raw(sock.raw_client, "127.0.0.1", port + 1) >= 0, network_connect(sock.refused, "127.0.0.1", port + 9)]; });
// Web sockets: GameMaker's own protocol inside them, and raw ones.
gmt_check("net.web_constants", function() { return [network_socket_ws, network_socket_wss, network_send_binary, network_send_text, network_config_enable_reliable_udp, network_config_disable_reliable_udp, network_config_avoid_time_wait]; });
gmt_check("net.web_setup", function() {
    sock.web_server = network_create_server(network_socket_ws, port + 3, 2); sock.web_raw_server = network_create_server_raw(network_socket_ws, port + 4, 2);
    sock.web = network_create_socket(network_socket_ws); sock.web_raw = network_create_socket(network_socket_ws);
    return [sock.web_server >= 0, sock.web_raw_server >= 0, sock.web >= 0, sock.web_raw >= 0];
});
gmt_check("net.web_connect", function() { return [network_connect_async(sock.web, "127.0.0.1", port + 3) >= 0, network_connect_raw_async(sock.web_raw, "ws://127.0.0.1/path", port + 4) >= 0]; });
