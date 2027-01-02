// Bounding boxes, collisions with instances and tile maps, and path following.
//
// Collisions follow YoYo's runner (yyInstance.js, yySprite.js, Function_Instance.js). There are two
// sets of rules: up to GameMaker 2022.1, and in later games with the "collision compatibility mode"
// option, bounding boxes are rounded to whole pixels with the right and bottom edge inside the box;
// otherwise boxes are fractional, right and bottom are where they end, and two boxes meet when they
// share a pixel's centre. Until GameMaker 2024.4 points and lines were rounded to whole
// pixels, and shapes that only touch a turned box missed it ("fine" below: the way since then).
#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "Graphics.h"
#include "Runner.h"

namespace gm {

int32_t Runner::maskSprite(const Instance* inst) const {
    int32_t s = inst->mask >= 0 ? inst->mask : inst->sprite;
    if (s < 0 || static_cast<size_t>(s) >= dw.sprites.size()) return -1;
    return s;
}

int Runner::imageNumber(const Instance* inst) const {
    if (inst->sprite < 0 || static_cast<size_t>(inst->sprite) >= dw.sprites.size()) return 0;
    if (dw.sprites[inst->sprite].skeleton >= 0) {  // a skeleton: the frames of its animation
        Runner& self = const_cast<Runner&>(*this);
        if (isSkeletonSprite(self, inst->sprite)) return skeletonFrameCount(self, inst);
    }
    return static_cast<int>(dw.sprites[inst->sprite].frames.size());
}

namespace {

constexpr double kPi = 3.14159265358979323846;

// Where instances look a pixel up across: just before its centre, which decides at edges that fall
// right on one. (Down, it is the centre.)
constexpr double kCentre = 0.49999;

double roundEven(double v) { return std::nearbyint(v); }  // GameMaker's round()

struct Point {
    double x, y;
};
struct Box {
    double left, top, right, bottom;
};

// The collision box of a nine-slice sprite drawn at a scale: its corners keep their size.
Box nineSliceBox(const Sprite& sp, double xscale, double yscale) {
    const NineSlice& n = sp.nineSlice;
    auto axis = [](double lo, double hi, double size, double origin, double scale, double first, double last,
                   double& outLo, double& outHi) {
        double a = std::fabs(scale), total = size * a;
        if (lo == 0 && hi == size) {
            outLo = 0;
            outHi = total;
        } else {
            double origMid = size - last - first, mid;
            double f = first, l = last;
            if (total < f) f = total, mid = 0, l = 0;
            else if (total < f + l) mid = 0, l = total - f;
            else mid = total - (f + l);
            auto map = [&](double v) {
                if (v <= first) return v;
                if (v >= size - last) return f + mid + (v - (size - last));
                return f + mid * ((v - first) / origMid);
            };
            outLo = std::min(map(lo), total);
            outHi = std::min(map(hi), total);
        }
        outLo -= origin * a;
        outHi -= origin * a;
        if (scale < 0) {
            outLo = -outLo;
            outHi = -outHi;
        }
        if (outLo > outHi) std::swap(outLo, outHi);
    };
    Box b{};
    axis(sp.marginLeft, sp.marginRight + 1, sp.width, sp.originX, xscale, n.left, n.right, b.left, b.right);
    axis(sp.marginTop, sp.marginBottom + 1, sp.height, sp.originY, yscale, n.top, n.bottom, b.top, b.bottom);
    return b;
}

// The scaled, unrotated box around the origin; the edges may be swapped (negative scales).
Box scaledBox(const Sprite& sp, double xs, double ys) {
    if (sp.nineSlice.enabled) return nineSliceBox(sp, xs, ys);
    return {xs * (sp.marginLeft - sp.originX), ys * (sp.marginTop - sp.originY),
            xs * (sp.marginRight + 1 - sp.originX), ys * (sp.marginBottom + 1 - sp.originY)};
}

// How a sprite collides: with its box, its mask (or the box turned pixel by pixel), or its turned box.
enum class ColKind { Box, Precise, RotatedBox };
ColKind kindOf(const DataWin& dw, const Sprite& sp) {
    if (sp.skeleton >= 0) return ColKind::Box;
    if (!dw.gen.gms2) return sp.masks.empty() ? ColKind::Box : ColKind::Precise;
    return sp.colKind == 1 ? ColKind::Precise : sp.colKind == 2 ? ColKind::RotatedBox : ColKind::Box;
}

const uint8_t* maskOf(const Sprite& sp, double imageIndex) {
    int n = static_cast<int>(sp.masks.size());
    if (!n) return nullptr;
    int f = static_cast<int>(std::floor(imageIndex)) % n;
    return sp.masks[static_cast<size_t>(f < 0 ? f + n : f)];
}

// Where a point of a scaled nine-slice sprite lies in the sprite; false in a hidden part.
bool nineSlicePoint(const Sprite& sp, double& u, double& v, double sx, double sy) {
    const NineSlice& n = sp.nineSlice;
    sx = std::fabs(sx);
    sy = std::fabs(sy);
    double w = sp.width, h = sp.height;
    double l = n.left / sx, r = n.right / sx, t = n.top / sy, b = n.bottom / sy;
    double midW = w - n.right - n.left, midH = h - n.bottom - n.top;
    double sMidW = w - r - l, sMidH = h - b - t;
    int cx = u < l ? 0 : u >= w - r ? 2 : 1, cy = v < t ? 0 : v >= h - b ? 2 : 1;
    enum { Stretch, Repeat, Mirror, BlankRepeat, Hide };
    int mode = -1;  // modes: left, top, right, bottom, centre
    if (cy == 0 && cx == 1) mode = n.modes[1];
    else if (cy == 1) mode = n.modes[cx == 0 ? 0 : cx == 1 ? 4 : 2];
    else if (cy == 2 && cx == 1) mode = n.modes[3];
    if (mode == Hide) return false;
    auto axis = [&](double& p, int part, double size, double first, double scaledFirst, double last, double mid,
                    double scaledMid, double scale) {
        (void)last;
        if (part == 0) {
            p *= scale;
        } else if (part == 2) {
            p = size - ((size - p) - std::min(scaledMid, 0.0)) * scale;
        } else if (mode == Stretch) {
            p = first + mid * (scaledMid > 0 ? (p - scaledFirst) / scaledMid : 0);
        } else {
            p = (p - scaledFirst) * scale;
            int repeat = scale > 1 && mid > 0 ? static_cast<int>(p / mid) : 0;
            if (repeat > 0) {
                if (mode == BlankRepeat) return false;
                p -= repeat * mid;
                if (mode == Mirror && (repeat & 1)) p = mid - p;
            }
            p += first;
        }
        return true;
    };
    return axis(u, cx, w, n.left, l, n.right, midW, sMidW, sx) && axis(v, cy, h, n.top, t, n.bottom, midH, sMidH, sy);
}

// Whether the mask is set at a point of the sprite; a sprite without one is solid all over.
bool maskSet(const Sprite& sp, const uint8_t* mask, double u, double v, double sx = 1, double sy = 1) {
    if (!mask) return true;
    if (sp.nineSlice.enabled && !nineSlicePoint(sp, u, v, sx, sy)) return false;
    int x = static_cast<int>(std::floor(u)), y = static_cast<int>(std::floor(v));
    if (x < sp.marginLeft || x > sp.marginRight || y < sp.marginTop || y > sp.marginBottom) return false;
    if (x < 0 || y < 0 || x >= static_cast<int>(sp.width) || y >= static_cast<int>(sp.height)) return false;
    size_t stride = (sp.width + 7) / 8;
    return (mask[static_cast<size_t>(y) * stride + static_cast<size_t>(x / 8)] >> (7 - (x & 7))) & 1;
}

// An instance's sprite placed in the room: room points to sprite points.
struct Placed {
    const Sprite& sp;
    const uint8_t* mask;
    // (In single precision, as GameMaker's: it decides which side of a pixel's edge a point is on.)
    float x, y, xs, ys, cc = 1, ss = 0;
    bool turned;
    Placed(const Sprite& s, const Instance* inst, double px, double py)
        : sp(s), mask(maskOf(s, inst->imageIndex)), x(static_cast<float>(px)), y(static_cast<float>(py)),
          xs(static_cast<float>(inst->imageXscale)), ys(static_cast<float>(inst->imageYscale)),
          turned(std::fabs(inst->imageAngle) > 1e-5) {
        if (turned) {
            float angle = static_cast<float>(-inst->imageAngle * kPi / 180.0);
            ss = std::sin(angle);
            cc = std::cos(angle);
        }
    }
    Point toSprite(double px, double py) const {
        float dx = static_cast<float>(px) - x, dy = static_cast<float>(py) - y;
        if (turned) return {static_cast<double>((cc * dx + ss * dy) / xs + sp.originX), static_cast<double>((cc * dy - ss * dx) / ys + sp.originY)};
        return {static_cast<double>(dx / xs + sp.originX), static_cast<double>(dy / ys + sp.originY)};
    }
    // The same for instance collisions since the "fine" shapes, which multiply and, between upright
    // sprites, add up along a row (from `from` to its pixel n): it shows where a scaled sprite's
    // pixels end.
    Point toSpriteBy(double px, double py) const {
        float dx = static_cast<float>(px) - x, dy = static_cast<float>(py) - y, bx = 1.0f / xs, by = 1.0f / ys;
        if (turned) return {static_cast<double>((cc * dx + ss * dy) * bx + sp.originX), static_cast<double>((cc * dy - ss * dx) * by + sp.originY)};
        return {static_cast<double>(dx * bx + sp.originX), static_cast<double>(dy * by + sp.originY)};
    }
    float along(double from) const { return (static_cast<float>(from) - x) * (1.0f / xs) + sp.originX; }
    bool inImage(const Point& p) const {
        return p.x >= 0 && p.y >= 0 && p.x < sp.width && p.y < sp.height;
    }
    bool inBox(const Point& p) const {
        if (sp.nineSlice.enabled) return inImage(p);
        return p.x >= sp.marginLeft && p.x < sp.marginRight + 1.0 && p.y >= sp.marginTop && p.y < sp.marginBottom + 1.0;
    }
    bool set(const Point& p) const { return maskSet(sp, mask, p.x, p.y, xs, ys); }
};

// ---- turned boxes: the separating axis test

struct Range {
    double min, max;
};
Range project(const Point* pts, int n, const Point& axis) {
    auto along = [&](const Point& p) {
        return static_cast<float>(p.x) * static_cast<float>(axis.x) + static_cast<float>(p.y) * static_cast<float>(axis.y);
    };
    double v = along(pts[0]);
    Range r{v, v};
    for (int i = 1; i < n; i++) {
        v = along(pts[i]);
        r.min = std::min(r.min, v);
        r.max = std::max(r.max, v);
    }
    return r;
}
Point axisOf(const Point& a, const Point& b) {
    double x = b.x - a.x, y = b.y - a.y, len = std::sqrt(x * x + y * y);
    return {-y / len, x / len};
}
bool gapOn(const Point& axis, const Point* a, int na, const Point* b, int nb, bool exact) {
    Range p = project(a, na, axis), q = project(b, nb, axis);
    return exact ? p.max < q.min || q.max < p.min : p.max <= q.min || q.max <= p.min;
}
void corners(const Sprite& sp, const Instance* inst, double x, double y, bool exact, Point (&out)[4]) {
    Box b = scaledBox(sp, inst->imageXscale, inst->imageYscale);
    if (!exact) x -= 0.5, y -= 0.5;
    float angle = static_cast<float>(-inst->imageAngle * kPi / 180.0);
    double cc = std::cos(angle), ss = std::sin(angle);
    auto at = [&](double px, double py) { return Point{x + cc * px - ss * py, y + cc * py + ss * px}; };
    out[0] = at(b.left, b.top);
    out[1] = at(b.right, b.top);
    out[2] = at(b.right, b.bottom);
    out[3] = at(b.left, b.bottom);
}
bool boxesTouch(const Point (&a)[4], const Point (&b)[4], bool exact) {
    for (int i = 0; i < 2; i++)
        if (gapOn(axisOf(a[i], a[i + 1]), a, 4, b, 4, exact) || gapOn(axisOf(b[i], b[i + 1]), a, 4, b, 4, exact)) return false;
    return true;
}

bool samePixelCentres(double lo, double hi) { return std::floor(lo + 0.5) == std::floor(hi + 0.5); }

}  // namespace

Runner::BBox Runner::bboxAt(const Instance* inst, double x, double y, bool exact) const {
    int32_t s = maskSprite(inst);
    if (s < 0) return {x, y, x, y, false};
    const bool rounded = !exact && !dw.gen.exactCollisions;
    Box b = scaledBox(dw.sprites[s], inst->imageXscale, inst->imageYscale);
    if (inst->imageAngle == 0) {
        double l = x + b.left, t = y + b.top, r, bt;
        if (rounded) {
            l = roundEven(l);
            t = roundEven(t);
            r = roundEven(l + (b.right - b.left));
            bt = roundEven(t + (b.bottom - b.top));
        } else {
            r = l + (b.right - b.left);
            bt = t + (b.bottom - b.top);
        }
        if (l > r) std::swap(l, r);
        if (t > bt) std::swap(t, bt);
        if (rounded) return {l, t, r - 1, bt - 1, true};
        return {l, t, r, bt, true};
    }
    double cc = std::cos(inst->imageAngle * kPi / 180.0), ss = std::sin(inst->imageAngle * kPi / 180.0);
    auto ordered = [](double p, double q) { return Range{std::min(p, q), std::max(p, q)}; };
    Range cx = ordered(cc * b.left, cc * b.right), sy = ordered(ss * b.top, ss * b.bottom);
    Range cy = ordered(cc * b.top, cc * b.bottom), sx = ordered(ss * b.left, ss * b.right);
    double l = x + cx.min + sy.min, r = x + cx.max + sy.max, t = y + cy.min - sx.max, bt = y + cy.max - sx.min;
    if (rounded)
        return {std::floor(l + 0.5), std::floor(t + 0.5), std::floor(r - 0.5), std::floor(bt - 0.5), true};
    auto single = [](double v) { return static_cast<double>(static_cast<float>(v)); };
    return {single(l), single(t), single(r), single(bt), true};
}

static void boxNeeded(const Instance* inst, double x, double y) { inst->boxX = x, inst->boxY = y; }
Runner::BBox Runner::bbox(const Instance* inst) const {
    boxNeeded(inst, inst->x, inst->y);
    return bboxAt(inst, inst->x, inst->y);
}

bool Runner::instancesCollide(const Instance* a, double ax, double ay, const Instance* b) const {
    int32_t sa = maskSprite(a), sb = maskSprite(b);
    if (sa < 0 || sb < 0) return false;
    const bool exact = dw.gen.exactCollisions;
    const double edge = exact ? 0 : 1;  // rounded boxes include their right and bottom pixels
    BBox A = bboxAt(a, ax, ay), B = bbox(b);
    boxNeeded(a, ax, ay);
    if (A.left >= B.right + edge || A.right + edge <= B.left || A.top >= B.bottom + edge || A.bottom + edge <= B.top)
        return false;
    const Sprite &pa = dw.sprites[sa], &pb = dw.sprites[sb];
    ColKind ka = kindOf(dw, pa), kb = kindOf(dw, pb);
    if (ka == ColKind::RotatedBox || kb == ColKind::RotatedBox) {
        Point ca[4], cb[4];
        corners(pa, a, ax, ay, exact, ca);
        corners(pb, b, b->x, b->y, exact, cb);
        if (!boxesTouch(ca, cb, exact)) return false;
    }
    double l = std::max(A.left, B.left), r = std::min(A.right, B.right);
    double t = std::max(A.top, B.top), bt = std::min(A.bottom, B.bottom);
    if (exact ? ka != ColKind::Precise && kb != ColKind::Precise : ka == ColKind::Box && kb == ColKind::Box)
        return !exact || !(samePixelCentres(l, r) || samePixelCentres(t, bt));
    if (pa.frames.empty() || pb.frames.empty()) return false;
    if (exact) {
        Placed ia(pa, a, ax, ay), ib(pb, b, b->x, b->y);
        const bool upright = !ia.turned && !ib.turned, divides = dw.gen.wholePixelShapes;
        const double from = std::floor(l) + kCentre;
        float ua = ia.along(from), ub = ib.along(from);
        for (double x = from; x < r; x += 1, ua += 1.0f / ia.xs, ub += 1.0f / ib.xs)
            for (double y = std::floor(t) + 0.5; y < bt; y += 1) {
                Point p = divides ? ia.toSprite(x, y) : ia.toSpriteBy(x, y);
                Point q = divides ? ib.toSprite(x, y) : ib.toSpriteBy(x, y);
                if (upright) p.x = ua, q.x = ub;
                if (!ia.inBox(p) || (ka == ColKind::Precise && !ia.set(p))) continue;
                if (!ib.inBox(q) || (kb == ColKind::Precise && !ib.set(q))) continue;
                return true;
            }
        return false;
    }
    Placed ia(pa, a, roundEven(ax), roundEven(ay)), ib(pb, b, roundEven(b->x), roundEven(b->y));
    for (double x = l; x <= r; x += 1)
        for (double y = t; y <= bt; y += 1) {
            Point p = ia.toSprite(x, y);
            if (!ia.inImage(p) || !ia.set(p)) continue;
            Point q = ib.toSprite(x, y);
            if (!ib.inImage(q) || !ib.set(q)) continue;
            return true;
        }
    return false;
}

namespace {

bool pointInEllipse(double x1, double y1, double x2, double y2, double px, double py) {
    double a = (px - (x1 + x2) * 0.5) / ((x2 - x1) * 0.5), b = (py - (y1 + y2) * 0.5) / ((y2 - y1) * 0.5);
    return a * a + b * b <= 1;
}

// Calls test(x, y) for every whole pixel of the line between (from, ...) and (to, ...) along its
// longer axis, within [lo, hi] on that axis; true as soon as one is hit.
template <typename Test>
bool alongLine(double x1, double y1, double x2, double y2, const Box& within, Test test) {
    if (std::fabs(x2 - x1) >= std::fabs(y2 - y1)) {
        if (x2 < x1) std::swap(x1, x2), std::swap(y1, y2);
        float dd = static_cast<float>((y2 - y1) / (x2 - x1));
        for (double i = std::max(within.left, x1); i <= std::min(within.right, x2); i += 1)
            if (test(i, static_cast<float>(y1 + (i - x1) * dd))) return true;
    } else {
        if (y2 < y1) std::swap(x1, x2), std::swap(y1, y2);
        float dd = static_cast<float>((x2 - x1) / (y2 - y1));
        for (double i = std::max(within.top, y1); i <= std::min(within.bottom, y2); i += 1)
            if (test(static_cast<float>(x1 + (i - y1) * dd), i)) return true;
    }
    return false;
}

}  // namespace

bool Runner::pointInInstance(const Instance* inst, double px, double py, bool precise) const {
    int32_t s = maskSprite(inst);
    if (s < 0) return false;
    const bool fine = dw.gen.exactCollisions && !dw.gen.wholePixelShapes;
    const double edge = dw.gen.exactCollisions ? -0.00001 : 1.0;
    BBox b = bboxAt(inst, inst->x, inst->y);
    if (px >= b.right + edge || px < b.left || py >= b.bottom + edge || py < b.top) return false;
    boxNeeded(inst, inst->x, inst->y);
    const Sprite& sp = dw.sprites[s];
    ColKind kind = kindOf(dw, sp);
    if (kind == ColKind::RotatedBox) {
        Point c[4], p{px, py};
        corners(sp, inst, inst->x, inst->y, fine, c);
        for (int i = 0; i < 2; i++)
            if (gapOn(axisOf(c[i], c[i + 1]), c, 4, &p, 1, fine)) return false;
    }
    if (sp.frames.empty()) return false;
    if (!precise || kind == ColKind::Box || sp.masks.empty()) return true;
    if (dw.gen.exactCollisions && kind == ColKind::RotatedBox) return true;
    if (fine) {
        Placed in(sp, inst, roundEven(inst->x), roundEven(inst->y));
        return in.set(in.toSprite(px, py));
    }
    Placed in(sp, inst, roundEven(inst->x) - 0.5, roundEven(inst->y) - 0.5);
    return in.set(in.toSprite(roundEven(px), roundEven(py)));
}

bool Runner::rectInInstance(const Instance* inst, double x1, double y1, double x2, double y2, bool precise) const {
    int32_t s = maskSprite(inst);
    if (s < 0) return false;
    const bool exact = dw.gen.exactCollisions, fine = exact && !dw.gen.wholePixelShapes;
    const double edge = exact ? 0 : 1;
    if (x1 > x2) std::swap(x1, x2);
    if (y1 > y2) std::swap(y1, y2);
    BBox b = bboxAt(inst, inst->x, inst->y);
    if (x1 >= b.right + edge || x2 < b.left || y1 >= b.bottom + edge || y2 < b.top) return false;
    boxNeeded(inst, inst->x, inst->y);
    const Sprite& sp = dw.sprites[s];
    if (sp.frames.empty()) return false;
    ColKind kind = kindOf(dw, sp);
    if (kind == ColKind::RotatedBox) {
        Point c[4], q[4] = {{x1, y1}, {x2, y1}, {x2, y2}, {x1, y2}};
        corners(sp, inst, inst->x, inst->y, fine, c);
        if (!boxesTouch(c, q, fine)) return false;
    }
    if (!precise || kind == ColKind::Box || (exact && kind == ColKind::RotatedBox)) {
        if (!exact) return true;
        return !samePixelCentres(std::max(x1, b.left), std::min(x2, b.right)) &&
               !samePixelCentres(std::max(y1, b.top), std::min(y2, b.bottom));
    }
    if (sp.masks.empty()) return true;
    if (exact) {  // the pixels the overlap touches
        Placed in(sp, inst, roundEven(inst->x), roundEven(inst->y));
        double l = std::floor(std::max(b.left, x1)), r = std::min(b.right, x2);
        double t = std::floor(std::max(b.top, y1)), bt = std::min(b.bottom, y2);
        for (double x = l; x < r; x += 1)
            for (double y = t; y < bt; y += 1)
                if (in.set(in.toSprite(x + 0.5, y + 0.5))) return true;
        return false;
    }
    double l = std::max(b.left, roundEven(x1)), r = std::min(b.right, roundEven(x2));
    double t = std::max(b.top, roundEven(y1)), bt = std::min(b.bottom, roundEven(y2));
    Placed in(sp, inst, roundEven(inst->x) - 0.5, roundEven(inst->y) - 0.5);
    for (double x = l; x <= r; x += 1)
        for (double y = t; y <= bt; y += 1) {
            Point p = in.toSprite(x, y);
            if (in.inImage(p) && in.set(p)) return true;
        }
    return false;
}

bool Runner::ellipseInInstance(const Instance* inst, double x1, double y1, double x2, double y2, bool precise) const {
    int32_t s = maskSprite(inst);
    if (s < 0) return false;
    const bool exact = dw.gen.exactCollisions, fine = exact && !dw.gen.wholePixelShapes;
    if (!exact) x1 = roundEven(x1), x2 = roundEven(x2), y1 = roundEven(y1), y2 = roundEven(y2);
    if (x1 > x2) std::swap(x1, x2);
    if (y1 > y2) std::swap(y1, y2);
    BBox b = bboxAt(inst, inst->x, inst->y);
    if (x1 >= b.right || x2 < b.left || y1 >= b.bottom || y2 < b.top) return false;
    boxNeeded(inst, inst->x, inst->y);
    if (x1 == x2 || y1 == y2) return rectInInstance(inst, x1, y1, x2, y2, precise);
    double cx = (x1 + x2) * 0.5, cy = (y1 + y2) * 0.5;
    double px = b.right <= cx ? b.right : b.left, py = b.bottom <= cy ? b.bottom : b.top;
    if (!(b.left <= cx && b.right >= cx) && !(b.top <= cy && b.bottom >= cy) &&
        !(fine ? pointInEllipse(x1, y1, x2, y2, px, py)
               : pointInEllipse(roundEven(x1), roundEven(y1), roundEven(x2), roundEven(y2), px, py)))
        return false;
    const Sprite& sp = dw.sprites[s];
    if (sp.frames.empty()) return false;
    ColKind kind = kindOf(dw, sp);
    double rx = (x2 - x1) * 0.5, ry = (y2 - y1) * 0.5;
    if (kind == ColKind::RotatedBox) {  // squeezed so that the ellipse is a circle
        Point c[4], centre{cx * (ry / rx), cy};
        corners(sp, inst, inst->x, inst->y, fine, c);
        for (Point& p : c) p.x *= ry / rx;
        for (int i = 0; i < 2; i++) {
            Point axis = axisOf(c[i], c[i + 1]);
            Range p = project(c, 4, axis), q = project(&centre, 1, axis);
            if (fine ? p.max < q.min - ry || q.max + ry < p.min
                     : p.max <= q.min - ry || q.max + ry <= p.min)
                return false;
        }
    }
    if (!precise || kind == ColKind::Box || sp.masks.empty()) return true;
    Placed in(sp, inst, roundEven(inst->x), roundEven(inst->y));
    if (exact) {
        if (kind == ColKind::RotatedBox) return true;
        x1 = roundEven(x1), x2 = roundEven(x2), y1 = roundEven(y1), y2 = roundEven(y2);
        for (double x = std::floor(std::max(b.left, x1)); x <= std::min(b.right, x2); x += 1)
            for (double y = std::floor(std::max(b.top, y1)); y <= std::min(b.bottom, y2); y += 1)
                if (pointInEllipse(x1, y1, x2, y2, x, y) && in.set(in.toSprite(x + 0.5, y + 0.5))) return true;
        return false;
    }
    for (double x = std::max(b.left, x1); x <= std::min(b.right, x2); x += 1)
        for (double y = std::max(b.top, y1); y <= std::min(b.bottom, y2); y += 1) {
            double dx = (x - cx) / rx, dy = (y - cy) / ry;
            if (dx * dx + dy * dy > 1) continue;
            Point p = in.toSprite(x, y);
            if (in.inImage(p) && in.set(p)) return true;
        }
    return false;
}

bool Runner::lineInInstance(const Instance* inst, double x1, double y1, double x2, double y2, bool precise) const {
    int32_t s = maskSprite(inst);
    if (s < 0) return false;
    const bool exact = dw.gen.exactCollisions, fine = exact && !dw.gen.wholePixelShapes;
    const double edge = exact ? 0 : 1, clip = edge;
    BBox b = bboxAt(inst, inst->x, inst->y);
    if (std::min(x1, x2) >= b.right + edge || std::max(x1, x2) < b.left || std::min(y1, y2) >= b.bottom + edge ||
        std::max(y1, y2) < b.top)
        return false;
    boxNeeded(inst, inst->x, inst->y);
    if (x2 < x1) std::swap(x1, x2), std::swap(y1, y2);
    if (x1 < b.left) {
        y1 += (b.left - x1) * (y2 - y1) / (x2 - x1);
        x1 = b.left;
    }
    if (x2 > b.right + clip) {
        y2 += (b.right + clip - x2) * (y2 - y1) / (x2 - x1);
        x2 = b.right + clip;
    }
    if (y1 < b.top && y2 < b.top) return false;
    if (fine ? y1 > b.bottom && y2 > b.bottom : y1 >= b.bottom + edge && y2 >= b.bottom + edge) return false;
    const Sprite& sp = dw.sprites[s];
    if (sp.frames.empty()) return false;
    ColKind kind = kindOf(dw, sp);
    if (kind == ColKind::RotatedBox) {
        Point c[4], q[2] = {{x1, y1}, {x2, y2}};
        corners(sp, inst, inst->x, inst->y, fine, c);
        for (int i = 0; i < 2; i++)
            if (gapOn(axisOf(c[i], c[i + 1]), c, 4, q, 2, fine)) return false;
        if (gapOn(axisOf(q[0], q[1]), c, 4, q, 2, fine)) return false;
    }
    if (!precise || kind == ColKind::Box || sp.masks.empty()) return true;
    if (exact && kind == ColKind::RotatedBox) return true;
    if (fine) {
        Placed in(sp, inst, roundEven(inst->x), roundEven(inst->y));
        auto hit = [&](double x, double y) { return in.set(in.toSprite(x, y)); };
        if (x1 == x2 && y1 == y2) return hit(x1, y1);
        return alongLine(x1, y1, x2, y2, {b.left, b.top, b.right, b.bottom}, hit);
    }
    x1 = roundEven(x1), y1 = roundEven(y1), x2 = roundEven(x2), y2 = roundEven(y2);
    Placed in(sp, inst, roundEven(inst->x) - 0.5, roundEven(inst->y) - 0.5);
    auto hit = [&](double x, double y) {
        Point p = in.toSprite(x, y);
        return in.set(p);
    };
    if (x1 == x2 || y1 == y2) {
        for (double x = std::max(b.left, x1); x <= std::min(b.right, x2); x += 1)
            for (double y = std::max(b.top, std::min(y1, y2)); y <= std::min(b.bottom, std::max(y1, y2)); y += 1)
                if (hit(x, y)) return true;
        return false;
    }
    return alongLine(x1, y1, x2, y2, {b.left, b.top, b.right, b.bottom}, hit);
}

// ---------------------------------------------------------------------------------------------
// Tile maps

namespace {

// A tile map's cells and the shape of its tiles: whole cells, or with a precise tile set sprite
// the pixels set in its mask.
struct TileCells {
    const LayerElement* e;
    const Background* ts;
    const Sprite* sprite = nullptr;
    const uint8_t* mask = nullptr;
    double ox, oy, tw, th;
    uint32_t dataMask;
    int frame;

    bool cell(int cx, int cy, uint32_t& data, int& tile) const {
        data = e->tiles[static_cast<size_t>(cy) * e->tilesX + static_cast<size_t>(cx)] & dataMask;
        tile = static_cast<int>(data & 0x7FFFF);
        if (!tile) return false;
        size_t frames = std::max<uint32_t>(1, ts->framesPerTile), at = static_cast<size_t>(tile) * frames + static_cast<size_t>(frame);
        if (at < ts->tileIds.size()) tile = static_cast<int>(ts->tileIds[at]);  // animated tiles
        return tile > 0;
    }
    bool precise() const { return sprite && sprite->colKind == 1; }
    // Whether the tile is solid at a room point inside its cell.
    bool solidAt(int cx, int cy, uint32_t data, int tile, double x, double y) const {
        if (!mask) return true;
        double u = (x - (ox + cx * tw)) / tw, v = (y - (oy + cy * th)) / th;
        if (data & (1u << 30)) {  // turned a quarter clockwise, then flipped and mirrored
            double t = u;
            u = v;
            v = 1 - t;
        }
        if (data & (1u << 28)) u = 1 - u;
        if (data & (1u << 29)) v = 1 - v;
        double px = u * tw, py = v * th;
        px = std::clamp(px, 0.0, tw - 0.5), py = std::clamp(py, 0.0, th - 0.5);
        double stepX = tw + ts->separationX, stepY = th + ts->separationY;
        int perRow = std::max(1, static_cast<int>(sprite->width / stepX));
        return maskSet(*sprite, mask, (tile % perRow) * stepX + px, (tile / perRow) * stepY + py);
    }
    // Calls hit(cx, cy, data, tile) for the set cells a box touches.
    template <typename Hit>
    bool any(double l, double t, double r, double b, Hit hit) const {
        if (l > r) std::swap(l, r);
        if (t > b) std::swap(t, b);
        if (r < ox || b < oy) return false;
        int c0 = static_cast<int>(std::max((l - ox) / tw, 0.0)), r0 = static_cast<int>(std::max((t - oy) / th, 0.0));
        double c1 = std::trunc(std::min((r - ox) / tw, e->tilesX - 1.0)), r1 = std::trunc(std::min((b - oy) / th, e->tilesY - 1.0));
        for (int cx = c0; cx <= c1; cx++)
            for (int cy = r0; cy <= r1; cy++) {
                uint32_t data;
                int tile;
                if (cell(cx, cy, data, tile) && hit(cx, cy, data, tile)) return true;
            }
        return false;
    }
};

bool tileCells(Runner& rt, int32_t element, TileCells& out) {
    const LayerElement* e = rt.elementById(element);
    if (!e || e->type != ElementType::Tilemap || !e->tilesX || !e->tilesY) return false;
    if (e->tileset < 0 || static_cast<size_t>(e->tileset) >= rt.dw.backgrounds.size()) return false;
    const Background& ts = rt.dw.backgrounds[e->tileset];
    if (!ts.tileWidth || !ts.tileHeight) return false;
    out.e = e;
    out.ts = &ts;
    int32_t s = e->colMask >= 0 ? e->colMask : ts.sprite;
    if (s >= 0 && static_cast<size_t>(s) < rt.dw.sprites.size()) {
        out.sprite = &rt.dw.sprites[s];
        out.mask = maskOf(*out.sprite, 0);
    }
    out.ox = e->x;
    out.oy = e->y;
    if (const Layer* L = rt.layerById(e->layer)) out.ox += L->x, out.oy += L->y;
    out.tw = ts.tileWidth;
    out.th = ts.tileHeight;
    out.dataMask = e->tileMask & rt.tileGlobalMask;
    out.frame = static_cast<int>(e->tileFrame);
    return true;
}

}  // namespace

bool Runner::tilemapPlace(const Instance* inst, double x, double y, int32_t element) {
    int32_t s = maskSprite(inst);
    TileCells tc;
    if (s < 0 || dw.sprites[s].frames.empty() || !tileCells(*this, element, tc)) return false;
    const Sprite& sp = dw.sprites[s];
    BBox bb = bboxAt(inst, x, y, true);
    double l = std::max(bb.left, tc.ox), t = std::max(bb.top, tc.oy);
    double r = std::min(bb.right, tc.ox + tc.e->tilesX * tc.tw), b = std::min(bb.bottom, tc.oy + tc.e->tilesY * tc.th);
    if (r <= l || b <= t) return false;
    const bool perPixel = tc.precise() || kindOf(dw, sp) == ColKind::Precise;
    Placed in(sp, inst, x, y);
    // An upright box has been checked from top to bottom already, a turned one hasn't.
    const bool box = !in.turned && kindOf(dw, sp) == ColKind::Box && !sp.nineSlice.enabled;
    return tc.any(l, t, r, b, [&](int cx, int cy, uint32_t data, int tile) {
        double tl = tc.ox + cx * tc.tw, tt = tc.oy + cy * tc.th;
        double il = std::max(bb.left, tl), ir = std::min(bb.right, tl + tc.tw);
        double it = std::max(bb.top, tt), ib = std::min(bb.bottom, tt + tc.th);
        if (!perPixel)  // the overlap must cross a pixel's centre
            return std::floor(il + 0.49999) != std::floor(ir + 0.5) && std::floor(it + 0.49999) != std::floor(ib + 0.5);
        for (double px = std::floor(il) + kCentre; px < ir; px += 1)
            for (double py = std::floor(it) + 0.5; py <= ib; py += 1) {
                Point p = in.toSprite(px, py);
                if (box ? p.x >= sp.marginLeft && p.x < sp.marginRight + 1.0 : in.inBox(p) && in.set(p))
                    if (tc.solidAt(cx, cy, data, tile, px, py)) return true;
            }
        return false;
    });
}

bool Runner::tilemapPoint(int32_t element, double x, double y, bool precise) {
    TileCells tc;
    if (!tileCells(*this, element, tc)) return false;
    if (x < tc.ox || y < tc.oy) return false;
    int cx = static_cast<int>((x - tc.ox) / tc.tw), cy = static_cast<int>((y - tc.oy) / tc.th);
    uint32_t data;
    int tile;
    if (cx < 0 || cy < 0 || cx >= static_cast<int>(tc.e->tilesX) || cy >= static_cast<int>(tc.e->tilesY)) return false;
    if (!tc.cell(cx, cy, data, tile)) return false;
    return !precise || !tc.precise() || tc.solidAt(cx, cy, data, tile, roundEven(x), roundEven(y));
}

bool Runner::tilemapRect(int32_t element, double x1, double y1, double x2, double y2, bool precise) {
    TileCells tc;
    if (!tileCells(*this, element, tc)) return false;
    return tc.any(x1, y1, x2, y2, [&](int cx, int cy, uint32_t data, int tile) {
        if (!precise || !tc.precise()) return true;
        double tl = tc.ox + cx * tc.tw, tt = tc.oy + cy * tc.th;
        double r = std::trunc(std::min(x2, tl + tc.tw)), b = std::trunc(std::min(y2, tt + tc.th));
        for (double x = std::floor(std::max(x1, tl)); x < r; x += 1)
            for (double y = std::floor(std::max(y1, tt)); y < b; y += 1)
                if (tc.solidAt(cx, cy, data, tile, x + 0.5, y + 0.5)) return true;
        return false;
    });
}

bool Runner::tilemapEllipse(int32_t element, double x1, double y1, double x2, double y2, bool precise) {
    TileCells tc;
    if (!tileCells(*this, element, tc)) return false;
    return tc.any(x1, y1, x2, y2, [&](int cx, int cy, uint32_t data, int tile) {
        double tl = tc.ox + cx * tc.tw, tt = tc.oy + cy * tc.th;
        double r = std::trunc(std::min(x2, tl + tc.tw)), b = std::trunc(std::min(y2, tt + tc.th));
        for (double x = std::floor(std::max(x1, tl)); x < r; x += 1)
            for (double y = std::floor(std::max(y1, tt)); y < b; y += 1)
                if (pointInEllipse(x1, y1, x2, y2, x + 0.5, y + 0.5) &&
                    (!precise || !tc.precise() || tc.solidAt(cx, cy, data, tile, x + 0.5, y + 0.5)))
                    return true;
        return false;
    });
}

bool Runner::tilemapLine(int32_t element, double x1, double y1, double x2, double y2, bool precise) {
    TileCells tc;
    if (!tileCells(*this, element, tc)) return false;
    if (x2 < x1) std::swap(x1, x2), std::swap(y1, y2);
    return tc.any(x1, y1, x2, y2, [&](int cx, int cy, uint32_t data, int tile) {
        double tl = tc.ox + cx * tc.tw, tt = tc.oy + cy * tc.th;
        // Pixel by pixel along the longer axis, without the last one.
        auto hit = [&](double x, double y) {
            x += 0.5, y += 0.5;
            return x >= tl && x < tl + tc.tw && y >= tt && y < tt + tc.th &&
                   (!precise || !tc.precise() || tc.solidAt(cx, cy, data, tile, x, y));
        };
        if (x1 == x2 && y1 == y2) return hit(x1, y1);
        const bool flat = std::fabs(x2 - x1) >= std::fabs(y2 - y1);
        const double last = flat ? x2 : std::max(y1, y2);
        return alongLine(x1, y1, x2, y2, {std::trunc(tl), std::trunc(tt), std::trunc(tl + tc.tw), std::trunc(tt + tc.th)},
                         [&](double x, double y) { return (flat ? x : y) < last && hit(x, y); });
    });
}

// ---------------------------------------------------------------------------------------------
// Paths

namespace {

// In single precision, as GameMaker's: path lengths are compared with ==, positions add up.
struct PathPolyline {
    std::vector<PathPoint> pts;
    std::vector<float> cum;  // cumulative length at each point
    float length = 0;
};

// The curve with control points a, b, c (starting and ending in the middle of a-b and b-c when called
// from buildPolyline) as points, halved `depth` times or until a side is at most 4 long.
void curvePoints(std::vector<PathPoint>& out, int depth, const PathPoint& a, const PathPoint& b, const PathPoint& c) {
    if (depth == 0) return;
    auto mid = [](const PathPoint& p, const PathPoint& q) {
        return PathPoint{(p.x + q.x) / 2, (p.y + q.y) / 2, (p.speed + q.speed) / 2};
    };
    auto longSide = [&](const PathPoint& p) {
        return (b.x - p.x) * (b.x - p.x) + (b.y - p.y) * (b.y - p.y) > 16;
    };
    PathPoint m{(a.x + b.x + b.x + c.x) / 4, (a.y + b.y + b.y + c.y) / 4, (a.speed + b.speed + b.speed + c.speed) / 4};
    if (longSide(a)) curvePoints(out, depth - 1, a, mid(a, b), m);
    out.push_back(m);
    if (longSide(c)) curvePoints(out, depth - 1, m, mid(b, c), c);
}

PathPolyline buildPolyline(const Path& p) {
    PathPolyline out;
    const auto& src = p.points;
    if (src.empty()) return out;
    if (!p.smooth) {
        out.pts = src;
        if (p.closed) out.pts.push_back(src[0]);
    } else {
        // Curves between the middles of the sides, with each point as the control point. An open path
        // goes straight from its first point to the first middle and from the last middle to its end.
        size_t n = src.size();
        auto mid = [](const PathPoint& a, const PathPoint& b) {
            return PathPoint{(a.x + b.x) / 2, (a.y + b.y) / 2, (a.speed + b.speed) / 2};
        };
        if (!p.closed) out.pts.push_back(src[0]);
        size_t curves = p.closed ? n : n > 2 ? n - 2 : 0;
        for (size_t i = 0; i < curves; i++) {
            const PathPoint &a = src[i], &b = src[(i + 1) % n], &c = src[(i + 2) % n];
            curvePoints(out.pts, static_cast<int>(std::min<uint32_t>(8, p.precision)), mid(a, b), b, mid(b, c));
        }
        if (!p.closed) out.pts.push_back(src[n - 1]);
        else if (!out.pts.empty()) out.pts.push_back(PathPoint(out.pts[0]));
    }
    out.cum.resize(out.pts.size(), 0);
    for (size_t i = 1; i < out.pts.size(); i++) {
        float dx = out.pts[i].x - out.pts[i - 1].x, dy = out.pts[i].y - out.pts[i - 1].y;
        out.cum[i] = out.cum[i - 1] + std::sqrt(dx * dx + dy * dy);
    }
    out.length = out.cum.empty() ? 0 : out.cum.back();
    return out;
}

const PathPolyline& polyline(const Runner& rt, int32_t index) {
    static std::unordered_map<int32_t, PathPolyline> cache;
    static uint64_t version = ~0ull;
    if (version != rt.pathVersion) {
        cache.clear();
        version = rt.pathVersion;
    }
    auto it = cache.find(index);
    if (it != cache.end()) return it->second;
    const Path* p = rt.pathAt(index);
    return cache[index] = p ? buildPolyline(*p) : PathPolyline();
}

PathPoint pointAt(const PathPolyline& pl, double pos) {
    if (pl.pts.empty()) return {0, 0, 100};
    if (pl.pts.size() == 1 || pl.length <= 0) return pl.pts[0];
    float d = static_cast<float>(std::max(0.0, std::min(1.0, pos)) * pl.length);
    size_t i = std::upper_bound(pl.cum.begin(), pl.cum.end(), d) - pl.cum.begin();
    if (i == 0) return pl.pts[0];
    if (i >= pl.pts.size()) return pl.pts.back();
    float seg = pl.cum[i] - pl.cum[i - 1], l = d - pl.cum[i - 1];
    const PathPoint &a = pl.pts[i - 1], &b = pl.pts[i];
    if (seg <= 0) return a;
    return {a.x + l * (b.x - a.x) / seg, a.y + l * (b.y - a.y) / seg, a.speed + l * (b.speed - a.speed) / seg};
}

}  // namespace

double pathLength(const Runner& rt, int32_t index) {
    if (!rt.pathAt(index)) return 0;
    return polyline(rt, index).length;
}

bool pathPoint(const Runner& rt, int32_t index, double pos, double& x, double& y, double& speed) {
    if (!rt.pathAt(index)) return false;
    PathPoint p = pointAt(polyline(rt, index), pos);
    x = p.x;
    y = p.y;
    speed = p.speed;
    return true;
}

// Path following for one instance (as GameMaker's Adapt_Path). Returns true when it reached
// an end of the path while moving (Path End event). The instance is placed on the path; hspeed
// and vspeed are set to that step's movement (so direction follows the path) and speed to 0.
bool Runner::adaptPath(Instance* inst) {
    if (inst->pathIndex < 0 || !pathAt(inst->pathIndex)) return false;
    const PathPolyline& pl = polyline(*this, inst->pathIndex);
    if (pl.length <= 0) return false;
    float turnX = dirCos(inst->pathOrientation), turnY = dirSin(inst->pathOrientation);
    // A distance along the path, scaled and turned as the instance follows it.
    auto placed = [&](const PathPoint& from, const PathPoint& to, float& x, float& y) {
        float xx = to.x - from.x, yy = to.y - from.y;
        x = inst->pathScale * (xx * turnX + yy * turnY);
        y = inst->pathScale * (yy * turnX - xx * turnY);
    };
    PathPoint cur = pointAt(pl, inst->pathPosition);
    float sp = cur.speed / (100.0f * inst->pathScale);
    inst->pathPosition += inst->pathSpeed * sp / pl.length;
    PathPoint p0 = pointAt(pl, 0);
    bool atEnd = false;
    if (inst->pathPosition >= 1 || inst->pathPosition <= 0) {
        atEnd = inst->pathSpeed != 0;
        switch (inst->pathEndAction) {
            case 1:  // continue from the start
                inst->pathPosition += inst->pathPosition < 0 ? 1 : -1;
                break;
            case 2: {  // continue from the current position
                PathPoint p1 = pointAt(pl, 1);
                float xd, yd;
                placed(p0, p1, xd, yd);
                if (inst->pathPosition < 0) {
                    inst->pathXStart -= xd;
                    inst->pathYStart -= yd;
                    inst->pathPosition += 1;
                } else {
                    inst->pathXStart += xd;
                    inst->pathYStart += yd;
                    inst->pathPosition -= 1;
                }
                break;
            }
            case 3:  // reverse, starting from exactly the end it reached
                if (inst->pathPosition <= 0) {
                    inst->pathPosition = 0;
                    inst->pathSpeed = std::fabs(inst->pathSpeed);
                } else {
                    inst->pathPosition = 1;
                    inst->pathSpeed = -std::fabs(inst->pathSpeed);
                }
                break;
            default:  // stop
                if (inst->pathSpeed != 0) {
                    inst->pathPosition = 1;
                    inst->pathIndex = -1;
                }
                break;
        }
    }
    PathPoint p = pointAt(pl, inst->pathPosition);
    float nx, ny;
    placed(p0, p, nx, ny);
    nx += inst->pathXStart;
    ny += inst->pathYStart;
    inst->setHVSpeed(nx - inst->x, ny - inst->y);
    inst->setSpeedDir(0, inst->direction);
    inst->x = nx;
    inst->y = ny;
    return atEnd;
}

}  // namespace gm
