// network_*: TCP and UDP sockets, compatible with games made with GameMaker. Everything is
// non-blocking and is looked after once per step; what happens arrives in Async - Networking.
//
// Sockets that aren't "raw" speak GameMaker's own protocol. A server greets a client with
// "GM:Studio-Connect" (zero-terminated), the client answers with 16 bytes, the server with 12, and
// from then on every packet has a header: a magic number, 12 (its own size) and the packet's size.
// Web sockets (network_socket_ws) carry the same in their messages, or with the raw functions one
// message per call. Encrypted ones (wss://) and Bluetooth aren't supported.
#ifndef _WIN32
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#ifdef __SWITCH__
#include <switch.h>
#endif

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstring>

#include "runtime/Builtins.h"
#include "util/Hash.h"

namespace gm {

#ifndef _WIN32
namespace {

constexpr uint32_t EV_NETWORKING = 68;
enum { SOCKET_TCP = 0, SOCKET_UDP = 1, SOCKET_WS = 6, SOCKET_WSS = 7 };
enum { NET_CONNECT = 1, NET_DISCONNECT = 2, NET_DATA = 3, NET_NON_BLOCKING_CONNECT = 4 };
enum { CONFIG_CONNECT_TIMEOUT = 0, CONFIG_NON_BLOCKING = 1, CONFIG_AVOID_TIME_WAIT = 4 };
enum { SEND_BINARY = 1, SEND_TEXT = 2 };
constexpr char kGreeting[] = "GM:Studio-Connect";  // sent with its final zero
constexpr uint32_t kAnswer[4] = {0xCAFEBABE, 0xDEADB00B, 16, 0};
constexpr uint32_t kWelcome[3] = {0xDEAFBEAD, 0xF00DBEEB, 12};
constexpr uint32_t kPacket = 0xDEADC0DE, kHeader = 12;

struct Socket {
    int fd = -1;
    int type = SOCKET_TCP;
    bool listening = false;  // a TCP server
    bool raw = false;
    bool blocking = false;   // network_connect waits for it, so there is no event
    // Web sockets: the HTTP request that opens one, then messages in frames.
    struct Message {
        std::string data;
        int type = SEND_BINARY;
    };
    bool web = false, webOpen = false;
    std::string wire;        // what has arrived and isn't a whole message yet
    std::string request;     // a client's: the path and server it asks for
    Message part;            // a message in several frames
    std::vector<Message> messages;
    enum { Idle, Connecting, Greeting, Welcome, Answer, Open, Failed } state = Idle;
    int server = -1;         // for the clients of a server: its id
    int maxClients = 0;
    std::string in, out;
    std::string ip;          // of the other side
    int port = 0;            // of the other side; a server's own
    ~Socket() {
        if (fd >= 0) close(fd);
    }
};
std::vector<std::unique_ptr<Socket>> g_sockets;
int g_timeout = 4000;  // network_config_connect_timeout, milliseconds
bool g_nonBlocking = false;

Socket* at(int id) { return id >= 0 && static_cast<size_t>(id) < g_sockets.size() ? g_sockets[id].get() : nullptr; }
int add(std::unique_ptr<Socket> s) {
    for (size_t i = 0; i < g_sockets.size(); i++)
        if (!g_sockets[i]) {
            g_sockets[i] = std::move(s);
            return static_cast<int>(i);
        }
    g_sockets.push_back(std::move(s));
    return static_cast<int>(g_sockets.size() - 1);
}

// The system's socket, non-blocking.
int openSocket(int type) {
#ifdef __SWITCH__
    static bool ready = R_SUCCEEDED(socketInitializeDefault());
    if (!ready) return -1;
#endif
    int fd = socket(AF_INET, type == SOCKET_UDP ? SOCK_DGRAM : SOCK_STREAM, 0);
    if (fd < 0) return -1;
    int on = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
#ifdef SO_NOSIGPIPE
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
#endif
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
    if (type == SOCKET_UDP) setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &on, sizeof on);
    else setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on);
    return fd;
}
#ifdef MSG_NOSIGNAL
constexpr int kSendFlags = MSG_NOSIGNAL;
#else
constexpr int kSendFlags = 0;
#endif

bool bindTo(int fd, int port) {
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    a.sin_port = htons(static_cast<uint16_t>(port));
    return bind(fd, reinterpret_cast<sockaddr*>(&a), sizeof a) == 0;
}
bool resolve(const std::string& host, int port, sockaddr_in& out) {
    out = {};
    out.sin_family = AF_INET;
    out.sin_port = htons(static_cast<uint16_t>(port));
    if (inet_pton(AF_INET, host.c_str(), &out.sin_addr) == 1) return true;
    addrinfo hints{}, *found = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (host.empty() || getaddrinfo(host.c_str(), nullptr, &hints, &found) != 0 || !found) return false;
    out.sin_addr = reinterpret_cast<sockaddr_in*>(found->ai_addr)->sin_addr;
    freeaddrinfo(found);
    return true;
}
std::string ipOf(const sockaddr_in& a) {
    char text[INET_ADDRSTRLEN] = "";
    inet_ntop(AF_INET, &a.sin_addr, text, sizeof text);
    return text;
}

// The numbers are little-endian, as on every machine this runs on.
uint32_t u32(const std::string& s, size_t o) {
    uint32_t v;
    std::memcpy(&v, s.data() + o, 4);
    return v;
}
template <size_t N> std::string words(const uint32_t (&w)[N]) { return {reinterpret_cast<const char*>(w), sizeof w}; }
std::string packet(const std::string& data) {
    uint32_t header[3] = {kPacket, kHeader, static_cast<uint32_t>(data.size())};
    return words(header) + data;
}

// ---- web sockets (RFC 6455)
constexpr size_t kMaxMessage = 64u << 20;  // GameMaker's own limit

std::string webAnswerKey(const std::string& key) {
    const std::string text = key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    const std::string hex = sha1Hex(reinterpret_cast<const uint8_t*>(text.data()), text.size());
    uint8_t raw[21] = {};
    for (size_t i = 0; i < 20; i++) raw[i] = static_cast<uint8_t>(std::stoi(hex.substr(i * 2, 2), nullptr, 16));
    static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (size_t i = 0; i < 21; i += 3) {
        uint32_t v = raw[i] << 16 | raw[i + 1] << 8 | raw[i + 2];
        for (int shift = 18; shift >= 0; shift -= 6) out += digits[v >> shift & 63];
    }
    out.back() = '=';  // 20 bytes: the last one is padding
    return out;
}
// Clients mask what they send; the mask only has to vary.
std::string webFrame(const Socket& s, int opcode, const std::string& data) {
    static uint32_t mask = static_cast<uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    const bool client = s.server < 0;
    std::string f(1, static_cast<char>(0x80 | opcode));
    const size_t n = data.size();
    const int bit = client ? 0x80 : 0;
    if (n < 126) {
        f += static_cast<char>(bit | static_cast<int>(n));
    } else {
        const int bytes = n < 65536 ? 2 : 8;
        f += static_cast<char>(bit | (bytes == 2 ? 126 : 127));
        for (int i = bytes - 1; i >= 0; i--) f += static_cast<char>(static_cast<uint64_t>(n) >> (8 * i) & 0xFF);
    }
    if (!client) return f + data;
    mask = mask * 1664525u + 1013904223u;
    char key[4];
    std::memcpy(key, &mask, 4);
    f.append(key, 4);
    const size_t at = f.size();
    f += data;
    for (size_t i = 0; i < n; i++) f[at + i] = static_cast<char>(f[at + i] ^ key[i & 3]);
    return f;
}
// The value of a header of an HTTP request or answer.
std::string header(const std::string& http, const std::string& name) {
    auto lower = [](std::string t) {
        for (char& c : t) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return t;
    };
    size_t at = lower(http).find("\r\n" + lower(name) + ":");
    if (at == std::string::npos) return {};
    at = http.find_first_not_of(" \t", at + name.size() + 3);
    std::string v = http.substr(at, http.find("\r\n", at) - at);
    while (!v.empty() && (v.back() == ' ' || v.back() == '\t')) v.pop_back();
    return v;
}
constexpr char kWebKey[] = "Z21SdW5uZXIgd2Vic29ja2V0";  // ours: any 16 bytes will do
std::string webRequest(const std::string& path, const std::string& host) {
    return "GET " + path + " HTTP/1.1\r\nHost: " + host + "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
           "Sec-WebSocket-Key: " + std::string(kWebKey, 22) + "==\r\nSec-WebSocket-Version: 13\r\n\r\n";
}
// Takes the messages out of what has arrived; false when the other side doesn't keep to the protocol
// or has closed the connection.
bool webReceive(Socket& s) {
    if (!s.webOpen) {
        size_t end = s.wire.find("\r\n\r\n");
        if (end == std::string::npos) return s.wire.size() < 65536;
        std::string http = s.wire.substr(0, end + 2);
        s.wire.erase(0, end + 4);
        if (s.server >= 0) {
            std::string key = header(http, "Sec-WebSocket-Key");
            if (http.compare(0, 4, "GET ") != 0 || key.empty()) return false;
            s.out += "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                     "Sec-WebSocket-Accept: " + webAnswerKey(key) + "\r\n\r\n";
        } else if (http.compare(0, 12, "HTTP/1.1 101") != 0 ||
                   header(http, "Sec-WebSocket-Accept") != webAnswerKey(std::string(kWebKey, 22) + "==")) {
            return false;
        }
        s.webOpen = true;
        if (s.server >= 0 && !s.raw) s.out += webFrame(s, 2, std::string(kGreeting, sizeof kGreeting));
    }
    for (;;) {
        if (s.wire.size() < 2) return true;
        auto byte = [&](size_t i) { return static_cast<uint8_t>(s.wire[i]); };
        const bool last = byte(0) & 0x80, masked = byte(1) & 0x80;
        const int opcode = byte(0) & 15;
        uint64_t n = byte(1) & 127;
        size_t at = 2;
        if (n > 125) {
            const size_t bytes = n == 126 ? 2 : 8;
            if (s.wire.size() < at + bytes) return true;
            n = 0;
            for (size_t i = 0; i < bytes; i++) n = n << 8 | byte(at++);
        }
        if (n > kMaxMessage || n + s.part.data.size() > kMaxMessage) return false;
        if (s.wire.size() < at + (masked ? 4 : 0) + n) return true;
        std::string data = s.wire.substr(at + (masked ? 4 : 0), static_cast<size_t>(n));
        if (masked)
            for (size_t i = 0; i < data.size(); i++) data[i] = static_cast<char>(data[i] ^ s.wire[at + (i & 3)]);
        s.wire.erase(0, at + (masked ? 4 : 0) + static_cast<size_t>(n));
        if (opcode == 8) return false;  // closed
        if (opcode == 9) s.out += webFrame(s, 10, data);
        if (opcode > 2) continue;
        if (opcode) s.part = Socket::Message{{}, opcode == 1 ? SEND_TEXT : SEND_BINARY};
        s.part.data += data;
        if (last) s.messages.push_back(std::move(s.part)), s.part = Socket::Message();
    }
}
// Sends data the way the socket does.
void put(Socket& s, const std::string& data, int type = SEND_BINARY) {
    s.out += s.web ? webFrame(s, type == SEND_TEXT ? 1 : 2, data) : data;
}

void event(Runner& rt, int type, int id, const std::string& ip, int port,
           std::vector<std::pair<std::string, Value>> more = {}) {
    // A server's events have the server's port, and the other side's as "other_port".
    const Socket* s = at(id);
    if (s && s->server >= 0) more.push_back({"server", Value(static_cast<double>(s->server))});
    if (const Socket* server = s && s->server >= 0 ? at(s->server) : s && s->listening ? s : nullptr) {
        if (s->listening) more.push_back({"other_port", Value(static_cast<double>(port))});
        port = server->port;
    }
    std::vector<std::pair<std::string, Value>> fields = {{"type", Value(static_cast<double>(type))},
                                                         {"id", Value(static_cast<double>(id))},
                                                         {"ip", Value(gTypedRefs && s && s->type != SOCKET_UDP ? "::ffff:" + ip : ip)},
                                                         {"port", Value(static_cast<double>(port))}};
    for (auto& f : more) fields.push_back(std::move(f));
    rt.queueAsync(EV_NETWORKING, std::move(fields));
}
void dataEvent(Runner& rt, int id, const std::string& ip, int port, const std::string& data, int messageType = 0) {
    int b = bufferCreateWith(std::vector<uint8_t>(data.begin(), data.end()), 0, 1);  // buffer_fixed
    std::vector<std::pair<std::string, Value>> more = {{"buffer", refV(RefKind::Buffer, b)},
                                                       {"size", Value(static_cast<double>(data.size()))}};
    if (messageType) more.push_back({"message_type", Value(static_cast<double>(messageType))});
    event(rt, NET_DATA, id, ip, port, std::move(more));
    rt.temporaryBuffers.push_back(b);
}
// Passes on the packets (or, if the other side doesn't use the header, the bytes) that have arrived.
void deliver(Runner& rt, int id, Socket& s, std::string& in, const std::string& ip, int port,
             int messageType = 0) {
    while (!in.empty()) {
        if (s.raw) {
            dataEvent(rt, id, ip, port, in, messageType);
            in.clear();
            return;
        }
        if (in.size() < kHeader && s.type != SOCKET_UDP) return;
        if (in.size() < kHeader || u32(in, 0) != kPacket || u32(in, 4) != kHeader) {
            dataEvent(rt, id, ip, port, in, messageType);
            in.clear();
            return;
        }
        size_t size = u32(in, 8);
        if (in.size() - kHeader < size) return;  // the rest is still on its way
        dataEvent(rt, id, ip, port, in.substr(kHeader, size), messageType);
        in.erase(0, kHeader + size);
    }
}

void flush(Socket& s) {
    while (!s.out.empty()) {
        ssize_t n = send(s.fd, s.out.data(), s.out.size(), kSendFlags);
        if (n <= 0) return;
        s.out.erase(0, static_cast<size_t>(n));
    }
}
void connected(Runner& rt, int id, Socket& s, bool ok) {
    s.state = ok ? Socket::Open : Socket::Failed;
    if (!s.blocking) event(rt, NET_NON_BLOCKING_CONNECT, id, s.ip, s.port, {{"socket", Value(static_cast<double>(id))}, {"succeeded", Value(ok ? 1.0 : 0.0)}});
}
void clientArrived(Runner& rt, int id, Socket& s) {
    s.state = Socket::Open;
    event(rt, NET_CONNECT, s.server, s.ip, s.port, {{"socket", Value(static_cast<double>(id))}});
}

// The steps of getting to know each other; true when there may be more to do.
bool handshake(Runner& rt, int id, Socket& s) {
    switch (s.state) {
        case Socket::Greeting:  // the client waits for the server's first message
            if (s.in.size() < sizeof kGreeting) return false;
            if (std::memcmp(s.in.data(), kGreeting, sizeof kGreeting) != 0) {
                connected(rt, id, s, false);
                return false;
            }
            s.in.erase(0, sizeof kGreeting);
            put(s, words(kAnswer));
            s.state = Socket::Welcome;
            return true;
        case Socket::Answer:  // the server waits for the client's
            if (s.in.size() < sizeof kAnswer) return false;
            if (u32(s.in, 0) != kAnswer[0] || u32(s.in, 4) != kAnswer[1]) {
                s.state = Socket::Failed;
                return false;
            }
            s.in.erase(0, sizeof kAnswer);
            put(s, words(kWelcome));
            clientArrived(rt, id, s);
            return true;
        case Socket::Welcome:
            if (s.in.size() < sizeof kWelcome) return false;
            connected(rt, id, s, u32(s.in, 0) == kWelcome[0] && u32(s.in, 4) == kWelcome[1]);
            s.in.erase(0, sizeof kWelcome);
            return true;
        default: return false;
    }
}

void acceptClients(int id) {
    for (;;) {
        sockaddr_in a{};
        socklen_t len = sizeof a;
        int fd = accept(g_sockets[id]->fd, reinterpret_cast<sockaddr*>(&a), &len);
        if (fd < 0) return;
        int clients = 0;
        for (auto& s : g_sockets) clients += s && s->server == id;
        if (clients >= g_sockets[id]->maxClients) {
            close(fd);
            continue;
        }
        fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
        int on = 1;
        setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on);
#ifdef SO_NOSIGPIPE
        setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
#endif
        auto c = std::make_unique<Socket>();
        c->fd = fd;
        c->server = id;
        c->raw = g_sockets[id]->raw;
        c->type = g_sockets[id]->type;
        c->web = g_sockets[id]->web;
        c->ip = ipOf(a);
        c->port = ntohs(a.sin_port);
        c->state = Socket::Answer;
        if (!c->raw && !c->web) c->out.assign(kGreeting, sizeof kGreeting);
        add(std::move(c));
    }
}

void updateUdp(Runner& rt, int id, Socket& s) {
    std::string data(65536, '\0');
    for (;;) {
        sockaddr_in a{};
        socklen_t len = sizeof a;
        ssize_t n = recvfrom(s.fd, data.data(), data.size(), 0, reinterpret_cast<sockaddr*>(&a), &len);
        if (n < 0) return;
        std::string in = data.substr(0, static_cast<size_t>(n));
        deliver(rt, id, s, in, ipOf(a), ntohs(a.sin_port));
    }
}

void updateTcp(Runner& rt, int id, Socket& s) {
    if (s.state == Socket::Connecting) {
        pollfd p{s.fd, POLLOUT, 0};
        if (poll(&p, 1, 0) <= 0) return;
        int error = 0;
        socklen_t len = sizeof error;
        getsockopt(s.fd, SOL_SOCKET, SO_ERROR, &error, &len);
        if (error || (s.raw && !s.web)) connected(rt, id, s, !error);
        else s.state = Socket::Greeting;
        if (!error && s.web) s.out += s.request;
    }
    if (s.state == Socket::Answer && s.raw && !s.web) clientArrived(rt, id, s);
    if (s.state == Socket::Idle || s.state == Socket::Failed) return;
    bool ended = false;
    char buf[16384];
    for (;;) {
        ssize_t n = recv(s.fd, buf, sizeof buf, 0);
        if (n > 0) {
            (s.web ? s.wire : s.in).append(buf, static_cast<size_t>(n));
            continue;
        }
        ended = n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR);
        break;
    }
    if (s.web) {
        ended = !webReceive(s) || ended;
        if (s.webOpen && s.raw && s.state == Socket::Greeting) connected(rt, id, s, true);
        if (s.webOpen && s.raw && s.state == Socket::Answer) clientArrived(rt, id, s);
        for (Socket::Message& m : s.messages) {  // the handshake, then packets; raw: each as it is
            s.in += m.data;
            while (!s.raw && handshake(rt, id, s)) {}
            if (s.state == Socket::Open) deliver(rt, id, s, s.in, s.ip, s.port, m.type);
        }
        s.messages.clear();
    } else {
        while (handshake(rt, id, s)) {}
        if (s.state == Socket::Open) deliver(rt, id, s, s.in, s.ip, s.port);
    }
    flush(s);
    if (!ended) return;
    // Only servers hear of it; a client notices when it can't send any more.
    if (s.state == Socket::Open && s.server >= 0)
        event(rt, NET_DISCONNECT, s.server, s.ip, s.port, {{"socket", Value(static_cast<double>(id))}});
    else if (s.server < 0 && s.state != Socket::Open && s.state != Socket::Failed)
        connected(rt, id, s, false);
    s.state = Socket::Failed;
}

void updateSockets(Runner& rt) {
    for (size_t i = 0; i < g_sockets.size(); i++) {
        if (!g_sockets[i] || g_sockets[i]->fd < 0) continue;
        int id = static_cast<int>(i);
        if (g_sockets[i]->listening) {
            acceptClients(id);
            continue;
        }
        Socket& s = *g_sockets[i];
        if (s.type == SOCKET_UDP) updateUdp(rt, id, s);
        else updateTcp(rt, id, s);
        if (s.state == Socket::Failed && s.server >= 0) g_sockets[i].reset();  // a client that has left
    }
}

std::string bufferPart(Value* args, int argc, int buffer, int size) {
    const std::vector<uint8_t>* b = bufferBytes(argI(args, argc, buffer));
    size_t n = b ? std::min(b->size(), static_cast<size_t>(std::max(0, argI(args, argc, size)))) : 0;
    return n ? std::string(reinterpret_cast<const char*>(b->data()), n) : std::string();
}

int createServer(int type, int port, int maxClients, bool raw) {
    if (type != SOCKET_TCP && type != SOCKET_UDP && type != SOCKET_WS) return -1;
    auto s = std::make_unique<Socket>();
    s->type = type;
    s->raw = raw;
    s->web = type == SOCKET_WS;
    s->listening = type != SOCKET_UDP;
    s->maxClients = maxClients;
    s->port = port;
    s->fd = openSocket(type);
    if (s->fd < 0 || !bindTo(s->fd, port)) return -1;
    if (s->listening && listen(s->fd, 16) != 0) return -1;
    return add(std::move(s));
}

int connectSocket(Runner& rt, int id, std::string host, int port, bool raw, bool wait) {
    Socket* s = at(id);
    sockaddr_in a;
    if (!s || s->listening) return -1;
    if (s->web) {  // [ws://]host[:port][/path], a port given apart from it first
        bool secure = s->type == SOCKET_WSS || host.compare(0, 6, "wss://") == 0;
        if (size_t scheme = host.find("://"); scheme != std::string::npos) host.erase(0, scheme + 3);
        std::string path = "/";
        if (size_t slash = host.find('/'); slash != std::string::npos) path = host.substr(slash), host.erase(slash);
        if (size_t colon = host.rfind(':'); colon != std::string::npos && host.find(']') == std::string::npos) {
            if (!port) port = std::atoi(host.c_str() + colon + 1);
            host.erase(colon);
        }
        if (!port) port = secure ? 443 : 80;
        s->request = webRequest(path, port == 80 ? host : host + ":" + std::to_string(port));
        s->wire.clear();
        s->messages.clear();
        s->part = Socket::Message();
        s->webOpen = false;
        if (secure) {
            rt.log("network_connect: encrypted web sockets (wss://) aren't supported");
            s->ip = host, s->port = port, s->blocking = wait;
            connected(rt, id, *s, false);
            return wait ? -1 : id;
        }
    }
    bool found = resolve(host, port, a);
    s->raw = raw;
    s->ip = found ? ipOf(a) : host;
    s->port = port;
    s->blocking = wait;
    if (s->type == SOCKET_UDP) {
        if (!found || connect(s->fd, reinterpret_cast<sockaddr*>(&a), sizeof a) != 0) return -1;
        s->state = Socket::Open;
        return id;
    }
    if (s->state != Socket::Idle) {  // used before: start again
        close(s->fd);
        s->fd = openSocket(SOCKET_TCP);
        s->in.clear();
        s->out.clear();
    }
    s->state = Socket::Connecting;
    if (!found || (connect(s->fd, reinterpret_cast<sockaddr*>(&a), sizeof a) != 0 && errno != EINPROGRESS)) {
        connected(rt, id, *s, false);
        return wait ? -1 : id;
    }
    if (!wait) return id;
    // Every socket is looked after meanwhile: the server may be this game's own.
    auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(g_timeout);
    while (s->state != Socket::Open && s->state != Socket::Failed && std::chrono::steady_clock::now() < end) {
        updateSockets(rt);
        std::vector<pollfd> fds;
        for (auto& o : g_sockets)
            if (o && o->fd >= 0 && (o->listening || o->state != Socket::Idle))
                fds.push_back({o->fd, static_cast<short>(o->state == Socket::Connecting ? POLLOUT : POLLIN), 0});
        if (s->state != Socket::Open && s->state != Socket::Failed) poll(fds.data(), static_cast<nfds_t>(fds.size()), 20);
    }
    s->blocking = false;
    if (s->state == Socket::Open) return id;
    s->state = Socket::Failed;
    return -1;
}

int sendOn(int id, const std::string& data, int messageType = SEND_BINARY) {
    Socket* s = at(id);
    if (!s || s->listening || s->state != Socket::Open) return -1;
    if (s->type == SOCKET_UDP) return static_cast<int>(send(s->fd, data.data(), data.size(), kSendFlags));
    put(*s, data, messageType);
    flush(*s);
    return static_cast<int>(data.size());
}
int sendTo(int id, const std::string& host, int port, const std::string& data) {
    Socket* s = at(id);
    sockaddr_in a;
    if (!s || s->type != SOCKET_UDP || !resolve(host, port, a)) return -1;
    return static_cast<int>(sendto(s->fd, data.data(), data.size(), kSendFlags, reinterpret_cast<sockaddr*>(&a), sizeof a));
}

}  // namespace

static Value idValue(int id) { return Value(static_cast<double>(id)); }

GMFN(network_create_socket) {
    if (I(0) != SOCKET_TCP && I(0) != SOCKET_UDP && I(0) != SOCKET_WS && I(0) != SOCKET_WSS) return idValue(-1);
    auto s = std::make_unique<Socket>();
    s->type = I(0);
    s->web = I(0) >= SOCKET_WS;
    s->fd = openSocket(s->type);
    return idValue(s->fd < 0 ? -1 : add(std::move(s)));
}
GMFN(network_create_socket_ext) {  // (type, port): bound to the port
    int id = fn_network_create_socket(rt, self, other, argc, args).toInt();
    if (id >= 0 && !bindTo(g_sockets[id]->fd, I(1))) {
        g_sockets[id].reset();
        id = -1;
    }
    return idValue(id);
}
GMFN(network_create_server) { return idValue(createServer(I(0), I(1), I(2), false)); }
GMFN(network_create_server_raw) { return idValue(createServer(I(0), I(1), I(2), true)); }
GMFN(network_connect) { return idValue(connectSocket(rt, I(0), S(1), I(2), false, !g_nonBlocking)); }
GMFN(network_connect_raw) { return idValue(connectSocket(rt, I(0), S(1), I(2), true, !g_nonBlocking)); }
GMFN(network_connect_async) { return idValue(connectSocket(rt, I(0), S(1), I(2), false, false)); }
GMFN(network_connect_raw_async) { return idValue(connectSocket(rt, I(0), S(1), I(2), true, false)); }
GMFN(network_send_packet) {  // the bytes sent: with the header, but not on web sockets
    const std::string data = bufferPart(args, argc, 1, 2);
    const Socket* s = at(I(0));
    const bool web = s && s->web;
    const int sent = sendOn(I(0), packet(data));
    return idValue(web && sent >= 0 ? static_cast<int>(data.size()) : sent);
}
GMFN(network_send_raw) {  // (socket, buffer, size, [network_send_text for web sockets])
    return idValue(sendOn(I(0), bufferPart(args, argc, 1, 2), argc > 3 && I(3) == SEND_TEXT ? SEND_TEXT : SEND_BINARY));
}
GMFN(network_send_udp) { return idValue(sendTo(I(0), S(1), I(2), packet(bufferPart(args, argc, 3, 4)))); }
GMFN(network_send_udp_raw) { return idValue(sendTo(I(0), S(1), I(2), bufferPart(args, argc, 3, 4))); }
GMFN(network_send_broadcast) {  // (socket, port, buffer, size)
    return idValue(sendTo(I(0), "255.255.255.255", I(1), packet(bufferPart(args, argc, 2, 3))));
}
GMFN(network_destroy) {
    if (!at(I(0))) return Value();
    for (auto& s : g_sockets)
        if (s && s->server == I(0)) s.reset();
    g_sockets[I(0)].reset();
    return Value();
}
GMFN(network_resolve) {
    sockaddr_in a;
    return Value(resolve(S(0), 0, a) ? ipOf(a) : std::string());
}
GMFN(network_set_config) {
    if (I(0) == CONFIG_CONNECT_TIMEOUT) g_timeout = std::max(0, I(1));
    if (I(0) == CONFIG_NON_BLOCKING) g_nonBlocking = B(1);
    if (Socket* s = I(0) == CONFIG_AVOID_TIME_WAIT ? at(I(1)) : nullptr) {
        linger now{1, 0};
        setsockopt(s->fd, SOL_SOCKET, SO_LINGER, &now, sizeof now);
    }
    return Value();
}
GMFN(network_set_timeout) { GM_UNUSED_FN_ARGS; return Value(); }  // nothing waits, so nothing times out

void registerNetworkBuiltins(Runner& rt) {
    g_sockets.clear();  // the game before
    g_timeout = 4000;
    g_nonBlocking = false;
    rt.networkUpdate = [&rt] { updateSockets(rt); };
    GMREG(network_create_socket); GMREG(network_create_socket_ext); GMREG(network_create_server);
    GMREG(network_create_server_raw); GMREG(network_connect); GMREG(network_connect_raw);
    GMREG(network_connect_async); GMREG(network_connect_raw_async); GMREG(network_send_packet);
    GMREG(network_send_raw); GMREG(network_send_udp); GMREG(network_send_udp_raw); GMREG(network_send_broadcast);
    GMREG(network_destroy); GMREG(network_resolve); GMREG(network_set_config); GMREG(network_set_timeout);
}

#else

GMFN(network_failed) { GM_UNUSED_FN_ARGS; return Value(-1.0); }
void registerNetworkBuiltins(Runner& rt) {
    for (const char* n : {"network_create_socket", "network_create_socket_ext", "network_create_server",
                          "network_create_server_raw", "network_connect", "network_connect_raw",
                          "network_connect_async", "network_connect_raw_async", "network_send_packet",
                          "network_send_raw", "network_send_udp", "network_send_udp_raw", "network_send_broadcast",
                          "network_destroy", "network_resolve", "network_set_config", "network_set_timeout"})
        rt.vm.registerBuiltin(n, fn_network_failed);
}

#endif

}  // namespace gm
