#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;
namespace {

constexpr int W = 1536, H = 548, Header = 64, Gap = 4;
constexpr float Baseline = 1188.5f;
constexpr float Pitch = 14.f * M_PI / 180;
const float Sin = sin(Pitch), Cos = cos(Pitch);

struct V {
    float x, y, z;
    V operator*(float k) const { return {x * k, y * k, z * k}; }
    V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
    V operator-(V b) const { return {x - b.x, y - b.y, z - b.z}; }
    float dot(V b) const { return x * b.x + y * b.y + z * b.z; }
    V cross(V b) const { return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x}; }
    V unit() const { return *this * (1.f / sqrtf(dot(*this) + 1e-12f)); }
    bool valid() const { return abs(x) < 1.e5f && abs(y) < 1.e5f && abs(z) < 1.e5f; }
};

struct Pixel {
    unsigned char r, g, b, a;
};
constexpr Pixel Ink{13, 30, 39, 255}, Ice{243, 250, 249, 255}, Lime{216, 249, 94, 255},
    Dim{169, 196, 201, 255};
unsigned char chan(float x) {
    return (unsigned char)clamp(x + .5f, 0.f, 255.f);
}
Pixel pixel(V v) {
    return {chan(v.x), chan(v.y), chan(v.z), 255};
}
V rgb(Pixel c) {
    return {(float)c.r, (float)c.g, (float)c.b};
}
V mix(V a, V b, float f) {
    return a + (b - a) * f;
}
float unit(float a) {
    return clamp(a, 0.f, 1.f);
}

// The UE export stores a local vertex and section index, then a basis per section and sample.
struct Coord {
    V p;
    float part;
};
struct Tri {
    int a, b, c;
};
struct Basis {
    V o, x, y, z;
    V at(V p) const { return o + x * p.x + y * p.y + z * p.z; }
};
struct BGRA {
    unsigned char b, g, r, a;
};
struct Frame {
    V hip, ball;
};
static_assert(sizeof(Basis) == 48 && sizeof(Frame) == 24 && sizeof(Coord) == 16 && sizeof(Tri) == 12);

struct Take {
    vector<Coord> mesh;
    vector<Tri> triangles;
    vector<V> albedo;
    vector<Basis> bases;
    vector<Frame> pose;
    int sections;
    int count() const { return (int)pose.size(); }

    explicit Take(const char *path) {
        ifstream file(path, ios::binary);
        file.exceptions(ios::failbit | ios::badbit);
        auto read = [&](auto *values, size_t n = 1) {
            file.read(reinterpret_cast<char *>(values), sizeof(*values) * n);
        };
        int n, k;
        read(&n);
        read(&k);
        read(&sections);
        if (n < 3 || n > 500000 || k % 3 || k <= 0 || k > 2000000 || sections <= 0 || sections > 10000)
            throw runtime_error("Invalid mesh layout");
        mesh.resize(n);
        triangles.resize(k / 3);
        vector<BGRA> colors(n);
        read(mesh.data(), mesh.size());
        read(colors.data(), colors.size());
        read(triangles.data(), triangles.size());
        for (auto &p : mesh)
            if (!(p.part >= 0 && p.part < sections && p.part == floor(p.part)))
                throw runtime_error("Invalid section index");
        for (auto &t : triangles)
            if (min({t.a, t.b, t.c}) < 0 || max({t.a, t.b, t.c}) >= n)
                throw runtime_error("Invalid triangle");
        auto srgb = [](int x) { return 255.f * powf(x / 255.f, .4545f); };
        for (auto c : colors)
            albedo.push_back({srgb(c.r), srgb(c.g), srgb(c.b)});

        auto start = file.tellg();
        file.seekg(0, ios::end);
        streamoff bytes = file.tellg() - start;
        file.seekg(start);
        int stride = sizeof(Basis) * sections + sizeof(Frame);
        if (bytes % stride || bytes < stride)
            throw runtime_error("Incomplete replay");
        pose.resize(bytes / stride);
        bases.resize(pose.size() * sections);
        for (int f = 0; f < count(); f++) {
            read(bases.data() + f * sections, sections);
            read(&pose[f]);
            if (!pose[f].ball.valid())
                throw runtime_error("Invalid ball position");
        }
    }

    V vertex(int f, int i) const {
        auto p = mesh[i];
        return bases[f * sections + (int)p.part].at(p.p);
    }
};

struct Camera {
    vector<float> path;
    float scale = 2.22f;
    float baseline = 454.f;
    bool matched = true;
    static float height(V p) { return (p.x + Baseline) * Sin + p.z * Cos; }
    V project(V p, int frame) const {
        float depth = p.z * Sin - (p.x + Baseline) * Cos;
        return {W * .5f + (p.y - path[frame]) * scale, baseline - height(p) * scale, depth * scale};
    }

    Camera(const vector<Take> &takes, int frames, int first, int end) : path(frames) {
        vector<float> l(frames), r(frames), travel(frames);
        float low = 0, high = 0, extreme = 0;
        for (int f = 0; f < frames; f++) {
            for (auto &take : takes) {
                if (f >= first && f < end && memcmp(&take.pose[f].ball, &takes[0].pose[f].ball, sizeof(V)))
                    matched = false;
                for (int j = 0; j < (int)take.mesh.size(); j++) {
                    V p = take.vertex(f, j);
                    if (!p.valid())
                        throw runtime_error("Invalid mesh position");
                    l[f] = min(l[f], p.y);
                    r[f] = max(r[f], p.y);
                    high = max(high, height(p));
                    low = min(low, height(p));
                }
            }
        }
        // Use the whole common recording so clips and stills keep the same pan as the full film.
        for (int f = 0; f < frames; f++) {
            float left = 0, right = 0;
            for (int j = max(0, f - 144); j <= min(frames - 1, f + 144); j++) {
                float d = (j - f) / 60.f;
                float pad = 263.f + 61.f * d * d;
                left = max(left, -l[j] - pad);
                right = max(right, r[j] - pad);
            }
            travel[f] = right - left;
        }
        for (int pass = 0; pass < 3; pass++) {
            for (int f = 0; f < frames; f++) {
                float sum = 0;
                for (int j = -13; j <= 13; j++)
                    sum += travel[clamp(f + j, 0, frames - 1)];
                path[f] = sum / 27.f;
            }
            travel = path;
        }
        float maxDelta = 0;
        for (int f = 0; f < frames; f++) {
            extreme = max(extreme, max(r[f] - path[f], path[f] - l[f]));
            if (f)
                maxDelta = max(maxDelta, abs(path[f] - path[f - 1]));
        }
        if (high <= low || extreme <= 0)
            throw runtime_error("Empty mesh");
        scale = min({scale, (H - 48.f) / (high - low), (.5f * W - 40.f) / extreme});
        baseline = max(16.f + scale * high, min(baseline, H - 32.f + scale * low));
        fprintf(stderr, "Player margins (px) · side %.0f, top %.0f, bottom %.0f. Max pan %.2f px/frame.\n",
                W * .5f - extreme * scale, baseline - scale * high, H - baseline + scale * low,
                maxDelta * scale);
        if (takes.size() > 1)
            fprintf(stderr, "Ball positions · %s.\n", matched ? "identical" : "different, paired by time only");
    }
};

struct Canvas {
    int h;
    CGContextRef ctx;
    Canvas(Pixel *p, int w, int h) : h(h) {
        auto space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        ctx = CGBitmapContextCreate(p, w, h, 8, 4 * w, space, kCGImageAlphaPremultipliedLast);
        CGColorSpaceRelease(space);
        if (!ctx)
            throw runtime_error("Cannot create canvas");
    }
    ~Canvas() { CGContextRelease(ctx); }
    void fill(Pixel c) { CGContextSetRGBFillColor(ctx, c.r / 255., c.g / 255., c.b / 255., c.a / 255.); }
    void rect(int x, int y, int width, int height, Pixel c, float radius = 0) {
        fill(c);
        CGRect r = CGRectMake(x, h - y - height, width, height);
        if (radius <= 0)
            CGContextFillRect(ctx, r);
        else {
            auto path = CGPathCreateWithRoundedRect(r, radius, radius, nullptr);
            CGContextAddPath(ctx, path);
            CGContextFillPath(ctx);
            CGPathRelease(path);
        }
    }
    void text(string label, int x, int y, float size, Pixel c, string name = "HelveticaNeue-Medium",
              float anchor = 0, float spacing = 0) {
        auto cf = [](const string &a) {
            return CFStringCreateWithCString(nullptr, a.c_str(), kCFStringEncodingUTF8);
        };
        auto face = cf(name), word = cf(label);
        auto font = CTFontCreateWithName(face, size, nullptr);
        CFNumberRef kern = CFNumberCreate(nullptr, kCFNumberFloatType, &spacing);
        const void *keys[] = {kCTFontAttributeName, kCTForegroundColorFromContextAttributeName,
                              kCTKernAttributeName};
        const void *values[] = {font, kCFBooleanTrue, kern};
        auto attrs = CFDictionaryCreate(nullptr, keys, values, 3, &kCFTypeDictionaryKeyCallBacks,
                                        &kCFTypeDictionaryValueCallBacks);
        auto content = CFAttributedStringCreate(nullptr, word, attrs);
        auto line = CTLineCreateWithAttributedString(content);
        double width = CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr);
        fill(c);
        CGContextSetTextMatrix(ctx, CGAffineTransformIdentity);
        CGContextSetTextPosition(ctx, round(x - width * anchor), h - y);
        CTLineDraw(line, ctx);
        CFRelease(line);
        CFRelease(content);
        CFRelease(attrs);
        CFRelease(kern);
        CFRelease(font);
        CFRelease(word);
        CFRelease(face);
    }
    void logo(int x, int y) {
        CGContextSaveGState(ctx);
        CGRect r = CGRectMake(x - 16, h - y - 16, 32, 32);
        fill(Lime);
        CGContextFillEllipseInRect(ctx, r);
        CGContextAddEllipseInRect(ctx, r);
        CGContextClip(ctx);
        CGContextSetRGBStrokeColor(ctx, .05, .115, .15, 1);
        CGContextSetLineWidth(ctx, 2.25);
        for (int s : {-1, 1})
            CGContextStrokeEllipseInRect(ctx, CGRectMake(x + 16 * s - 16, h - y + 14 * s - 16, 32, 32));
        CGContextRestoreGState(ctx);
    }
};

struct Overlay {
    vector<Pixel> brand;
    vector<vector<Pixel>> tags;
    Overlay(int count, const char *const *names, string title, bool matched) : brand(W * Header, Ink) {
        Canvas header(brand.data(), W, Header);
        header.logo(40, 32);
        header.text("Baseline", 69, 42, 29, Ice, "HelveticaNeue-Bold", 0, -1);
        header.rect(204, 16, 1, 32, {63, 83, 90, 255});
        header.text(title, 226, 40, min(23.f, 785.f / max(1.f, float(title.size()))), {207, 225, 227, 255},
                    "HelveticaNeue-Medium", 0, -.4);
        header.text(matched ? "REAR VIEW" : "TIME ONLY", 809, 38, 15, matched ? Dim : Lime,
                    "HelveticaNeue-Bold", .5, 1.7);
        header.rect(893, 25, 1, 14, {73, 99, 108, 255});
        header.text("60 FPS", 950, 38, 15, Dim, "HelveticaNeue-Bold", .5, 1.7);
        header.text("TIME", 1111, 38, 14, Dim, "HelveticaNeue-Bold", 0, 1.45);
        header.rect(1316, 20, 1, 24, {63, 83, 90, 255});
        header.text("FRAME", 1346, 38, 14, Dim, "HelveticaNeue-Bold", 0, 1.45);
        for (int i = 0; i < count; i++) {
            bool next = count == 1 || i == 1;
            string label = names[i];
            bool subtitle = !label.empty();
            int len = subtitle ? min(458, 168 + int(label.size() * 11)) : 145;
            tags.emplace_back(len * 50);
            Canvas tag(tags.back().data(), len, 50);
            tag.rect(0, 0, len, 50, {9, 29, 41, 235}, 9);
            tag.rect(10, 9, 32, 32, next ? Lime : Pixel{191, 217, 228, 255}, 5);
            tag.text(next ? "D" : "E", 26, 32, 19, Ink, "HelveticaNeue-Bold", .5);
            tag.text(next ? "Latest" : "Before", 55, 33, 21, Ice, "HelveticaNeue-Bold", 0, -.4);
            if (subtitle) {
                tag.rect(137, 14, 1, 22, {66, 93, 105, 255});
                tag.text(label, 153, 32, min(18.f, (len - 166.f) / label.size() * 1.72f),
                         {188, 214, 223, 255}, "Menlo");
            }
        }
    }
    void paintHeader(Pixel *dst, int f) {
        memcpy(dst, brand.data(), W * Header * 4);
        Canvas header(dst, W, Header);
        int millis = (f * 1000 + 30) / 60;
        char time[64], frame[32];
        snprintf(time, sizeof(time), "%02d:%02d.%03d", millis / 60000, (millis / 1000) % 60, millis % 1000);
        snprintf(frame, sizeof(frame), "%04d", f + 1);
        header.text(time, 1288, 40, 22, Ice, "Menlo", 1);
        header.text(frame, W - 28, 40, 23, Lime, "Menlo-Bold", 1);
    }
    void tag(Pixel *dst, int i) {
        const auto &chip = tags[i];
        int w = int(chip.size()) / 50;
        for (int y = 0; y < 50; y++)
            for (int x = 0; x < w; x++) {
                Pixel src = chip[y * w + x];
                Pixel &bg = dst[(y + 18) * W + x + 24];
                bg = pixel(rgb(src) + rgb(bg) * (1.f - src.a / 255.f));
            }
    }
};

struct Court {
    static constexpr int Side = 1060, Span = W + 2 * Side;
    vector<Pixel> floor, ruler;
    float scale;
    explicit Court(const Camera &camera) : floor(Span * H), scale(camera.scale) {
        unsigned seed = 102;
        auto grain = [&]() {
            seed = seed * 1664525u + 1013904223u;
            return (seed >> 24) / 255.f - .5f;
        };
        for (int y = 0; y < H; y++) {
            float s = (camera.baseline - y) / (Sin * scale);
            float net = 1.f - y / (float)H;
            for (int x = 0; x < Span; x++) {
                float a = abs((x - Span * .5f) / scale);
                float court = unit((548.5f - a) * scale + .5f) * unit(s * Sin * scale + .5f);
                V outside = mix({63, 134, 118}, {42, 105, 98}, net);
                V inside = mix({80, 157, 192}, {51, 111, 146}, net);
                auto along = [&](float d, float w) { return unit((w * .5f - abs(d)) * scale * Sin + .5f); };
                auto across = [&](float d, float w) { return unit((w * .5f - abs(d)) * scale + .5f); };
                float white =
                    max({along(s, 9) * unit((551 - a) * scale + .5f), along(s - 13.5f, 27) * across(a, 5),
                         max(across(a - 411.5f, 5), across(a - 548.5f, 5)) * unit(s * scale * Sin + .5f),
                         along(s - 548.5f, 5) * unit((411.5f - a) * scale + .5f),
                         across(a, 5) * unit((s - 548.5f) * scale * Sin + .5f)});
                V colour =
                    mix(mix(outside, inside, court), mix({246, 250, 241}, {205, 227, 230}, net), white);
                float texture = (grain() + grain()) * 5.6f;
                float shade = 1.f - .025f * net * net - .090f * unit((y - H + 55) * .02f);
                floor[y * Span + x] = pixel(colour * shade + V{texture, texture, texture});
            }
        }
        ruler = vector<Pixel>(floor.end() - Span * 24, floor.end());
        Canvas marks(floor.data(), Span, H);
        for (int k = -32; k <= 32; k++) {
            int x = lround(Span * .5f + k * 25 * scale);
            bool metre = k % 4 == 0;
            int length = metre ? 19 : (k % 2 ? 6 : 11);
            marks.rect(x, H - length, metre ? 2 : 1, length,
                       {217, 250, 236, (unsigned char)(metre ? 153 : 106)});
            if (metre) {
                int pos = k / 4;
                string s = (pos > 0 ? "+" : "") + to_string(pos) + " m";
                marks.text(s, x + 9, H - 8, 14, {228, 247, 238, 210}, "Menlo");
            }
        }
    }
    void draw(Pixel *dst, float camera) {
        float pos = Side + scale * camera;
        if (pos < 0 || pos > 2 * Side)
            throw runtime_error("Pan outside court texture");
        int p = clamp((int)floorf(pos), 0, 2 * Side - 1);
        int q = clamp((int)((pos - p) * 256 + .5f), 0, 256);
        for (int y = 0; y < H; y++) {
            const Pixel *row = &floor[y * Span + p];
            Pixel *out = dst + y * W;
            if (q == 0)
                memcpy(out, row, W * 4);
            else {
                const unsigned char *in = (const unsigned char *)row;
                unsigned char *target = (unsigned char *)out;
                for (int x = 0; x < 4 * W; x++)
                    target[x] = ((256 - q) * in[x] + q * in[x + 4] + 128) >> 8;
            }
            if (y >= H - 24)
                for (int side : {0, 1})
                    for (int x = 0; x < 64; x++) {
                        int i = side ? W - 1 - x : x;
                        auto c = rgb(ruler[(y - H + 24) * Span + p + i]);
                        out[i] = pixel(mix(c, rgb(out[i]), unit((x - 16) / 46.f)));
                    }
        }
    }
};

template <typename F> inline void raster(V a, V b, V c, int width, int height, F fragment) {
    V u = b - a, v = c - a;
    float det = u.x * v.y - u.y * v.x;
    if (abs(det) < .00005f)
        return;
    int x0 = max(0, int(ceilf(min(a.x, min(b.x, c.x))))),
        x1 = min(width - 1, int(floorf(max(a.x, max(b.x, c.x)))));
    int y0 = max(0, int(ceilf(min(a.y, min(b.y, c.y))))),
        y1 = min(height - 1, int(floorf(max(a.y, max(b.y, c.y)))));
    if (x0 > x1 || y0 > y1)
        return;
    float inv = 1.f / det;
    float ax = v.y * inv, ay = -v.x * inv, bx = -u.y * inv, by = u.x * inv;
    for (int y = y0; y <= y1; y++) {
        float alpha = (y - a.y) * ay + (x0 - a.x) * ax;
        float beta = (y - a.y) * by + (x0 - a.x) * bx;
        int i = y * width + x0;
        for (int x = x0; x <= x1; x++, i++, alpha += ax, beta += bx)
            if (alpha >= -.00002f && beta >= -.00002f && alpha + beta <= 1.00002f)
                fragment(i, alpha, beta);
    }
}

struct Bounds {
    int x0 = W, y0 = H, x1 = 0, y1 = 0;
    void include(V v) {
        x0 = min(x0, (int)v.x);
        y0 = min(y0, (int)v.y);
        x1 = max(x1, (int)v.x);
        y1 = max(y1, (int)v.y);
    }
    void finish(int margin) {
        x0 = clamp(x0 - margin, 0, W);
        y0 = clamp(y0 - margin, 0, H);
        x1 = clamp(x1 + margin, 0, W);
        y1 = clamp(y1 + margin, 0, H);
    }
    int w() const { return x1 - x0; }
    int h() const { return y1 - y0; }
    V local(V v) const { return {v.x - x0, v.y - y0, v.z}; }
};

struct Renderer {
    vector<V> v, norm, projected, shadow, colour;
    vector<float> depth, mask, temp;
    vector<Pixel> paint;
    const V sun = V{-.60f, -.68f, 1}.unit();
    void cast(Pixel *dst, const Take &take, Bounds bounds, int n) {
        bounds.finish(8);
        int w = bounds.w(), h = bounds.h();
        if (w <= 0 || h <= 0)
            return;
        for (int i = 0; i < n; i++)
            shadow[i] = bounds.local(shadow[i]);
        mask.assign(w * h, 0);
        temp.resize(w * h);
        for (auto t : take.triangles) {
            auto a = shadow[t.a], b = shadow[t.b], c = shadow[t.c];
            raster(a, b, c, w, h, [&](int i, float u, float v) {
                float z = a.z + (b.z - a.z) * u + (c.z - a.z) * v;
                mask[i] = max(mask[i], .32f + .275f * unit(1 - z * .075f));
            });
        }
        for (int pass = 0; pass < 2; pass++) {
            for (int y = 0; y < h; y++) {
                auto p = mask.data() + y * w;
                auto q = temp.data() + y * w;
                for (int x = 2; x < w - 2; x++)
                    q[x] = (p[x - 2] + p[x - 1] + p[x] + p[x + 1] + p[x + 2]) * .20f;
                if (w > 3)
                    q[0] = q[1] = q[w - 1] = q[w - 2] = 0;
            }
            for (int y = 2; y < h - 2; y++)
                for (int x = 0; x < w; x++) {
                    int j = y * w + x;
                    mask[j] =
                        (temp[j - 2 * w] + temp[j - w] + temp[j] + temp[j + w] + temp[j + 2 * w]) * .20f;
                }
        }
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                float s = mask[y * w + x];
                if (s < .001f)
                    continue;
                Pixel &c = dst[(y + bounds.y0) * W + x + bounds.x0];
                c = pixel(mix(rgb(c), {5, 29, 52}, s));
            }
    }
    void draw(Pixel *dst, const Take &take, int f, const Camera &camera) {
        int n = take.mesh.size();
        Bounds body, ground;
        v.resize(n);
        norm.assign(n, {});
        projected.resize(n);
        shadow.resize(n);
        colour.resize(n);
        for (int i = 0; i < n; i++) {
            V p = v[i] = take.vertex(f, i);
            projected[i] = camera.project(p, f);
            body.include(projected[i]);
            V groundPoint = camera.project(p - sun * (max(0.f, p.z) / sun.z), f);
            groundPoint.z = p.z;
            shadow[i] = groundPoint;
            ground.include(groundPoint);
        }
        cast(dst, take, ground, n);
        for (auto t : take.triangles) {
            V normal = (v[t.c] - v[t.a]).cross(v[t.b] - v[t.a]).unit();
            for (int i : {t.a, t.b, t.c})
                norm[i] = norm[i] + normal;
        }
        body.finish(3);
        int w = body.w() * 2, h = body.h() * 2;
        if (w <= 0 || h <= 0)
            throw runtime_error("Player left the frame");
        depth.assign(w * h, -1.e6f);
        paint.resize(w * h);
        V eye = {-Cos, 0, Sin};
        for (int i = 0; i < n; i++) {
            V N = norm[i].unit();
            float facing = unit(N.dot(eye));
            float edge = (1.f - facing) * (1.f - facing);
            float direct = max(0.f, N.dot(sun));
            float lit = .714f + .322f * direct + .127f * N.z;
            V tint = V{9, 18, 23} * (.32f * (1.f - direct)) + V{8, 17, 19} * (edge * (.72f + .28f * N.z));
            colour[i] = take.albedo[i] * lit + tint;
            V p = body.local(projected[i]);
            projected[i] = {2 * p.x + .5f, 2 * p.y + .5f, p.z};
        }
        for (auto t : take.triangles) {
            V a = projected[t.a], b = projected[t.b], c = projected[t.c];
            V x = colour[t.a], y = colour[t.b] - x, z = colour[t.c] - x;
            raster(a, b, c, w, h, [&](int i, float u, float v) {
                float at = a.z + (b.z - a.z) * u + (c.z - a.z) * v;
                if (at <= depth[i])
                    return;
                depth[i] = at;
                paint[i] = pixel(x + y * u + z * v);
            });
        }
        for (int y = 0; y < h; y += 2)
            for (int x = 0; x < w; x += 2) {
                int i = y * w + x;
                if (depth[i] < -9.e5f && depth[i + 1] < -9.e5f && depth[i + w] < -9.e5f &&
                    depth[i + w + 1] < -9.e5f)
                    continue;
                Pixel &c = dst[(body.y0 + y / 2) * W + body.x0 + x / 2];
                auto sample = [&](int j) { return rgb(depth[j] < -9e5f ? c : paint[j]); };
                c = pixel((sample(i) + sample(i + 1) + sample(i + w) + sample(i + w + 1)) * .25f);
            }
        V point = take.pose[f].ball, ball = camera.project(point, f);
        float radius = 3.35f * camera.scale;
        for (int y = max(0, int(ball.y - radius - 1)); y <= min(H - 1, int(ball.y + radius + 1)); y++)
            for (int x = max(0, int(ball.x - radius - 1)); x <= min(W - 1, int(ball.x + radius + 1)); x++) {
                float dx = x - ball.x, dy = y - ball.y, dist = sqrtf(dx * dx + dy * dy);
                if (dist > radius + .5f)
                    continue;
                float dz = sqrtf(max(radius * radius - dist * dist, 0.f));
                if (x >= body.x0 && y >= body.y0 && x < body.x1 && y < body.y1 &&
                    depth[(y - body.y0) * 2 * w + (x - body.x0) * 2] > ball.z + dz)
                    continue;
                float light = unit(.65f + (.38f * dz - .22f * dx - .22f * dy) / radius);
                Pixel &c = dst[y * W + x];
                c = pixel(mix(rgb(c), V{229, 255, 44} * light, unit(radius + .5f - dist)));
            }
    }
};

void send(ostream &stream, const vector<Pixel> &image, int height) {
    stream << "P7\nWIDTH " << W << "\nHEIGHT " << height
           << "\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n";
    stream.write(reinterpret_cast<const char *>(image.data()), image.size() * sizeof(Pixel));
    if (!stream)
        throw runtime_error("Could not write frame");
}

} // namespace

int main(int argc, char **argv) try {
    if (argc != 10)
        throw runtime_error("Use Scripts/step_movie.py to launch the renderer");
    ios::sync_with_stdio(false);
    vector<Take> takes;
    takes.reserve(2);
    if (*argv[1])
        takes.emplace_back(argv[1]);
    takes.emplace_back(argv[2]);
    int first = stoi(argv[3]), end = stoi(argv[4]), poster = stoi(argv[5]);
    int frames = takes[0].count();
    for (auto &t : takes)
        frames = min(frames, t.count());
    if (first < 0 || first > poster || poster >= end || end > frames)
        throw runtime_error("Range outside replay");

    int count = takes.size(), height = Header + count * H + (count - 1) * Gap;
    Camera camera(takes, frames, first, end);
    Overlay overlay(count, argv + (count == 2 ? 8 : 9), argv[7], camera.matched);
    Court court(camera);
    Renderer renderer;
    vector<Pixel> image(W * height, Ink);
    for (int f = first; f < end; f++) {
        overlay.paintHeader(image.data(), f);
        auto *top = image.data() + Header * W;
        court.draw(top, camera.path[f]);
        if (count == 2)
            memcpy(top + (H + Gap) * W, top, W * H * sizeof(Pixel));
        for (int i = 0; i < count; i++) {
            Pixel *dest = top + i * (H + Gap) * W;
            overlay.tag(dest, i);
            renderer.draw(dest, takes[i], f, camera);
        }
        if (f == poster) {
            ofstream still(argv[6], ios::binary);
            still.exceptions(ios::badbit | ios::failbit);
            send(still, image, height);
            still.close();
        }
        send(cout, image, height);
    }

    cout.flush();
    return cout ? 0 : 1;
} catch (const exception &e) {
    fprintf(stderr, "Footwork renderer: %s\n", e.what());
    return 1;
}
