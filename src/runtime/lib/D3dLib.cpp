// GameMaker: Studio 1's 3D functions (d3d_*): shapes, primitives, models, transformations,
// projections, and the 3D mode itself. Lighting is the draw_light_* functions of later versions.
// From GameMaker Studio 2 on, imported projects bring these along as scripts of their own.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>

#include "render/GL.h"
#include "runtime/Builtins.h"
#include "runtime/Graphics.h"
#include "runtime/Stores.h"

namespace gm {

#define G (*rt.gfx)

namespace {

enum { PR_POINTS = 1, PR_LINES, PR_LINESTRIP, PR_TRIANGLES, PR_TRIANGLESTRIP, PR_TRIANGLEFAN };

struct Vertex3 {
    float x, y, z, nx, ny, nz;
    uint32_t color;
    float u, v;
};
static_assert(sizeof(Vertex3) == 36, "drawn as it is");

const std::vector<Renderer::Attr>& layout() {
    static const std::vector<Renderer::Attr> attrs = {
        {1, 0, 3, gl::FLOAT, false, 0},            // position
        {3, 0, 3, gl::FLOAT, false, 12},           // normal
        {2, 0, 4, gl::UNSIGNED_BYTE, true, 24},    // colour
        {4, 0, 2, gl::FLOAT, false, 28},           // texture coordinates
    };
    return attrs;
}

// Strips and fans as separate lines and triangles, wound the same way.
void separate(int kind, const std::vector<Vertex3>& in, std::vector<Vertex3>& out) {
    if (kind == PR_LINESTRIP) {
        for (size_t i = 1; i < in.size(); i++) out.insert(out.end(), {in[i - 1], in[i]});
    } else if (kind == PR_TRIANGLESTRIP) {
        for (size_t i = 2; i < in.size(); i++)
            out.insert(out.end(), {in[i % 2 ? i - 1 : i - 2], in[i % 2 ? i - 2 : i - 1], in[i]});
    } else if (kind == PR_TRIANGLEFAN) {
        for (size_t i = 2; i < in.size(); i++) out.insert(out.end(), {in[0], in[i - 1], in[i]});
    } else {
        size_t each = kind == PR_LINES ? 2 : kind == PR_TRIANGLES ? 3 : 1;
        out.insert(out.end(), in.begin(), in.begin() + static_cast<long>(in.size() / each * each));
    }
}

// Texture coordinates of an image are 0..1 across it, wherever it is on its page.
void drawVertices(Runner& rt, uint32_t mode, std::vector<Vertex3>& v, double texture) {
    if (v.empty()) return;
    float uv[4];
    if (G.textureArea(texture, uv))
        for (Vertex3& p : v) p.u = uv[0] + p.u * uv[2], p.v = uv[1] + p.v * uv[3];
    G.drawVertexBuffer(mode, texture, reinterpret_cast<const uint8_t*>(v.data()), static_cast<int>(v.size()),
                       sizeof(Vertex3), layout());
}

// ---- models
struct Model {
    struct Entry {
        Vertex3 v;
        bool drawColor;  // no colour of its own: takes the one current when the model is drawn
    };
    std::vector<Entry> points, lines, triangles;
    int kind = 0;  // of the primitive under construction
    std::vector<Vertex3> open;
    std::vector<bool> openDrawColor;

    void begin(int k) {
        kind = k;
        open.clear();
        openDrawColor.clear();
    }
    void end() {
        // Vertices carry their number through separate(), to find their colour flag again.
        std::vector<Vertex3> numbered = open, out;
        for (size_t i = 0; i < numbered.size(); i++) numbered[i].color = static_cast<uint32_t>(i);
        separate(kind, numbered, out);
        auto& list = kind == PR_POINTS ? points : kind == PR_LINES || kind == PR_LINESTRIP ? lines : triangles;
        for (const Vertex3& v : out) list.push_back({open[v.color], openDrawColor[v.color]});
        begin(0);
    }
};
std::vector<std::unique_ptr<Model>> g_models;

Model* model(int id) {
    return id >= 0 && static_cast<size_t>(id) < g_models.size() ? g_models[id].get() : nullptr;
}

// ---- where shapes go: the screen, or a model
struct Sink {
    Runner& rt;
    Model* model;
    double texture;
    int kind = 0;
    std::vector<Vertex3> list;

    void begin(int k) {
        kind = k;
        if (model) model->begin(k);
        list.clear();
    }
    void add(double x, double y, double z, double nx, double ny, double nz, double u, double v) {
        Vertex3 p{float(x), float(y), float(z), float(nx), float(ny), float(nz), 0, float(u), float(v)};
        if (model) {
            model->open.push_back(p);
            model->openDrawColor.push_back(true);
        } else {
            p.color = packColor(G.color, G.alpha);
            list.push_back(p);
        }
    }
    void end() {
        if (model) {
            model->end();
            return;
        }
        std::vector<Vertex3> out;
        separate(kind, list, out);
        bool repeat = G.texRepeat;
        G.setTexRepeat(true);
        drawVertices(rt, gl::TRIANGLES, out, texture);
        G.setTexRepeat(repeat);
    }
};

struct Box {
    double x1, y1, z1, x2, y2, z2;
};

void block(Sink& s, const Box& b, double h, double v) {
    s.begin(PR_TRIANGLES);
    // Each side from its first corner on: along the texture's height, then its width.
    auto side = [&](const double (&c)[4][3], double nx, double ny, double nz, bool widthFirst) {
        const double uv[4][2] = {{0, 0}, {widthFirst ? h : 0, widthFirst ? 0 : v}, {h, v}, {widthFirst ? 0 : h, widthFirst ? v : 0}};
        for (int i : {0, 1, 2, 2, 3, 0}) s.add(c[i][0], c[i][1], c[i][2], nx, ny, nz, uv[i][0], uv[i][1]);
    };
    side({{b.x1, b.y1, b.z1}, {b.x1, b.y2, b.z1}, {b.x2, b.y2, b.z1}, {b.x2, b.y1, b.z1}}, 0, 0, -1, false);
    side({{b.x1, b.y1, b.z2}, {b.x2, b.y1, b.z2}, {b.x2, b.y2, b.z2}, {b.x1, b.y2, b.z2}}, 0, 0, 1, true);
    side({{b.x1, b.y2, b.z1}, {b.x1, b.y2, b.z2}, {b.x2, b.y2, b.z2}, {b.x2, b.y2, b.z1}}, 0, 1, 0, false);
    side({{b.x2, b.y2, b.z1}, {b.x2, b.y2, b.z2}, {b.x2, b.y1, b.z2}, {b.x2, b.y1, b.z1}}, 1, 0, 0, false);
    side({{b.x2, b.y1, b.z1}, {b.x2, b.y1, b.z2}, {b.x1, b.y1, b.z2}, {b.x1, b.y1, b.z1}}, 0, -1, 0, false);
    side({{b.x1, b.y1, b.z1}, {b.x1, b.y1, b.z2}, {b.x1, b.y2, b.z2}, {b.x1, b.y2, b.z1}}, -1, 0, 0, false);
    s.end();
}

int clampSteps(int steps) { return std::max(3, std::min(128, steps)); }

// The disc that closes a cylinder or cone at one end.
void lid(Sink& s, const Box& b, bool top, double v, int steps) {
    double mx = (b.x1 + b.x2) / 2, my = (b.y1 + b.y2) / 2, rx = (b.x2 - b.x1) / 2, ry = (b.y2 - b.y1) / 2;
    double z = top ? b.z2 : b.z1, nz = top ? 1 : -1;
    s.begin(PR_TRIANGLEFAN);
    s.add(mx, my, z, 0, 0, nz, 0, v);
    for (int i = 0; i <= steps; i++) {
        double a = (top ? i : steps - i) * 2.0 * M_PI / steps;
        s.add(mx + std::cos(a) * rx, my + std::sin(a) * ry, z, 0, 0, nz, 0, v);
    }
    s.end();
}

void cylinder(Sink& s, const Box& b, double h, double v, bool closed, int steps, bool cone) {
    steps = clampSteps(steps);
    double mx = (b.x1 + b.x2) / 2, my = (b.y1 + b.y2) / 2, rx = (b.x2 - b.x1) / 2, ry = (b.y2 - b.y1) / 2;
    if (closed && !cone) lid(s, b, true, v, steps);
    s.begin(PR_TRIANGLESTRIP);
    for (int i = 0; i <= steps; i++) {
        double a = i * 2.0 * M_PI / steps, c = std::cos(a), n = std::sin(a);
        if (cone) s.add(mx, my, b.z2, 0, 0, 1, h * i / steps, v);
        else s.add(mx + c * rx, my + n * ry, b.z2, c, n, 0, h * i / steps, v);
        s.add(mx + c * rx, my + n * ry, b.z1, c, n, 0, h * i / steps, 0);
    }
    s.end();
    if (closed) lid(s, b, false, 0, steps);
}

void ellipsoid(Sink& s, const Box& b, double h, double v, int steps) {
    steps = clampSteps(steps);
    int rows = (steps + 1) / 2;
    double mx = (b.x1 + b.x2) / 2, my = (b.y1 + b.y2) / 2, mz = (b.z1 + b.z2) / 2;
    double rx = (b.x2 - b.x1) / 2, ry = (b.y2 - b.y1) / 2, rz = (b.z2 - b.z1) / 2;
    for (int j = 0; j < rows; j++) {
        s.begin(PR_TRIANGLESTRIP);
        for (int i = 0; i <= steps; i++) {
            double a = i * 2.0 * M_PI / steps, c = std::cos(a), n = std::sin(a);
            for (int k = j; k <= j + 1; k++) {
                double up = std::cos(k * M_PI / rows), out = std::sin(k * M_PI / rows);
                s.add(mx + rx * out * c, my + ry * out * n, mz + rz * up, out * c, out * n, up, h * i / steps, k * v / rows);
            }
        }
        s.end();
    }
}

void wall(Sink& s, const Box& b, double h, double v) {
    double dx = b.x2 - b.x1, dy = b.y2 - b.y1, l = std::sqrt(dx * dx + dy * dy);
    if (l == 0) return;
    double nx = dy / l, ny = -dx / l;
    s.begin(PR_TRIANGLEFAN);
    s.add(b.x1, b.y1, b.z1, nx, ny, 0, 0, 0);
    s.add(b.x2, b.y2, b.z1, nx, ny, 0, h, 0);
    s.add(b.x2, b.y2, b.z2, nx, ny, 0, h, v);
    s.add(b.x1, b.y1, b.z2, nx, ny, 0, 0, v);
    s.end();
}

// A floor may slope along x.
void floorShape(Sink& s, const Box& b, double h, double v) {
    double dx = b.x2 - b.x1, dz = b.z2 - b.z1, l = std::sqrt(dx * dx + dz * dz);
    if (l == 0) return;
    double nx = -dz / l, nz = dx / l;
    s.begin(PR_TRIANGLEFAN);
    s.add(b.x1, b.y1, b.z1, nx, 0, nz, 0, 0);
    s.add(b.x1, b.y2, b.z1, nx, 0, nz, 0, v);
    s.add(b.x2, b.y2, b.z2, nx, 0, nz, h, v);
    s.add(b.x2, b.y1, b.z2, nx, 0, nz, h, 0);
    s.end();
}

// The primitive under construction (d3d_primitive_begin).
int g_primKind = 0;
double g_primTex = -1;
std::vector<Vertex3> g_prim;

// ---- matrices (rows one after the other, moves in 12-14; a point is a row: point * matrix)
using Mat = std::array<float, 16>;
std::vector<Mat> g_stack;

Mat identity() { return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; }
Mat multiply(const Mat& a, const Mat& b) {
    Mat r{};
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            for (int k = 0; k < 4; k++) r[i * 4 + j] += a[i * 4 + k] * b[k * 4 + j];
    return r;
}
Mat world(Runner& rt) {
    Mat m;
    std::copy(G.renderer().worldMatrix(), G.renderer().worldMatrix() + 16, m.begin());
    return m;
}
Value setWorld(Runner& rt, const Mat& m) {
    G.renderer().setWorld(m.data());
    return Value();
}
Value addWorld(Runner& rt, const Mat& m) { return setWorld(rt, multiply(world(rt), m)); }

Mat translation(double x, double y, double z) {
    Mat m = identity();
    m[12] = float(x), m[13] = float(y), m[14] = float(z);
    return m;
}
Mat scaling(double x, double y, double z) {
    Mat m = identity();
    m[0] = float(x), m[5] = float(y), m[10] = float(z);
    return m;
}
// Anticlockwise around the x (0), y (1) or z (2) axis.
Mat rotation(int axis, double degrees) {
    double a = degrees * M_PI / 180.0;
    float c = float(std::cos(a)), s = float(std::sin(a));
    Mat m = identity();
    if (axis == 0) m[5] = m[10] = c, m[6] = -s, m[9] = s;
    if (axis == 1) m[0] = m[10] = c, m[2] = s, m[8] = -s;
    if (axis == 2) m[0] = m[5] = c, m[1] = -s, m[4] = s;
    return m;
}
Mat rotationAround(double x, double y, double z, double degrees) {
    double l = std::sqrt(x * x + y * y + z * z);
    if (l == 0) return identity();
    x /= l, y /= l, z /= l;
    double a = -degrees * M_PI / 180.0, c = std::cos(a), s = std::sin(a), o = 1 - c;
    return {float(o * x * x + c), float(o * x * y + s * z), float(o * x * z - s * y), 0,
            float(o * x * y - s * z), float(o * y * y + c), float(o * y * z + s * x), 0,
            float(o * x * z + s * y), float(o * y * z - s * x), float(o * z * z + c), 0,
            0, 0, 0, 1};
}

bool matrixFrom(const Value& v, Mat& m) {
    GMArray* a = v.arr();
    if (!a || a->rows.empty() || a->rows[0].size() < 16) return false;
    for (int i = 0; i < 16; i++) m[i] = static_cast<float>(a->rows[0][i].num());
    return true;
}
Mat built(Runner& rt, const char* function, std::vector<Value> args) {
    Mat m = identity();
    matrixFrom(callBuiltin(rt, nullptr, nullptr, function, std::move(args)), m);
    return m;
}
Mat lookAt(Runner& rt, Value* args) { return built(rt, "matrix_build_lookat", std::vector<Value>(args, args + 9)); }

}  // namespace

// ---- 3D mode
GMFN(d3d_start) {
    bool before = G.mode3d;
    G.setMode3d(true);
    return boolV(before);
}
GMFN(d3d_end) {
    bool before = G.mode3d;
    G.setMode3d(false);
    return boolV(before);
}
GMFN(d3d_set_perspective) { G.perspective3d = B(0); return Value(); }  // of the views, from the next one on
GMFN(d3d_set_culling) { G.setCullMode(B(0) ? 2 : 0); return Value(); }
GMFN(d3d_set_shading) { return Value(); }  // flat or smooth: graphics chips have no such setting any more
// Where two-dimensional drawing is in depth; each instance starts at its own.
GMFN(d3d_set_depth) {
    G.drawZ = G.mode3d ? std::max(-16000.0, std::min(16000.0, D(0))) : 0;
    return Value();
}

// ---- projections
static Value project(Runner& rt, const Mat& view, const Mat& projection) {
    G.setViewProjection(view.data(), projection.data());
    return Value();
}
GMFN(d3d_set_projection) {  // (xfrom, yfrom, zfrom, xto, yto, zto, xup, yup, zup)
    if (argc < 9) return Value();
    Mat p;
    if (G.mode3d) std::copy(G.renderer().projMatrix(), G.renderer().projMatrix() + 16, p.begin());
    else p = built(rt, "matrix_build_projection_ortho", {Value(G.projWidth()), Value(G.projHeight()), Value(1.0), Value(32000.0)});
    return project(rt, lookAt(rt, args), p);
}
GMFN(d3d_set_projection_ext) {  // (... as above ..., angle, aspect, znear, zfar)
    if (argc < 13) return Value();
    return project(rt, lookAt(rt, args), built(rt, "matrix_build_projection_perspective_fov",
                                               {Value(-D(9)), Value(-D(10)), ARG(11), ARG(12)}));
}
static Mat fromAbove(Runner& rt, double x, double y, double w, double h, double angle, double z) {
    double a = -angle * M_PI / 180.0;
    Value v[9] = {Value(x + w / 2), Value(y + h / 2), Value(z), Value(x + w / 2), Value(y + h / 2), Value(0.0),
                  Value(std::sin(a)), Value(std::cos(a)), Value(0.0)};
    return lookAt(rt, v);
}
GMFN(d3d_set_projection_ortho) {  // (x, y, w, h, angle)
    return project(rt, fromAbove(rt, D(0), D(1), D(2), D(3), D(4), -16000),
                   built(rt, "matrix_build_projection_ortho", {ARG(2), ARG(3), Value(1.0), Value(32000.0)}));
}
GMFN(d3d_set_projection_perspective) {
    if (D(2) == 0) return Value();
    return project(rt, fromAbove(rt, D(0), D(1), D(2), D(3), D(4), -D(2)),
                   built(rt, "matrix_build_projection_perspective",
                         {Value(1.0), Value(-D(3) / D(2)), Value(1.0), Value(32000.0)}));
}

// ---- transformations
GMFN(d3d_transform_set_identity) { return setWorld(rt, identity()); }
GMFN(d3d_transform_set_translation) { return setWorld(rt, translation(D(0), D(1), D(2))); }
GMFN(d3d_transform_set_scaling) { return setWorld(rt, scaling(D(0), D(1), D(2))); }
GMFN(d3d_transform_set_rotation_x) { return setWorld(rt, rotation(0, D(0))); }
GMFN(d3d_transform_set_rotation_y) { return setWorld(rt, rotation(1, D(0))); }
GMFN(d3d_transform_set_rotation_z) { return setWorld(rt, rotation(2, D(0))); }
GMFN(d3d_transform_set_rotation_axis) { return setWorld(rt, rotationAround(D(0), D(1), D(2), D(3))); }
GMFN(d3d_transform_add_translation) { return addWorld(rt, translation(D(0), D(1), D(2))); }
GMFN(d3d_transform_add_scaling) { return addWorld(rt, scaling(D(0), D(1), D(2))); }
GMFN(d3d_transform_add_rotation_x) { return addWorld(rt, rotation(0, D(0))); }
GMFN(d3d_transform_add_rotation_y) { return addWorld(rt, rotation(1, D(0))); }
GMFN(d3d_transform_add_rotation_z) { return addWorld(rt, rotation(2, D(0))); }
GMFN(d3d_transform_add_rotation_axis) { return addWorld(rt, rotationAround(D(0), D(1), D(2), D(3))); }
GMFN(d3d_transform_stack_clear) { g_stack.clear(); return Value(); }
GMFN(d3d_transform_stack_empty) { return boolV(g_stack.empty()); }
GMFN(d3d_transform_stack_push) {
    if (g_stack.size() >= 100) return boolV(false);
    g_stack.push_back(world(rt));
    return boolV(true);
}
static Value fromStack(Runner& rt, bool use, bool drop) {
    if (g_stack.empty()) return boolV(false);
    if (use) setWorld(rt, g_stack.back());
    if (drop) g_stack.pop_back();
    return boolV(true);
}
GMFN(d3d_transform_stack_pop) { return fromStack(rt, true, true); }
GMFN(d3d_transform_stack_top) { return fromStack(rt, true, false); }
GMFN(d3d_transform_stack_discard) { return fromStack(rt, false, true); }
GMFN(d3d_transform_vertex) {  // where a point ends up: [x, y, z]
    Mat m = world(rt);
    float x = float(D(0)), y = float(D(1)), z = float(D(2));
    Value arr = Value::newArray();
    GMArray* a = arr.writableArray();
    for (int i = 0; i < 3; i++) a->set(i, Value(double(m[i] * x + m[4 + i] * y + m[8 + i] * z + m[12 + i])));
    return arr;
}

// ---- primitives
GMFN(d3d_primitive_begin) {
    g_primKind = I(0);
    g_primTex = -1;
    g_prim.clear();
    return Value();
}
GMFN(d3d_primitive_begin_texture) {
    fn_d3d_primitive_begin(rt, self, other, argc, args);
    g_primTex = texArg(ARG(1));
    return Value();
}
GMFN(d3d_primitive_end) {
    std::vector<Vertex3> out;
    separate(g_primKind, g_prim, out);
    bool lines = g_primKind == PR_LINES || g_primKind == PR_LINESTRIP;
    drawVertices(rt, g_primKind == PR_POINTS ? gl::POINTS : lines ? gl::LINES : gl::TRIANGLES, out, g_primTex);
    g_prim.clear();
    return Value();
}

// The vertex functions' arguments from `at` on: position, then a normal, texture coordinates and a
// colour, as the function's name says.
static Vertex3 vertexFrom(Runner& rt, Value* args, int argc, int at, bool normal, bool texture, bool color) {
    Vertex3 v{};
    auto next = [&] { return float(D(at++)); };
    v.x = next(), v.y = next(), v.z = next();
    if (normal) v.nx = next(), v.ny = next(), v.nz = next();
    if (texture) v.u = next(), v.v = next();
    v.color = color ? packColor(C(at), D(at + 1)) : packColor(G.color, G.alpha);
    return v;
}
#define VERTEX(name, normal, texture, color)                                                  \
    GMFN(d3d_##name) {                                                                        \
        g_prim.push_back(vertexFrom(rt, args, argc, 0, normal, texture, color));              \
        return Value();                                                                       \
    }                                                                                         \
    GMFN(d3d_model_##name) {                                                                  \
        if (Model* m = model(I(0))) {                                                         \
            m->open.push_back(vertexFrom(rt, args, argc, 1, normal, texture, color));         \
            m->openDrawColor.push_back(!(color));                                             \
        }                                                                                     \
        return Value();                                                                       \
    }
VERTEX(vertex, false, false, false)
VERTEX(vertex_color, false, false, true)
VERTEX(vertex_texture, false, true, false)
VERTEX(vertex_texture_color, false, true, true)
VERTEX(vertex_normal, true, false, false)
VERTEX(vertex_normal_color, true, false, true)
VERTEX(vertex_normal_texture, true, true, false)
VERTEX(vertex_normal_texture_color, true, true, true)
#undef VERTEX

// ---- shapes: (x1, y1, z1, x2, y2, z2, texture, hrepeat, vrepeat, ...) on the screen, and
// (model, x1, y1, z1, x2, y2, z2, hrepeat, vrepeat, ...) in a model
#define SHAPE(name, draw)                                                       \
    GMFN(d3d_draw_##name) {                                                     \
        Sink s{rt, nullptr, texArg(ARG(6)), 0, {}};                                  \
        const Box b{D(0), D(1), D(2), D(3), D(4), D(5)};                        \
        const double h = D(7), v = D(8);                                        \
        draw;                                                                   \
        return Value();                                                         \
    }                                                                           \
    GMFN(d3d_model_##name) {                                                    \
        Sink s{rt, model(I(0)), -1, 0, {}};                                      \
        if (!s.model) return Value();                                           \
        const Box b{D(1), D(2), D(3), D(4), D(5), D(6)};                        \
        const double h = D(7), v = D(8);                                        \
        draw;                                                                   \
        return Value();                                                         \
    }
SHAPE(block, block(s, b, h, v))
SHAPE(cylinder, cylinder(s, b, h, v, B(9), I(10), false))
SHAPE(cone, cylinder(s, b, h, v, B(9), I(10), true))
SHAPE(ellipsoid, ellipsoid(s, b, h, v, I(9)))
SHAPE(wall, wall(s, b, h, v))
SHAPE(floor, floorShape(s, b, h, v))
#undef SHAPE

// ---- models
GMFN(d3d_model_create) {
    size_t id = 0;
    while (id < g_models.size() && g_models[id]) id++;
    if (id == g_models.size()) g_models.emplace_back();
    g_models[id] = std::make_unique<Model>();
    return Value(static_cast<double>(id));
}
GMFN(d3d_model_destroy) {
    if (model(I(0))) g_models[I(0)].reset();
    return Value();
}
GMFN(d3d_model_clear) {
    if (Model* m = model(I(0))) *m = Model();
    return Value();
}
GMFN(d3d_model_primitive_begin) {
    if (Model* m = model(I(0))) m->begin(I(1));
    return Value();
}
GMFN(d3d_model_primitive_end) {
    if (Model* m = model(I(0))) m->end();
    return Value();
}
GMFN(d3d_model_draw) {  // (model, x, y, z, texture)
    Model* m = model(I(0));
    if (!m) return Value();
    Mat before = world(rt);
    setWorld(rt, multiply(translation(D(1), D(2), D(3)), before));
    bool repeat = G.texRepeat;
    G.setTexRepeat(true);
    const uint32_t color = packColor(G.color, G.alpha);
    auto draw = [&](const std::vector<Model::Entry>& list, uint32_t mode) {
        std::vector<Vertex3> v;
        v.reserve(list.size());
        for (const Model::Entry& e : list) {
            v.push_back(e.v);
            if (e.drawColor) v.back().color = color;
        }
        drawVertices(rt, mode, v, texArg(ARG(4)));
    };
    draw(m->triangles, gl::TRIANGLES);
    draw(m->lines, gl::LINES);
    draw(m->points, gl::POINTS);
    G.setTexRepeat(repeat);
    setWorld(rt, before);
    return Value();
}

// Model files are text: "100", the number of lines that follow, and those lines: what to add to the
// model (one of these) and always ten numbers for it.
enum {
    MF_BEGIN, MF_END, MF_VERTEX, MF_VERTEX_COLOR, MF_TEXTURE, MF_TEXTURE_COLOR, MF_NORMAL, MF_NORMAL_COLOR,
    MF_NORMAL_TEXTURE, MF_NORMAL_TEXTURE_COLOR, MF_BLOCK, MF_CYLINDER, MF_CONE, MF_ELLIPSOID, MF_WALL, MF_FLOOR
};
GMFN(d3d_model_save) {  // (model, file)
    Model* m = model(I(0));
    if (!m) return Value();
    std::ofstream f(rt.files->writePath(S(1)), std::ios::binary);
    if (!f) return Value(-1.0);
    size_t count = 0;
    for (auto* list : {&m->points, &m->lines, &m->triangles})
        if (!list->empty()) count += list->size() + 2;
    f << "100\r\n" << count << "\r\n";
    auto line = [&](int kind, std::array<double, 10> n) {
        f << kind;
        char text[64];
        for (double d : n) {
            snprintf(text, sizeof text, " %15.4f", d);
            f << text;
        }
        f << "\r\n";
    };
    auto save = [&](const std::vector<Model::Entry>& list, int kind) {
        if (list.empty()) return;
        line(MF_BEGIN, {double(kind)});
        for (const Model::Entry& e : list) {
            Vertex3 v = e.v;
            if (e.drawColor) v.color = packColor(G.color, G.alpha);
            line(MF_NORMAL_TEXTURE_COLOR, {v.x, v.y, v.z, v.nx, v.ny, v.nz, v.u, v.v, double(v.color & 0xFFFFFF),
                                           (v.color >> 24) / 255.0});
        }
        line(MF_END, {});
    };
    save(m->points, PR_POINTS);
    save(m->lines, PR_LINES);
    save(m->triangles, PR_TRIANGLES);
    return Value();
}
GMFN(d3d_model_load) {  // (model, file)
    Model* m = model(I(0));
    std::ifstream f(rt.files->readPath(S(1)), std::ios::binary);
    std::string text;
    if (!m || !f || !std::getline(f, text) || std::atoi(text.c_str()) != 100) return Value(-1.0);
    *m = Model();
    std::getline(f, text);
    for (long left = std::atol(text.c_str()); left > 0 && std::getline(f, text); left--) {
        const char* p = text.c_str();
        double n[11] = {};
        for (double& d : n) {
            char* end;
            d = std::strtod(p, &end);
            if (end == p) break;
            p = end;
        }
        const double* a = n + 1;
        const Box b{a[0], a[1], a[2], a[3], a[4], a[5]};
        Sink s{rt, m, -1, 0, {}};
        auto vertex = [&](const double* normal, const double* uv, const double* color) {
            Vertex3 v{float(a[0]), float(a[1]), float(a[2]), 0, 0, 0, packColor(G.color, G.alpha), 0, 0};
            if (normal) v.nx = float(normal[0]), v.ny = float(normal[1]), v.nz = float(normal[2]);
            if (uv) v.u = float(uv[0]), v.v = float(uv[1]);
            if (color) v.color = packColor(static_cast<uint32_t>(std::llround(color[0])) & 0xFFFFFF, color[1]);
            m->open.push_back(v);
            m->openDrawColor.push_back(!color);
        };
        switch (static_cast<int>(std::lround(n[0]))) {
            case MF_BEGIN: m->begin(static_cast<int>(std::lround(a[0]))); break;
            case MF_END: m->end(); break;
            case MF_VERTEX: vertex(nullptr, nullptr, nullptr); break;
            case MF_VERTEX_COLOR: vertex(nullptr, nullptr, a + 3); break;
            case MF_TEXTURE: vertex(nullptr, a + 3, nullptr); break;
            case MF_TEXTURE_COLOR: vertex(nullptr, a + 3, a + 5); break;
            case MF_NORMAL: vertex(a + 3, nullptr, nullptr); break;
            case MF_NORMAL_COLOR: vertex(a + 3, nullptr, a + 6); break;
            case MF_NORMAL_TEXTURE: vertex(a + 3, a + 6, nullptr); break;
            case MF_NORMAL_TEXTURE_COLOR: vertex(a + 3, a + 6, a + 8); break;
            case MF_BLOCK: block(s, b, a[6], a[7]); break;
            case MF_CYLINDER: case MF_CONE:
                cylinder(s, b, a[6], a[7], a[8] >= 0.5, static_cast<int>(std::lround(a[9])), std::lround(n[0]) == MF_CONE);
                break;
            case MF_ELLIPSOID: ellipsoid(s, b, a[6], a[7], static_cast<int>(std::lround(a[8]))); break;
            case MF_WALL: wall(s, b, a[6], a[7]); break;
            case MF_FLOOR: floorShape(s, b, a[6], a[7]); break;
            default: break;
        }
    }
    return Value();
}

// After the libraries the lights and depth settings are in.
void registerD3dBuiltins(Runner& rt) {
    g_models.clear();
    g_stack.clear();
    g_prim.clear();
    GMREG(d3d_start); GMREG(d3d_end); GMREG(d3d_set_perspective); GMREG(d3d_set_culling); GMREG(d3d_set_shading);
    GMREG(d3d_set_depth);
    static constexpr std::pair<const char*, const char*> kSame[] = {
        {"d3d_set_hidden", "gpu_set_ztestenable"}, {"d3d_set_zwriteenable", "gpu_set_zwriteenable"},
        {"d3d_set_fog", "gpu_set_fog"}, {"d3d_set_lighting", "draw_set_lighting"},
        {"d3d_light_define_ambient", "draw_light_define_ambient"},
        {"d3d_light_define_direction", "draw_light_define_direction"},
        {"d3d_light_define_point", "draw_light_define_point"}, {"d3d_light_enable", "draw_light_enable"},
    };
    for (auto [name, same] : kSame)
        rt.vm.registerBuiltin(name, rt.vm.findBuiltin(same));
    GMREG(d3d_set_projection); GMREG(d3d_set_projection_ext); GMREG(d3d_set_projection_ortho);
    GMREG(d3d_set_projection_perspective);
    GMREG(d3d_transform_set_identity); GMREG(d3d_transform_set_translation); GMREG(d3d_transform_set_scaling);
    GMREG(d3d_transform_set_rotation_x); GMREG(d3d_transform_set_rotation_y); GMREG(d3d_transform_set_rotation_z);
    GMREG(d3d_transform_set_rotation_axis); GMREG(d3d_transform_add_translation); GMREG(d3d_transform_add_scaling);
    GMREG(d3d_transform_add_rotation_x); GMREG(d3d_transform_add_rotation_y); GMREG(d3d_transform_add_rotation_z);
    GMREG(d3d_transform_add_rotation_axis); GMREG(d3d_transform_stack_clear); GMREG(d3d_transform_stack_empty);
    GMREG(d3d_transform_stack_push); GMREG(d3d_transform_stack_pop); GMREG(d3d_transform_stack_top);
    GMREG(d3d_transform_stack_discard); GMREG(d3d_transform_vertex);
    GMREG(d3d_primitive_begin); GMREG(d3d_primitive_begin_texture); GMREG(d3d_primitive_end);
#define VERTEX(name) GMREG(d3d_##name); GMREG(d3d_model_##name)
#define VERTEX_COLOR(name) \
    VERTEX(name##_color); GMALIAS(d3d_##name##_colour, d3d_##name##_color); \
    GMALIAS(d3d_model_##name##_colour, d3d_model_##name##_color)
    VERTEX(vertex); VERTEX_COLOR(vertex); VERTEX(vertex_texture); VERTEX_COLOR(vertex_texture);
    VERTEX(vertex_normal); VERTEX_COLOR(vertex_normal); VERTEX(vertex_normal_texture);
    VERTEX_COLOR(vertex_normal_texture);
#undef VERTEX_COLOR
#undef VERTEX
    GMREG(d3d_draw_block); GMREG(d3d_draw_cylinder); GMREG(d3d_draw_cone); GMREG(d3d_draw_ellipsoid);
    GMREG(d3d_draw_wall); GMREG(d3d_draw_floor);
    GMREG(d3d_model_block); GMREG(d3d_model_cylinder); GMREG(d3d_model_cone); GMREG(d3d_model_ellipsoid);
    GMREG(d3d_model_wall); GMREG(d3d_model_floor);
    GMREG(d3d_model_create); GMREG(d3d_model_destroy); GMREG(d3d_model_clear); GMREG(d3d_model_draw);
    GMREG(d3d_model_primitive_begin); GMREG(d3d_model_primitive_end); GMREG(d3d_model_save); GMREG(d3d_model_load);
}

}  // namespace gm
