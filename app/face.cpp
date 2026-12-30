#include "face.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <numeric>

namespace ui {
bool named(const char* games, const char* id); // game.cpp
namespace {
#include "shells.inc"
#include "face.inc"

float smooth(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }
bool meet(const SDL_FRect& a, const SDL_FRect& b, float gap) { return a.x < b.x + b.w + gap && b.x < a.x + a.w + gap && a.y < b.y + b.h + gap && b.y < a.y + a.h + gap; }
SDL_FRect around(const SDL_FRect& a, const SDL_FRect& b) {
    const float x = std::min(a.x, b.x), y = std::min(a.y, b.y);
    return {x, y, std::max(a.x + a.w, b.x + b.w) - x, std::max(a.y + a.h, b.y + b.h) - y};
}
SDL_FRect grown(SDL_FRect a, float m) { return {a.x - m, a.y - m, a.w + 2 * m, a.h + 2 * m}; }
bool inside(const gw::RectF& r, const SDL_FRect& b) { const float x = b.x + b.w / 2, y = b.y + b.h / 2; return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h; }

// Which piece of a part a button is on; between them, the first.
template <class G> const auto* owner(const G& g, const SDL_FRect& b) {
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (auto& a : g.atoms) { if (inside(a.cut, b)) return &a; x0 = std::min(x0, a.cut.x); y0 = std::min(y0, a.cut.y); x1 = std::max(x1, a.cut.x + a.cut.w); y1 = std::max(y1, a.cut.y + a.cut.h); }
    return inside({x0, y0, x1 - x0, y1 - y0}, b) ? &g.atoms[0] : nullptr;
}

struct Lfsr { uint32_t s = 0x9e3779b9; uint32_t operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; } }; // the same picture every time

// The surface behind a piece, judged by its edges: what lies on it is what differs. rgb per pixel.
struct Ground {
    int w, h;
    std::vector<float> top, bottom, left, right; // 3 values per pixel along the edge
    static std::vector<float> edge(const std::vector<uint8_t>& p, int w, int n, int step, const std::vector<int>& starts) {
        // Medians of short stretches, so that something printed there does not count, then straight lines between them
        const int len = std::max(8, n / 7), parts = std::max(1, n / len);
        std::vector<float> mids(size_t(parts) * 3), out(size_t(n) * 3);
        for (int i = 0; i < parts; i++) for (int c = 0; c < 3; c++) {
            std::vector<uint8_t> v;
            for (int a = n * i / parts; a < n * (i + 1) / parts; a++) for (int s : starts) v.push_back(p[size_t(s + a * step) * 4 + size_t(c)]);
            std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(v.size() / 2), v.end());
            mids[size_t(i * 3 + c)] = v[v.size() / 2];
        }
        // A stretch that is mostly something else goes by the others
        for (int c = 0; c < 3; c++) {
            std::vector<float> v;
            for (int i = 0; i < parts; i++) v.push_back(mids[size_t(i * 3 + c)]);
            std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(v.size() / 2), v.end());
            for (int i = 0; i < parts; i++) if (auto& m = mids[size_t(i * 3 + c)]; std::fabs(m - v[v.size() / 2]) > 22) m = v[v.size() / 2];
        }
        for (int a = 0; a < n; a++) {
            const float t = std::clamp((a + .5f) * parts / n - .5f, 0.f, float(parts - 1));
            const int i = std::min(int(t), parts - 1), j = std::min(i + 1, parts - 1);
            for (int c = 0; c < 3; c++) out[size_t(a * 3 + c)] = mids[size_t(i * 3 + c)] + (mids[size_t(j * 3 + c)] - mids[size_t(i * 3 + c)]) * (t - i);
        }
        (void)w;
        return out;
    }
    Ground(const std::vector<uint8_t>& p, int w_, int h_, bool flat = false) : w(w_), h(h_) {
        const int d = std::min({3, w / 2, h / 2});
        std::vector<int> t, b, l, r;
        for (int i = 0; i < d; i++) { t.push_back(i * w); b.push_back((h - 1 - i) * w); l.push_back(i); r.push_back(w - 1 - i); }
        top = edge(p, w, w, 1, t); bottom = edge(p, w, w, 1, b); left = edge(p, w, h, w, l); right = edge(p, w, h, w, r);
        if (flat) for (int c = 0; c < 3; c++) {
            std::vector<float> v;
            for (auto* e : {&top, &bottom, &left, &right}) for (size_t i = size_t(c); i < e->size(); i += 3) v.push_back((*e)[i]);
            std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(v.size() / 2), v.end());
            for (auto* e : {&top, &bottom, &left, &right}) for (size_t i = size_t(c); i < e->size(); i += 3) (*e)[i] = v[v.size() / 2];
        }
    }
    float at(int x, int y, int c) const {
        const float a = 1.f / (y + 1), b = 1.f / (h - y), l = 1.f / (x + 1), r = 1.f / (w - x);
        return (top[size_t(x * 3 + c)] * a + bottom[size_t(x * 3 + c)] * b + left[size_t(y * 3 + c)] * l + right[size_t(y * 3 + c)] * r) / (a + b + l + r);
    }
};

// How much each pixel belongs to what lies on the surface, 0 to 1, without what reaches the edge of the piece. `soft`: how far it reaches around things.
// `only`: the buttons; just what one of them is on counts.
std::vector<float> matte(const std::vector<uint8_t>& p, int w, int h, const Ground& g, float soft, float* lost = nullptr, const std::vector<SDL_FPoint>* only = nullptr) {
    const size_t n = size_t(w) * size_t(h);
    std::vector<float> d(n);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        // over 3x3, against the grain of brushed metal
        float worst = 0;
        for (int c = 0; c < 3; c++) {
            float sum = 0; int k = 0;
            for (int yy = std::max(0, y - 1); yy <= std::min(h - 1, y + 1); yy++) for (int xx = std::max(0, x - 1); xx <= std::min(w - 1, x + 1); xx++) { sum += p[(size_t(yy) * w + xx) * 4 + c]; k++; }
            worst = std::max(worst, std::fabs(sum / k - g.at(x, y, c)));
        }
        d[size_t(y) * w + x] = worst;
    }
    std::vector<float> some;
    for (size_t i = 0; i < n; i += 7) some.push_back(d[i]);
    std::nth_element(some.begin(), some.begin() + std::ptrdiff_t(some.size() / 3), some.end());
    const float limit = std::clamp(some[some.size() / 3] * 4.5f, 17.f, 34.f);
    std::vector<int> id(n, 0);
    std::vector<size_t> stack;
    std::vector<char> good{0};
    size_t in = 0, off = 0;
    for (size_t i = 0; i < n; i++) {
        if (id[i] || d[i] < limit) continue;
        const int me = int(good.size());
        size_t count = 0;
        float strong = 0;
        bool out = false;
        int left = w, right = 0, high = h, low = 0;
        stack.push_back(i);
        id[i] = me;
        while (!stack.empty()) {
            const size_t j = stack.back();
            stack.pop_back();
            count++;
            strong = std::max(strong, d[j]);
            const int x = int(j % size_t(w)), y = int(j / size_t(w));
            left = std::min(left, x); right = std::max(right, x); high = std::min(high, y); low = std::max(low, y);
            out |= x < 2 || y < 2 || x >= w - 2 || y >= h - 2;
            for (int yy = std::max(0, y - 1); yy <= std::min(h - 1, y + 1); yy++) for (int xx = std::max(0, x - 1); xx <= std::min(w - 1, x + 1); xx++) {
                const size_t q = size_t(yy) * w + xx;
                if (!id[q] && d[q] >= limit) { id[q] = me; stack.push_back(q); }
            }
        }
        (out ? off : in) += count;
        if (only && std::none_of(only->begin(), only->end(), [&](const SDL_FPoint& b) { return b.x > left && b.x < right && b.y > high && b.y < low; })) { good.push_back(false); continue; }
        good.push_back((only || !out) && count > size_t(std::max(4.f, soft * soft * .25f)) && strong > limit * 1.7f); // not just a stain
    }
    if (lost) *lost = float(off) / std::max<size_t>(1, in);
    // What is inside of something belongs to it
    std::vector<char> outside(n, 0);
    const auto spread = [&](size_t i) { if (!outside[i] && !good[size_t(id[i])]) { outside[i] = 1; stack.push_back(i); } };
    for (int x = 0; x < w; x++) { spread(size_t(x)); spread(n - 1 - size_t(x)); }
    for (int y = 0; y < h; y++) { spread(size_t(y) * w); spread(size_t(y) * w + w - 1); }
    while (!stack.empty()) {
        const size_t j = stack.back();
        stack.pop_back();
        const int x = int(j % size_t(w)), y = int(j / size_t(w));
        if (x > 0) spread(j - 1);
        if (x + 1 < w) spread(j + 1);
        if (y > 0) spread(j - w);
        if (y + 1 < h) spread(j + w);
    }
    // Distance to the nearest thing that counts, in two sweeps
    std::vector<float> near(n, 1e6f);
    for (size_t i = 0; i < n; i++) if (!outside[i]) near[i] = 0;
    const auto look = [&](int x, int y, int dx, int dy, float far) { const int a = x + dx, b = y + dy; if (a >= 0 && b >= 0 && a < w && b < h) { auto& v = near[size_t(y) * w + x]; v = std::min(v, near[size_t(b) * w + a] + far); } };
    for (int y = 0; y < h; y++) { for (int x = 0; x < w; x++) { look(x, y, -1, 0, 1); look(x, y, 0, -1, 1); look(x, y, -1, -1, 1.414f); look(x, y, 1, -1, 1.414f); } }
    for (int y = h - 1; y >= 0; y--) { for (int x = w - 1; x >= 0; x--) { look(x, y, 1, 0, 1); look(x, y, 0, 1, 1); look(x, y, 1, 1, 1.414f); look(x, y, -1, 1, 1.414f); } }
    for (size_t i = 0; i < n; i++) near[i] = outside[i] && id[i] ? 0 : 1 - smooth((near[i] - soft * .45f) / (soft * .55f));
    return near;
}

// Signed distance to a rounded box: below 0 inside.
float rounded(const SDL_FRect& b, float radius, float x, float y) {
    const float qx = std::fabs(x - b.x - b.w / 2) - b.w / 2 + radius, qy = std::fabs(y - b.y - b.h / 2) - b.h / 2 + radius;
    return std::hypot(std::max(qx, 0.f), std::max(qy, 0.f)) + std::min(std::max(qx, qy), 0.f) - radius;
}
float to_line(float x, float y, float x0, float y0, float x1, float y1) {
    const float dx = x1 - x0, dy = y1 - y0, t = std::clamp(((x - x0) * dx + (y - y0) * dy) / std::max(1e-6f, dx * dx + dy * dy), 0.f, 1.f);
    return std::hypot(x - x0 - dx * t, y - y0 - dy * t);
}
float shape(const std::vector<SDL_FPoint>& p, float x, float y) { // signed distance to a polygon
    float d = 1e9f;
    bool in = false;
    for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) {
        d = std::min(d, to_line(x, y, p[j].x, p[j].y, p[i].x, p[i].y));
        if ((p[i].y > y) != (p[j].y > y) && x < (p[j].x - p[i].x) * (y - p[i].y) / (p[j].y - p[i].y) + p[i].x) in = !in;
    }
    return in ? -d : d;
}
// The buttons on a piece, in the pixels it is read with.
std::vector<SDL_FPoint> middles(const std::vector<HitArea>& all, const gw::RectF& cut, int w, int h) {
    std::vector<SDL_FPoint> to;
    for (auto& b : all) if (inside(cut, b.box)) to.push_back({(b.box.x + b.box.w / 2 - cut.x) / cut.w * w, (b.box.y + b.box.h / 2 - cut.y) / cut.h * h});
    return to;
}
} // namespace

// The parts this artwork has, and how much of each there is to see.
bool Face::load(SDL_Renderer* r, GameView& v) {
    if (loaded_ == &v && loaded_view_ == v.data->view) return !groups_.empty();
    loaded_ = &v;
    loaded_view_ = v.data->view;
    groups_.clear();
    columns_.clear();
    rows_.clear();
    const gw::RectF* unit = v.unit_box();
    if (!unit) return false;
    const auto& info = *v.data->info;
    const float ratio = unit->w / unit->h;
    const auto all = v.places();
    const auto include = [](Group& g, const Atom& a) {
        const auto s2 = moved(a, a.seen);
        if (g.atoms.empty()) g.all = s2;
        else { const auto u = around({g.all.x, g.all.y, g.all.w, g.all.h}, {s2.x, s2.y, s2.w, s2.h}); g.all = {u.x, u.y, u.w, u.h}; }
        g.atoms.push_back(a);
    };
    for (int part = 0; part <= int(Part::Second); part++) {
        const char* list = nullptr;
        for (auto& s : kFace) {
            if (int(s.part) != part || std::fabs(ratio / s.shape - 1) > .03f || (list ? std::strcmp(list, s.games) != 0 : !named(s.games, info.id))) continue;
            list = s.games;
            if (s.x1 <= s.x0) continue; // this game has none
            Atom a{{unit->x + unit->w * s.x0, unit->y + unit->h * s.y0, unit->w * (s.x1 - s.x0), unit->h * (s.y1 - s.y0)}, part, s.flags, s.down * unit->h, s.right * unit->w, s.zoom, {}, {}, {}};
            auto& g = groups_[part];
            if (g.atoms.empty()) { g.size = s.size * unit->w; g.mm = s.mm; }
            g.flags |= s.flags;
            if (s.part == Part::Second) second_ = s.flags;
            a.seen = a.cut;
            if (part < int(Part::Base) && !(s.flags & (fHard | fBand | fKeep))) { // without the empty surface around it
                const float k = 420 / std::max(a.cut.w, a.cut.h);
                const int w = std::max(8, int(a.cut.w * k)), h = std::max(8, int(a.cut.h * k));
                const auto px = v.read(r, a.cut, w, h);
                if (px.empty()) return false;
                float lost = 0;
                const auto on = middles(all, a.cut, w, h);
                const auto m = matte(px, w, h, Ground(px, w, h, s.flags & fFlat), 2, &lost, s.flags & fOnly ? &on : nullptr);
                if (part > int(Part::Name) && lost > .1f) continue; // only a piece of it is in there
                const auto trim = [&](int from, int to, gw::RectF& seen) {
                    int x0 = w, y0 = h, x1 = 0, y1 = 0;
                    for (int y = from; y < to; y++) for (int x = 0; x < w; x++) if (m[size_t(y) * w + x] > .9f) { x0 = std::min(x0, x); x1 = std::max(x1, x + 1); y0 = std::min(y0, y); y1 = std::max(y1, y + 1); }
                    if (x1 <= x0) return false;
                    seen = {a.cut.x + x0 / float(w) * a.cut.w, a.cut.y + y0 / float(h) * a.cut.h, (x1 - x0) / float(w) * a.cut.w, (y1 - y0) / float(h) * a.cut.h};
                    return true;
                };
                if (!trim(0, h, a.seen)) continue; // nothing there
                if (part <= int(Part::Right)) {
                    const int cells = 30;
                    for (int cy = 0; cy < cells; cy++) for (int cx = 0; cx < cells; cx++) {
                        bool any = false;
                        for (int y = h * cy / cells; y < h * (cy + 1) / cells && !any; y++) for (int x = w * cx / cells; x < w * (cx + 1) / cells && !any; x++) any = m[size_t(y) * w + x] > .5f;
                        if (any) a.bits.push_back({cx / float(cells), cy / float(cells), 1.f / cells, 1.f / cells});
                    }
                }
                // A column of small buttons with their names below them can also be a row: cut it where nothing is
                if ((part == int(Part::Small) || part == int(Part::Tiny)) && !s.down) {
                    std::vector<float> ys;
                    for (auto& b : all) if (inside(a.cut, b.box)) ys.push_back((b.box.y + b.box.h / 2 - a.cut.y) / a.cut.h * h);
                    std::sort(ys.begin(), ys.end());
                    std::vector<int> cuts{0};
                    bool column = ys.size() > 1;
                    const auto empty = [&](int y) { for (int x = 0; x < w; x++) if (m[size_t(y) * w + x] > .3f) return false; return true; };
                    for (size_t i = 1; i < ys.size() && column; i++) {
                        int y = int(ys[i]);
                        const int stop = int(ys[i - 1]);
                        while (y > stop && !empty(y)) y--;
                        column = y > stop + 2 && ys[i] - ys[i - 1] > h * .1f;
                        int up = y;
                        while (up > stop && empty(up - 1)) up--;
                        cuts.push_back((up + y + 1) / 2);
                    }
                    if (column) {
                        cuts.push_back(h);
                        auto& row = rows_[part];
                        row.size = g.size; row.mm = g.mm; row.flags = g.flags;
                        float x = 0;
                        for (size_t i = 0; i + 1 < cuts.size(); i++) {
                            Atom b = a;
                            if (!trim(cuts[i], cuts[i + 1], b.seen)) { rows_.erase(part); break; }
                            b.cut.y = a.cut.y + cuts[i] / float(h) * a.cut.h;
                            b.cut.h = (cuts[i + 1] - cuts[i]) / float(h) * a.cut.h;
                            b.right = x - b.seen.x;
                            b.down = -b.seen.y;
                            x += b.seen.w + unit->w * (part == int(Part::Small) ? .011f : .012f);
                            include(row, b);
                        }
                    }
                }
            }
            if (s.flags & fBand) for (auto& b : all) if (inside(a.cut, b.box)) { // the rings and what is printed beside them, on the outer side
                const float r = g.size * .78f, x = b.box.x + b.box.w / 2, y = b.box.y + b.box.h / 2;
                for (const float t : {0.f, .38f, .7f, .92f}) { const float q = std::sqrt(1 - t * t); a.bits.push_back({(x - r * q - a.cut.x) / a.cut.w, (y - r * t - a.cut.y) / a.cut.h, 2 * r * q / a.cut.w, 2 * r * t / a.cut.h + .01f}); }
                const bool on_left = part == int(Part::Left);
                a.bits.push_back(on_left ? gw::RectF{0, 0, (x - r * .6f - a.cut.x) / a.cut.w, 1} : gw::RectF{(x + r * .6f - a.cut.x) / a.cut.w, 0, 1 - (x + r * .6f - a.cut.x) / a.cut.w, 1});
            }
            include(g, a);
        }
        if (part == int(Part::Name)) lost_name_ = list && (!groups_.count(part) || groups_[part].atoms.empty());
        if (groups_.count(part) && groups_[part].atoms.empty()) groups_.erase(part);
    }
    columns_ = groups_;
    family_ = -1;
    for (size_t i = 0; i < kFamilies.size(); i++) if (std::fabs(ratio / kFamilies[i].shape - 1) < .03f && *kFamilies[i].games && named(kFamilies[i].games, info.id)) family_ = int(i);
    if (family_ >= 0) {
        const auto columns = columns_, rows = rows_;
        find_middles(r, v);
        if (!align(v, unit->w)) { family_ = -1; columns_ = columns; rows_ = rows; }
    }
    return !groups_.empty();
}

bool Face::align(const GameView& v, float width) {
    const auto& f = kFamilies[size_t(family_)];
    const auto all = v.places();
    const auto& info = *v.data->info;
    if (const int t = int(Part::Tiny); rows_.count(int(Part::Small)) && !rows_.count(t) && columns_.count(t)) rows_[t] = columns_[t]; // just ACL
    for (auto* set : {&columns_, &rows_}) for (auto& [part, g] : *set) {
        const bool tiny = part == int(Part::Tiny), small = part == int(Part::Small), row = set == &rows_;
        if (part > int(Part::Tiny)) continue;
        const float u = tiny ? width / 100 : g.size / g.mm; // view units for one of the table
        if (row) { // at even distances: first the last one, or ACL, at 0
            float x = small ? f.pitch * u : 0;
            for (auto a = g.atoms.rbegin(); a != g.atoms.rend(); ++a) for (auto& h : all) if (inside(a->cut, h.box)) {
                a->right = x - h.box.x - h.box.w / 2;
                a->down = -h.box.y - h.box.h / 2;
                x -= (small ? f.pitch : f.tiny_pitch) * u;
                break;
            }
        }
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        SDL_FRect has{};
        for (auto& a : g.atoms) { const auto b = moved(a, a.seen); has = &a == &g.atoms[0] ? SDL_FRect{b.x, b.y, b.w, b.h} : around(has, {b.x, b.y, b.w, b.h}); }
        for (auto& h : all) if (const auto* a = owner(g, h.box); a && (!tiny || info.inputs[h.input].action == gw::Action::Acl)) {
            const auto c = middle_of(h);
            const auto b = moved(*a, {c.x, c.y, 0, 0});
            x0 = std::min(x0, b.x); x1 = std::max(x1, b.x); y0 = std::min(y0, b.y); y1 = std::max(y1, b.y);
        }
        if (x1 < x0) return false;
        if (g.flags & fBand && part == int(Part::Right)) { // the lines meet
            y0 = 1e9f; y1 = -1e9f;
            for (auto& h : all) if (owner(columns_[int(Part::Left)], h.box)) { const float y = middle_of(h).y; y0 = std::min(y0, y); y1 = std::max(y1, y); }
        }
        const float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
        const auto& b = part == int(Part::Left) ? f.left : part == int(Part::Right) ? f.right : row || f.column.w == 0 ? tiny ? f.tiny : f.small : tiny ? f.tiny_column : f.column;
        if (b.w <= b.x) continue; // each its own
        const gw::RectF box{cx + b.x * u, cy + b.y * u, (b.w - b.x) * u, (b.h - b.y) * u};
        const float over = 1.1f * u;
        if (!(g.flags & fBand) && (has.x < box.x - over || has.y < box.y - over || has.x + has.w > box.x + box.w + over || has.y + has.h > box.y + box.h + over)) {
            SDL_Log("%s: part %d of the unit is larger than others of its kind", info.id, part);
            return false;
        }
        g.all = box;
    }
    return true;
}

SDL_FPoint Face::middle_of(const HitArea& h) const {
    if (const auto i = middles_.find(h.input); i != middles_.end()) return i->second;
    return {h.box.x + h.box.w / 2, h.box.y + h.box.h / 2};
}

// The areas to touch are often a little beside the button itself. Its rings are what one sees: the middle is where the picture changes
// most evenly all around.
void Face::find_middles(SDL_Renderer* r, GameView& v) {
    middles_.clear();
    for (const Part p : {Part::Left, Part::Right}) {
        const auto it = columns_.find(int(p));
        if (it == columns_.end() || it->second.mm != kRound) continue;
        const auto& g = it->second;
        std::vector<HitArea> on;
        for (auto& h : v.places()) if (owner(g, h.box)) on.push_back(h);
        const bool ring = on.size() == 1 || (on.size() == 2 && std::fabs(on[0].box.x - on[1].box.x) < g.size);
        for (auto& h : on) {
            const int n = 240;                   // pixels for three buttons side by side
            const float side = g.size * 3, k = n / side, cap = g.size * k / 2;
            const SDL_FPoint c{h.box.x + h.box.w / 2, h.box.y + h.box.h / 2};
            const auto px = v.read(r, {c.x - side / 2, c.y - side / 2, side, side}, n, n);
            if (px.empty()) continue;
            static constexpr int turns = 32; // static: the lambda below needs it as a constant, and MSVC insists
            float cs[turns], sn[turns];
            for (int i = 0; i < turns; i++) { cs[i] = std::cos(i * 6.2831853f / turns); sn[i] = std::sin(i * 6.2831853f / turns); }
            const auto rate = [&](float x, float y) {
                float sum = 0;
                float last[turns][3] = {};
                for (float q = cap * .7f; q < cap * 1.65f; q += 2) {
                    float mean[3] = {};
                    for (int i = 0; i < turns; i++) {
                        const float fx = std::clamp(x + cs[i] * q, 0.f, n - 1.01f), fy = std::clamp(y + sn[i] * q, 0.f, n - 1.01f);
                        const int ix = int(fx), iy = int(fy);
                        const float u = fx - ix, w = fy - iy;
                        for (int j = 0; j < 3; j++) {
                            const auto at = [&](int a, int b) { return float(px[(size_t(iy + b) * n + ix + a) * 4 + j]); };
                            const float now = (at(0, 0) * (1 - u) + at(1, 0) * u) * (1 - w) + (at(0, 1) * (1 - u) + at(1, 1) * u) * w;
                            mean[j] += now - last[i][j];
                            last[i][j] = now;
                        }
                    }
                    if (q > cap * .7f) for (const float m : mean) sum += m * m;
                }
                return sum;
            };
            float best = -1, bx = n / 2.f, by = n / 2.f;
            for (const float step : {4.f, 2.f, 1.f, .5f}) {
                const float x0 = bx, y0 = by, far = step == 4 ? 20 : step * 2;
                for (float y = y0 - far; y <= y0 + far; y += step) for (float x = x0 - far; x <= x0 + far; x += step) if (const float s = rate(x, y); s > best) { best = s; bx = x; by = y; }
            }
            if (ring) { // the cap is a little beside the middle of its ring in some pictures, so sideways the outer edge of the ring counts
                std::vector<float> seen;
                for (int o = -5; o <= 5; o++) {
                    const int y = int(by + o * cap * .1f);
                    const auto edge = [&](int way) {
                        int x = std::clamp(int(bx + way * cap * 1.72f), 0, n - 1);
                        const uint8_t* out = &px[(size_t(y) * n + x) * 4];
                        const auto far = [&] { const uint8_t* p = &px[(size_t(y) * n + x) * 4]; return std::max({std::abs(p[0] - out[0]), std::abs(p[1] - out[1]), std::abs(p[2] - out[2])}); };
                        while (std::fabs(x - bx) > cap * .9f && far() < 30) x -= way;
                        return float(x);
                    };
                    seen.push_back((edge(-1) + edge(1)) / 2);
                }
                std::nth_element(seen.begin(), seen.begin() + 5, seen.end());
                if (std::fabs(seen[5] - bx) < cap * .1f) bx = seen[5];
            }
            middles_[h.input] = {c.x + (bx - n / 2.f) / k, c.y + (by - n / 2.f) / k};
        }
    }
}

std::string Face::spots() const {
    std::string r;
    const auto add = [&](const std::string& what, const SDL_FRect& b) { char t[120]; std::snprintf(t, sizeof t, " %s %.2f %.2f %.2f %.2f;", what.c_str(), (b.x - want_.area.x) / want_.mm, (b.y - want_.area.y) / want_.mm, b.w / want_.mm, b.h / want_.mm); r += t; };
    add("display", want_.area);
    add("menu", sign_);
    const char* names[] = {"left", "right", "small", "tiny", "name", "logo", "art", "art2"};
    for (auto& [part, g] : groups_) if (part < int(Part::Base) && g.box.w > 0) {
        if (part < int(Part::Name)) { add(names[part], g.box); continue; }
        for (auto& a : g.atoms) { const auto to = moved(a, a.seen); add(names[part], {g.atoms[0].box.x + (to.x - moved(g.atoms[0], g.atoms[0].cut).x) * g.k, g.atoms[0].box.y + (to.y - moved(g.atoms[0], g.atoms[0].cut).y) * g.k, to.w * g.k, to.h * g.k}); }
    }
    for (auto& s : sizes) if (s.at.x >= 0) add("size" + std::to_string(s.input), {s.at.x - s.w * want_.mm / 2, s.at.y - s.w * want_.mm / 2, s.w * want_.mm, s.w * want_.mm});
    for (auto& h : hits) add("hit" + std::to_string(h.input) + (loaded_ && loaded_->data->info->inputs[h.input].action < gw::Action::GameA ? "p" : "s"), h.box);
    return r;
}

std::vector<SDL_FRect> Face::solid(bool left) const {
    const auto& f = kFamilies[size_t(family_)];
    const auto it = groups_.find(int(left ? Part::Left : Part::Right));
    if (it == groups_.end()) return {};
    const auto& g = it->second;
    const auto& b = left ? f.left : f.right;
    const float u = g.k * g.size / g.mm, pad = f.pad * want_.mm;
    const bool mirror = std::fabs(f.right.w - f.right.x - f.left.w + f.left.x) < 3;
    if (f.solid.empty() || (!left && !mirror)) return {grown(g.box, pad)};
    const float cx = g.box.x - b.x * u, cy = g.box.y - b.y * u;
    std::vector<SDL_FRect> r;
    for (auto& s : f.solid) r.push_back({cx + (left ? s.x : -s.w) * u, cy + s.y * u, (s.w - s.x) * u, (s.h - s.y) * u});
    if (mirror) for (auto& h : hits) { // and the rings
        const float x = h.box.x + h.box.w / 2, y = h.box.y + h.box.h / 2, q = 9.3f * u;
        if (x > g.box.x && x < g.box.x + g.box.w && y > g.box.y && y < g.box.y + g.box.h) for (const float t : {.3f, .6f, .85f, 1.f}) { const float c = std::sqrt(1 - (t - .15f) * (t - .15f)); r.push_back({x - q * c, y - q * t, 2 * q * c, 2 * q * t}); }
    }
    return r;
}

gw::RectF Face::moved(const Atom& a, const gw::RectF& p) {
    const float cx = a.cut.x + a.cut.w / 2, cy = a.cut.y + a.cut.h / 2;
    return {cx + (p.x - cx) * a.zoom + a.right, cy + (p.y - cy) * a.zoom + a.down, p.w * a.zoom, p.h * a.zoom};
}

void Face::place(Group& g, float x, float y) {
    g.box = {x, y, g.all.w * g.k, g.all.h * g.k};
    for (auto& a : g.atoms) { const auto to = moved(a, a.cut); a.box = {std::round(x + (to.x - g.all.x) * g.k), std::round(y + (to.y - g.all.y) * g.k), std::round(to.w * g.k), std::round(to.h * g.k)}; }
}

// The name of the game has to fit as well: for that the buttons may get a little smaller.
bool Face::plan(SDL_Renderer* r, GameView& v, const Want& want, SDL_FRect& rest) {
    if (want.buttons && rounds_game(*v.data->info)) return arrange_rounds(r, v, want, rest);
    rounds_.clear();
    downs_.clear();
    strict_ = has_name = has_logo_ = false;
    if (!arrange(r, v, want, rest, 0)) return false;
    if (!want.buttons || want.sides) return true;
    if (family_ >= 0) { // smaller buttons rather than the name somewhere else than on the others
        strict_ = true;
        for (int less = 0; less < 4 && !(has_name && has_logo_); less++) { if (!arrange(r, v, want, rest, less)) continue; least_ = .85f; logos(want.holes); }
        if (has_name && has_logo_) return true;
        strict_ = false;
    }
    const std::pair<int, float> ways[] = {{0, .62f}, {1, .56f}, {2, .56f}, {3, .56f}, {0, .5f}, {2, .5f}, {3, .5f}, {2, .4f}, {3, .4f}};
    for (auto& [less, least] : ways) {
        if (!arrange(r, v, want, rest, less)) continue;
        least_ = least;
        logos(want.holes);
        if (has_name && (has_logo_ || least < .5f)) break;
    }
    if (!has_logo_) { // then just the name
        for (auto& [less, least] : ways) { if (!arrange(r, v, want, rest, less)) continue; least_ = least; logos(want.holes); if (has_name) break; }
    }
    least_ = .4f;
    return has_name || arrange(r, v, want, rest, 0);
}

bool Face::arrange(SDL_Renderer* r, GameView& v, const Want& want, SDL_FRect& rest, int less) {
    float large = less > 2 && family_ >= 0 ? 11.6f / kRound : less > 1 ? 12 / kRound : less ? 12.5f / kRound : 1;
    float little = less ? 8.5f / kPill : 1;
    want_ = want;
    hits.clear();
    sizes.clear();
    plates_.clear();
    fields_.clear();
    second_ = 0;
    menu = sign_ = {};
    picture_.reset();
    if (!load(r, v)) return false;
    groups_ = columns_;
    if (const auto s = groups_.find(int(Part::Second)); s != groups_.end()) second_ = s->second.flags;
    for (auto& [part, g] : groups_) g.box = {};
    const float mm = want.mm;
    const auto& A = want.area;
    float low_room = A.h;
    for (auto& h : want.holes) low_room = std::min(low_room, A.y + A.h - h.y - h.h);
    const bool tight = want.buttons && (want.sides || low_room < 45 * mm);
    float m = 0, gap = 0;
    flip_ = tight && second_ & fBottom; // no room for both surfaces
    if (flip_) second_ = 0;
    const auto get = [&](Part p) { const auto g = groups_.find(int(p)); return g == groups_.end() ? nullptr : &g->second; };
    Group *l = get(Part::Left), *rr = get(Part::Right), *s = get(Part::Small), *t = get(Part::Tiny); // s and t change below
    const auto& info = *v.data->info;
    const auto all = v.places();
    if (want.buttons) { // is every button needed to play there?
        for (int i = 0; i < info.input_count; i++) {
            if (info.inputs[i].action >= gw::Action::Alarm) continue;
            bool on = false;
            for (auto& h : all) if (h.input == i) for (auto* g : {l, rr, s, t}) if (g) on |= owner(*g, h.box) != nullptr;
            if (!on) { return false; }
        }
        if (!l || !s) return false;
    }
    // The app's own button, in the first corner that is free
    const float corner = tight && !want.sides ? 1.6f * mm : 2 * mm;
    const SDL_FRect sign{0, 0, 8.6f * mm, 5.8f * mm};
    const auto put_menu = [&](float x, float y) { sign_ = {x, y, sign.w, sign.h}; menu = grown(sign_, 1.7f * mm); };
    const auto free = [&](const SDL_FRect& b, float away) { const auto hits = [&](const SDL_FRect& h) { return meet(b, h, away); }; return std::none_of(want.holes.begin(), want.holes.end(), hits) && std::none_of(want.keep.begin(), want.keep.end(), hits); };
    if (want.menu) {
        put_menu(A.x + corner, A.y + corner);
        if (!free(sign_, mm)) { // beside an LCD at the top: smaller, in what there is
            float side = 1e9f, low = A.y;
            for (auto& h : want.holes) { side = std::min(side, h.x - A.x); low = std::max(low, h.y + h.h); }
            if (side >= 7.2f * mm) { const float w = std::min(sign.w, side - 2.4f * mm); sign_ = {A.x + (side - 1.1f * mm - w) / 2, A.y + corner, w, sign.h}; menu = {A.x, sign_.y - 1.7f * mm, std::max(side, 9 * mm), sign.h + 3.4f * mm}; }
            else put_menu(A.x + corner, low + 1.8f * mm);
            if (!free(sign_, mm * .5f)) sign_ = menu = {}; // no room; the names of the buttons have one too
        }
    }
    if (!want.buttons) return true;
    const FaceFamily* family = family_ < 0 ? nullptr : &kFamilies[size_t(family_)];
    if (family && family->left.w == 0) little = 8.5f / kPill; // alike, although the large ones differ
    const bool padded = second_ & fEach || (family && family->pad > 0);
    const bool each = second_ & fEach, under = second_ & fUnder, lower = second_ & fBottom, top = second_ & fTop, plated = second_ & fRow;
    // Everything can move closer together before a button gets smaller
    bool close = false;
    float plate = 0, pad = 0, edge = 0; // pad: the surface that shows around the parts on the second one
    const auto space = [&](bool c) {
        close = c;
        m = tight && !want.sides ? 1.6f * mm : c ? 2 * mm : 3 * mm;
        gap = tight ? 1.8f * mm : c ? 1.5f * mm : 2.4f * mm;
        plate = plated ? (c ? 1.2f : 1.9f) * mm : 0;
        pad = padded ? 2.6f * mm : under ? (c ? 1.6f : 2.4f) * mm : lower ? 2 * mm : 0;
        edge = padded || under ? (c ? 1.5f : 2.f) * mm + pad : m;
    };
    space(false);
    const bool band = l->flags & fBand && !family, column = s->all.x + s->all.w / 2 > v.unit_box()->x + v.unit_box()->w * .65f, left_small = s->all.x + s->all.w / 2 < v.unit_box()->x + v.unit_box()->w * .35f;
    // The middle of the buttons of a part, from its top, in view units
    const auto middle = [&](const Group& g) {
        if (family) if (const auto& b = &g == l ? family->left : family->right; b.w > b.x) return -b.y * g.size / g.mm;
        float y0 = 1e9f, y1 = -1e9f;
        for (auto& h : all) if (const auto* a = owner(g, h.box); a && info.inputs[h.input].action < gw::Action::GameA) { const auto b = moved(*a, {h.box.x, h.box.y, h.box.w, h.box.h}); y0 = std::min(y0, b.y); y1 = std::max(y1, b.y + b.h); }
        return y1 > y0 ? (y0 + y1) / 2 - g.all.y : g.all.h / 2;
    };
    SDL_FRect small{};
    bool adrift = false; // ACL and Alarm are away from the small ones
    const bool part = want.sides || tight || A.w < 70 * mm; // not a whole display: whatever fits
    int mode = 0; // 0: the small ones as on the unit, 1: in a row, 2: as on the unit, but between the thumbs
    const auto lay = [&](float f, float ks) { // f: the large buttons, ks: pixels per view unit for the small ones
        adrift = false;
        l->k = l->mm * mm / l->size * f;
        const float wl = l->all.w * l->k, ml = middle(*l) * l->k, bl = l->all.h * l->k - ml;
        float wr = 0, mr = 0, br = 0;
        if (rr) { rr->k = rr->mm * mm / rr->size * f; wr = rr->all.w * rr->k; mr = (band ? middle(*l) + l->all.y - rr->all.y : middle(*rr)) * rr->k; br = rr->all.h * rr->k - mr; }
        const float spare = A.w - wl - wr - 2 * edge, in = want.sides || band || close || mode == 2 || less > 1 ? 0 : std::clamp(spare * .16f, 0.f, under ? 1 * mm : 5 * mm);
        const float left = band ? A.x : A.x + edge + in, right = A.x + A.w - (band ? 0 : edge + in);
        if (spare < (padded ? 2 * pad + 2 * mm : 3 * mm)) return false;
        const bool apart = under && std::any_of(l->atoms.begin(), l->atoms.end(), [](const Atom& a) { return !(a.flags & fSecond); });
        const float line = A.y + A.h - (band ? m : apart ? 2 * mm : edge) - std::max(bl, br); // the buttons of both thumbs are level
        place(*l, left, line - ml);
        if (rr) place(*rr, right - wr, line - mr);
        // The small ones, with ACL and Alarm beside them
        s->k = ks;
        const float kt = ks * (column ? .84f : family && !family->after && !under ? .6f : t && t->all.w > s->all.w * .4f ? .64f : .8f), sw = s->all.w * ks, sh = s->all.h * ks;
        bool with = t; // ACL and Alarm beside them, or somewhere on their own
        float tw = 0, tg = 0, w = 0, h = 0;
        const auto measure = [&] { tw = with ? t->all.w * kt : 0; tg = with ? 1.2f * mm : 0; w = sw + tg + tw + 2 * plate; h = std::max(sh, with ? t->all.h * kt : 0) + 2 * plate; };
        measure();
        const auto put = [&](float x, float y) {
            small = {x, y, w, h};
            const bool after = !with || (family ? family->after : t->all.x > s->all.x);
            x += plate;
            place(*s, after ? x : x + tw + tg, y + (h - sh) / 2);
            if (with) { t->k = kt; place(*t, after ? x + sw + tg : x, y + (h - t->all.h * kt) / 2); }
        };
        std::vector<SDL_FRect> taken;
        if (want.menu) taken.push_back(sign_);
        taken.push_back(padded ? grown(l->box, pad) : l->box);
        if (rr) taken.push_back(padded ? grown(rr->box, pad) : rr->box);
        if (under) { auto f2 = grown(rr ? around(l->box, rr->box) : l->box, pad); f2.x = A.x; f2.w = A.w; taken = {want.menu ? sign_ : f2, f2}; }
        if (lower && !family) { const float y = std::min(l->box.y, rr ? rr->box.y : 1e9f) - pad; taken.push_back({A.x, y, A.w, A.h}); }
        if (band) taken.push_back({A.x, l->box.y, A.w, l->box.h});
        const auto ok = [&](float x, float y) {
            const SDL_FRect b{x, y, w, h};
            if (x < A.x + m - 1 || y < A.y + 2 * mm - 1 || x + w > A.x + A.w - (family ? 2 * mm : m) + 1 || y + h > A.y + A.h - std::min(m, 2 * mm) + 1 || !free(b, tight ? 1.5f * mm : gap)) return false;
            return std::none_of(taken.begin(), taken.end(), [&](const SDL_FRect& o) { return meet(b, o, gap * (&o == &taken[0] && !close ? 1.f : .8f)); });
        };
        if (want.sides) {
            const bool stands = under || w <= std::max(wl, wr) * 1.4f; // above a thumb's; otherwise below the game
            const float colr = std::max(wr, stands && !left_small ? w : 0), coll = std::max({wl, stands && left_small ? w : 0, want.menu ? sign_.w : 0});
            const float side = band ? m : std::max(m, edge), w0 = coll + colr + 2 * side + 2 * gap;
            if (A.w - w0 < A.w * .4f) return false;
            rest = {A.x + side + coll + gap, A.y, A.w - w0, A.h};
            if (stands) {
                const float x = left_small ? A.x + m : A.x + A.w - m - w, yy = left_small && want.menu ? menu.y + menu.h + mm : A.y + m;
                if (!ok(x, yy)) return false;
                put(x, yy);
            } else if (h > A.h * .4f) { // too tall for below the game: next to a thumb's
                const float x = rest.x + rest.w - w, yy = A.y + A.h - m - h;
                if (rest.w - w - gap < A.w * .3f || !ok(x, yy)) return false;
                put(x, yy);
                rest.w -= w + gap;
            } else {
                const float yy = A.y + A.h - 2 * mm - h, x = rest.x + (rest.w - w) / 2;
                if (w > rest.w || !ok(x, yy)) return false;
                put(x, yy);
                rest.h = yy - gap - A.y;
            }
            return !want.menu || (!meet(l->box, sign_, gap * .6f) && !(rr && meet(rr->box, sign_, gap * .6f)));
        }
        if (want.menu && (meet(l->box, sign_, gap * .6f) || (padded && meet(grown(l->box, pad), sign_, mm)))) return false;
        for (auto& b : {l, rr}) if (b && (!free(b->box, gap * .6f) || b->box.y < A.y + 2 * mm)) return false;
        const float below = want.menu ? sign_.y + sign_.h + gap : A.y + m, top_y = A.y + (top ? 2.4f * mm : family && !part ? corner : m);
        const auto put_small = [&] {
            const float x2 = A.x + A.w - (family && !part ? corner : m) - w, mid2 = A.x + (A.w - w) / 2;
            const float over2 = rr ? std::clamp(rr->box.x + rr->box.w / 2 - w / 2, A.x + m, std::max(A.x + m, x2)) : x2;
            const float centre = rr ? (l->box.x + l->box.w + rr->box.x - w) / 2 : x2;
            std::vector<SDL_FPoint> spots;
            if (family && !part && !under && mode != 2 && !left_small) spots = {{x2, top_y}};
            else if (mode == 2) { spots = {{centre, A.y + A.h - m - h}, {centre, A.y + (A.h - h) / 2}}; if (!rr) spots.push_back({x2, top_y}); }
            else if (left_small) spots = {{A.x + m, below}, {want.menu ? sign_.x + sign_.w + gap : A.x + m, top_y}, {mid2, top_y}, {x2, top_y}};
            else if (column && mode == 0) spots = {{over2, top_y}, {x2, top_y}};
            else spots = {{mid2, top_y}, {x2, top_y}, {mid2, below}, {x2, below}};
            for (auto& p : spots) if (ok(p.x, p.y)) { put(p.x, p.y); return true; }
            return false;
        };
        if (put_small()) return true;
        if (!t || t->flags & fSecond || (family && !part && !under && !family->after)) return false;
        // ACL and Alarm on their own, but still beside the small buttons, as on the units: not in the middle of the others
        with = false;
        measure();
        const auto before = taken;
        const float x2 = A.x + A.w - m - w, near = std::min(gap, 1.4f * mm);
        std::vector<SDL_FPoint> spots{{A.x + (A.w - w) / 2, top_y}, {x2, top_y}, {x2, top_y + 1.5f * mm}, {(A.x + (A.w - w) / 2 + x2) / 2, top_y}};
        if (column && mode == 0) spots.clear(); // on the right, as on the unit
        for (const bool beside : {true, false}) for (const float shrink : {1.f, .88f, .78f, .7f}) for (size_t i = 0; i <= spots.size(); i++) {
            taken = before;
            if (i == spots.size() ? !put_small() : !ok(spots[i].x, spots[i].y)) continue;
            if (i < spots.size()) { if (mode == 2) continue; put(spots[i].x, spots[i].y); }
            taken.push_back(small);
            t->k = kt * shrink;
            const float tw2 = t->all.w * t->k, th2 = t->all.h * t->k;
            float nearest = 1e9f;
            SDL_FPoint to{};
            for (float ty = A.y + 1.5f * mm; ty + th2 <= A.y + A.h - m; ty += mm * .5f) for (float tx = A.x + 1.6f * mm; tx + tw2 <= A.x + A.w - 1.6f * mm; tx += mm * .5f) {
                const SDL_FRect b{tx, ty, tw2, th2};
                if (beside && (ty + th2 / 2 < small.y || ty + th2 / 2 > small.y + small.h)) continue;
                const float far = std::hypot(std::max({small.x - tx - tw2, tx - small.x - small.w, 0.f}), std::max({small.y - ty - th2, ty - small.y - small.h, 0.f})) * 4 + std::hypot(tx + tw2 / 2 - small.x - small.w / 2, ty + th2 / 2 - small.y - small.h / 2) * .3f;
                if (far < nearest && free(b, near) && std::none_of(taken.begin(), taken.end(), [&](const SDL_FRect& o) { return meet(b, o, near); })) { nearest = far; to = {tx, ty}; }
            }
            if (nearest < 1e8f) { place(*t, to.x, to.y); adrift = !beside; return true; }
        }
        return false;
    };
    // The arrangement with the largest buttons, but rather as on the unit than not
    if (family && !part && !less) { if (l->mm == kRound) large = std::max(large, family->most / kRound); }
    struct { float score = 0, f = 0, k = 0; int mode = 0; bool close = false; } best;
    const auto choose = [&](int m2) {
        mode = m2;
        for (Part p : {Part::Small, Part::Tiny}) {
            const auto& from = mode == 1 && rows_.count(int(p)) ? rows_ : columns_;
            if (const auto g = from.find(int(p)); g != from.end()) groups_[int(p)] = g->second;
        }
        s = get(Part::Small);
        t = get(Part::Tiny);
    };
    for (int m2 : {0, 1, 2}) {
        if ((m2 == 1 && !rows_.count(int(Part::Small))) || (m2 == 2 && want.sides) || (m2 != 1 && family && family->pitch > 0 && !part)) continue;
        choose(m2);
        // How close the closest two of Game A and so on are
        float pitch = 1e9f;
        std::vector<std::pair<int, SDL_FPoint>> at;
        for (auto& a : s->atoms) for (auto& h : all) if (inside(a.cut, h.box) && info.inputs[h.input].action >= gw::Action::GameA && info.inputs[h.input].action < gw::Action::Alarm) { const auto b = moved(a, {h.box.x, h.box.y, h.box.w, h.box.h}); at.push_back({h.input, {b.x + b.w / 2, b.y + b.h / 2}}); }
        for (auto& a : at) for (auto& b : at) if (a.first < b.first) pitch = std::min(pitch, std::hypot(a.second.x - b.second.x, a.second.y - b.second.y));
        const float full = s->mm * mm / s->size * little, least = std::min(full, (want.sides ? 7.4f : tight ? 6.3f : 9 * little) * mm / pitch), fine = std::clamp((part ? 5.6f : s->mm * little - .4f) * mm / s->size, least, full);
        for (const bool c : {false, true}) {
            if (c && (tight || want.sides)) break;
            space(c);
            const float weight = less == 3 && m2 == 0 ? .8f : (m2 == 0 ? 1 : m2 == 1 ? (part ? .93f : .99f) : part ? .84f : .93f) * (c ? part ? .97f : .99f : 1);
            for (float f = large; f > (tight ? .42f : .5f) && f * weight > best.score; f -= .02f) {
                bool done = false;
                for (float k = full;; k = std::max(least * .999f, k * .985f)) {
                    if (lay(f, k)) {
                        const float score = f * weight * (part ? (k < fine * .99f ? .85f : 1) : family ? std::pow(std::min(1.f, k / fine), 2.f) : std::min(1.f, k / fine)) * (!part && f < .92f * large ? .85f : 1) * (adrift ? .82f : 1);
                        if (score > best.score) best = {score, f, k, m2, c};
                        done = k >= fine * .99f;
                        break;
                    }
                    if (k <= least) break;
                }
                if (done) break;
            }
        }
    }
    if (best.score <= 0) { return false; }
    choose(best.mode);
    space(best.close);
    lay(best.f, best.k);

    // What the second surface covers
    if (each) for (auto* g : {l, rr}) if (g) plates_.push_back(grown(g->box, pad));
    if (plates_.size() == 2) { // alike
        const float y = std::min(plates_[0].y, plates_[1].y), y1 = std::max(plates_[0].y + plates_[0].h, plates_[1].y + plates_[1].h), w = std::max(plates_[0].w, plates_[1].w);
        if (y > (want.menu ? sign_.y + sign_.h + mm : A.y) && !meet({plates_[0].x, y, plates_[1].x + plates_[1].w - plates_[0].x, y1 - y}, small, .8f * mm)) { plates_[0].y = plates_[1].y = y; plates_[0].h = plates_[1].h = y1 - y; }
        const auto wide = [&](SDL_FRect p) { return SDL_FRect{std::clamp(p.x - (w - p.w) / 2, A.x + 1.5f * mm, A.x + A.w - 1.5f * mm - w), p.y, w, p.h}; };
        if (const auto a = wide(plates_[0]), b = wide(plates_[1]); !meet(a, b, 2 * mm) && !meet(a, small, mm) && !meet(b, small, mm)) { plates_[0] = a; plates_[1] = b; }
    }
    if (plated) plates_.push_back(small);
    if (under) {
        SDL_FRect b = l->box;
        for (auto* g : {l, rr}) if (g) for (auto& a : g->atoms) if (a.flags & fSecond) { const SDL_FRect seen{a.box.x + (a.seen.x - a.cut.x) * g->k, a.box.y + (a.seen.y - a.cut.y) * g->k, a.seen.w * g->k, a.seen.h * g->k}; b = &a == &l->atoms[0] ? seen : around(b, seen); }
        b = grown(b, pad);
        // down to the edge, unless something printed below it belongs to the other surface
        const bool more = std::any_of(l->atoms.begin(), l->atoms.end(), [](const Atom& a) { return !(a.flags & fSecond); });
        const float bottom = more ? std::min(b.y + b.h, l->atoms.back().box.y + l->atoms.back().box.h * .1f) : A.y + A.h - 2 * mm;
        fields_.push_back({A.x + 2 * mm, b.y, A.w - 4 * mm, bottom - b.y});
    }
    if (lower) fields_.push_back({A.x, std::min(l->box.y, rr ? rr->box.y : 1e9f) - pad, A.w, A.h});
    if (top) fields_.push_back(small.y > A.y + A.h / 2 ? SDL_FRect{small.x, small.y, small.w, A.y + A.h - small.y} : SDL_FRect{small.x, A.y, small.w, small.y + small.h - A.y});

    for (auto* g : {l, rr, s, t}) if (g) for (auto& h : all) {
        const auto* a = owner(*g, h.box);
        if (!a) continue;
        const auto act = info.inputs[h.input].action;
        const auto b = moved(*a, {h.box.x, h.box.y, h.box.w, h.box.h});
        const auto m2 = middle_of(h);
        const auto c = moved(*a, {m2.x, m2.y, 0, 0});
        const float least = (act >= gw::Action::Alarm ? 5.f : act >= gw::Action::GameA ? 9.f : 13.f) * mm, x = g->box.x + (c.x - g->all.x) * g->k, y = g->box.y + (c.y - g->all.y) * g->k;
        SDL_FRect to{0, 0, std::max(b.w * g->k, least), std::max(b.h * g->k, act >= gw::Action::GameA ? least * .9f : least)};
        to.x = x - to.w / 2;
        to.y = y - to.h / 2;
        if (menu.w > 0 && meet(to, menu, 0)) { // the menu keeps its own
            if (x > menu.x + menu.w) { const float d = menu.x + menu.w + 1 - to.x; to.x += d; to.w -= d; }
            else if (y > menu.y + menu.h) { const float d = menu.y + menu.h + 1 - to.y; to.y += d; to.h -= d; }
        }
        hits.push_back({to, h.input, h.printed});
        if (act < gw::Action::Alarm) sizes.push_back({h.input, g->size * g->k / mm, 0});
    }
    return true;
}

// The logo and the game's own name or character, whole or not at all.
void Face::logos(const std::vector<SDL_FRect>& holes) {
    const float mm = want_.mm, gap = 2.4f * mm, m = 3 * mm;
    const auto& A = want_.area;
    const FaceFamily* family = family_ < 0 ? nullptr : &kFamilies[size_t(family_)];
    std::vector<SDL_FRect> taken = holes;
    for (auto& h : taken) h = grown(h, mm);
    taken.insert(taken.end(), want_.keep.begin(), want_.keep.end());
    if (sign_.w > 0) taken.push_back(sign_);
    const auto get = [&](Part p) { const auto g = groups_.find(int(p)); return g == groups_.end() ? nullptr : &g->second; };
    Group *l = get(Part::Left), *r = get(Part::Right);
    std::vector<float> xs{A.x + A.w / 2};
    lines_ = {};
    if (want_.buttons) {
        for (Part p : {Part::Left, Part::Right, Part::Small, Part::Tiny}) if (auto* g = get(p); g && g->box.w > 0) {
            if (family && (p > Part::Right || family->left.w > 0)) {
                if (p > Part::Right) taken.push_back(g->box);
                else for (auto& b : solid(p == Part::Left)) taken.push_back(b);
                continue;
            }
            for (auto& a : g->atoms) {
                if (family && second_ & fUnder) { taken.push_back({a.box.x + (a.seen.x - a.cut.x) * g->k, a.box.y + (a.seen.y - a.cut.y) * g->k, a.seen.w * g->k, a.seen.h * g->k}); continue; }
                if (a.bits.empty() || second_ & (fEach | fUnder)) { taken.push_back(a.box); continue; }
                for (auto& b : a.bits) taken.push_back({a.box.x + b.x * a.box.w, a.box.y + b.y * a.box.h, b.w * a.box.w, b.h * a.box.h});
            }
        }
        for (auto& p : plates_) taken.push_back(grown(p, -.6f * mm));
        if (l && l->flags & fBand) lines_ = {A.x, l->box.y, A.w, l->box.h};
        for (auto* g : {l, r}) if (g && g->box.w > 0) xs.push_back(g->box.x + g->box.w / 2);
        if (l && r) xs.push_back((l->box.x + l->box.w + r->box.x) / 2);
    }
    if (sign_.w > 0) xs.push_back(sign_.x + sign_.w / 2);
    std::vector<SDL_FRect> on, off; // the second surface with something on it, for parts of one or the other
    for (auto& f : fields_) on.push_back(f);
    const auto* unit = loaded_->unit_box();
    const float base = l && l->k > 0 && want_.buttons ? l->k : 15 * mm / (unit->w * .12f);
    // Finds the best place for a part that is this much smaller than it could be
    const auto fit = [&](Part p, float shrink) {
        auto* g = get(p);
        if (!g) return false;
        g->box = {};
        const bool second = g->flags & fSecond, name = p == Part::Name, picture = name && g->all.h > g->all.w * .45f; // with a character
        if (family) { // the same box in the same place for all of them
            const bool logo = p == Part::Logo;
            const float w = (logo ? family->logo : name ? family->name_w : family->art) * mm * shrink, h = (logo ? family->logo_h : name ? family->name_h : family->art) * mm * shrink;
            const SDL_FPoint at = logo ? family->logo_at : name ? family->name : family->art_at;
            if (w <= 0 || (p == Part::Art2 && get(Part::Art) && get(Part::Art)->box.w > 0)) return false;
            const float high = !name ? 0 : (g->flags & fHard ? family->plate : g->flags & fDrawn ? family->letters * 1.3f : family->letters) * mm * shrink;
            g->k = std::min({w / g->all.w, logo ? 1e9f : h * 1.25f / g->all.h, high > 0 ? high / g->all.h : name ? h / g->all.h : 1e9f});
            const float wx = A.x + at.x * A.w;
            float wy = A.y + at.y * A.h;
            if (at.y == 0) { // in the middle of what is free: the name above the buttons, the logo level with them, the character below the logo
                const auto* s = get(Part::Small);
                const auto* above = get(Part::Logo);
                if (name && !second && s && s->box.w > 0) {
                    const float from = s->box.y + s->box.h;
                    float to = A.y + A.h;
                    for (auto& h : hits) if (loaded_->data->info->inputs[h.input].action < gw::Action::GameA && l && l->mm == kRound) to = std::min(to, h.box.y + h.box.h / 2 - l->size * l->k * .74f);
                    for (auto& b : taken) if (b.y > from && b.x < wx + w / 2 && b.x + b.w > wx - w / 2) to = std::min(to, b.y);
                    wy = (from + to) / 2;
                } else if (second_ & fUnder && !on.empty()) wy = name ? on[0].y + on[0].h / 2 : (s->box.y + s->box.h + on[0].y) / 2; // Panorama: the name is on the dark field
                else if (logo && l && l->box.w > 0) wy = l->box.y - family->left.y * l->k * l->size / l->mm;
                else if (above && above->box.w > 0) wy = (above->box.y + above->box.h + A.y + A.h) / 2;
            }
            float best = strict_ ? 7 * mm : p >= Part::Art ? 9 * mm : 1e9f, bx = 0, by = 0;
            const float far = best;
            const auto look = [&](float x, float y) {
                const SDL_FRect b{x - w / 2, y - h / 2, w, h};
                const float score = std::hypot((x - wx) * 1.5f, y - wy);
                if (score >= best || b.x < A.x + 2 * mm || b.x + w > A.x + A.w - 2 * mm || b.y < A.y + 2 * mm || b.y + h > A.y + A.h - 1.8f * mm) return;
                if (std::any_of(taken.begin(), taken.end(), [&](const SDL_FRect& o) { return meet(b, o, (name ? 1 : logo ? 1.3f : 2) * mm); }) || std::any_of(on.begin(), on.end(), [&](const SDL_FRect& f) { if (second) return b.x < f.x + mm || b.y < f.y + mm || b.x + w > f.x + f.w - mm || b.y + h > f.y + f.h - mm; return meet(b, second_ & fTop ? SDL_FRect{A.x, f.y, A.w, f.h} : f, (second_ & fTop ? 3.2f : 1) * mm); })) return;
                best = score; bx = b.x; by = b.y;
            };
            for (float y = A.y; y < A.y + A.h; y += .4f * mm) {
                if (std::fabs(y - wy) >= best) continue;
                look(wx, y);
                for (float x = A.x + 2 * mm + w / 2; x < A.x + A.w - w / 2; x += mm) look(x, y);
            }
            if (best >= far) return false;
            place(*g, bx + (w - g->all.w * g->k) / 2, logo ? by : by + (h - g->all.h * g->k) / 2);
            g->box = {bx, by, w, h};
            taken.push_back(g->box);
            return true;
        }
        const float w1 = p == Part::Logo ? 24 : name ? g->flags & fHard ? 40 : 36 : 32, h1 = p == Part::Logo ? 14 : name && !picture ? g->flags & fHard ? 11 : 8 : 24;
        g->k = std::min({w1 * mm / g->all.w, h1 * mm / g->all.h, base * (name ? 1.7f : 1.25f)}) * shrink;
        const float wx = A.x + (g->all.x + g->all.w / 2 - unit->x) / unit->w * A.w;
        const float wy = A.y + std::clamp((g->all.y + g->all.h / 2 - unit->y) / unit->h * (unit->h > unit->w ? 1.6f : 1.f) - (unit->h > unit->w ? .6f : 0.f), 0.f, 1.f) * A.h;
        const float w = g->all.w * g->k, h = g->all.h * g->k;
        float best = 1e9f, bx = 0, by = 0;
        auto cols = xs;
        for (float x = A.x + m + w / 2; x < A.x + A.w - m - w / 2; x += 2 * mm) cols.push_back(x);
        for (size_t i = 0; i < cols.size(); i++) for (float y = A.y + m; y + h <= A.y + A.h - 2 * mm; y += .8f * mm) {
            const SDL_FRect b{cols[i] - w / 2, y, w, h};
            if (b.x < A.x + m || b.x + w > A.x + A.w - m) continue;
            if (lines_.w > 0 && !(g->flags & fHard) && meet(b, lines_, gap)) continue; // only a plate can lie on the lines
            if (std::any_of(taken.begin(), taken.end(), [&](const SDL_FRect& o) { return meet(b, o, name ? shrink < .7f ? 1.3f * mm : 1.8f * mm : gap); })) continue;
            if (second ? std::none_of(on.begin(), on.end(), [&](const SDL_FRect& f) { return b.x > f.x + gap && b.y > f.y + mm && b.x + w < f.x + f.w - gap && b.y + h < f.y + f.h - mm; })
                       : std::any_of(on.begin(), on.end(), [&](const SDL_FRect& f) { return meet(b, second_ & fTop ? SDL_FRect{A.x, f.y, A.w, f.h + 2.2f * mm} : f, mm * 2); })) continue;
            const float score = std::hypot(cols[i] - wx, (y + h / 2 - wy) * .8f) + (i >= xs.size() ? 9 * mm : 0);
            if (score < best) { best = score; bx = b.x; by = y; }
        }
        if (best > 1e8f) return false;
        place(*g, bx, by);
        taken.push_back(g->box);
        return true;
    };
    for (Part p : {Part::Name, Part::Logo, Part::Art, Part::Art2}) if (auto* g = get(p)) g->box = {};
    // Name and logo together, as large as both can be; the logo gets smaller first, and the name never goes for it
    const float sizes_n[] = {1, .88f, .76f, .66f, .56f, .5f, .45f, .4f}, sizes_l[] = {1, .86f, .74f, .64f, .54f, .46f};
    const auto empty = taken;
    has_name = !get(Part::Name) && !lost_name_;
    has_logo_ = !get(Part::Logo);
    float most = 0, fn = 0, fl = 0;
    if (family) {
        if (get(Part::Name)) for (float a : sizes_n) if (a >= least_ && fit(Part::Name, a)) { has_name = true; break; }
        if (get(Part::Logo) && (has_name || !strict_)) for (float b : sizes_l) if (b > .6f && fit(Part::Logo, b)) { has_logo_ = true; break; }
        for (Part p : {Part::Art, Part::Art2}) if (get(p) && has_name) for (const float a : {1.f, .88f, .76f, .66f, .56f}) if (fit(p, a)) break;
        return;
    }
    if (get(Part::Name) && get(Part::Logo)) for (float a : sizes_n) for (float b : sizes_l) {
        const float score = a * 1.4f + b;
        if (score <= most || a < least_) continue;
        taken = empty;
        if (fit(Part::Name, a) && fit(Part::Logo, b)) { most = score; fn = a; fl = b; }
    }
    taken = empty;
    if (most > 0) has_name = has_logo_ = fit(Part::Name, fn) && fit(Part::Logo, fl);
    else {
        if (get(Part::Name)) for (float a : sizes_n) if (a >= least_ && fit(Part::Name, a)) { has_name = true; break; }
        if (get(Part::Logo)) { get(Part::Logo)->box = {}; for (float b : sizes_l) if (fit(Part::Logo, b)) { has_logo_ = true; break; } }
    }
    for (Part p : {Part::Art, Part::Art2}) if (get(p)) for (const float a : {1.f, .88f, .76f, .66f, .56f}) if (fit(p, a)) break;
}

// A clean piece of the unit's surface without end: random overlapping patches of the cleanest spot, which keep its grain but never repeat.
bool Face::surface(SDL_Renderer* r, GameView& v, int part, float k, int w, int h, std::vector<uint8_t>& out, Color& mean) {
    const auto g = groups_.find(part);
    if (g == groups_.end()) return false;
    const auto& cut = g->second.atoms[0].cut;
    const int cw = std::max(24, int(cut.w * k)), ch = std::max(24, int(cut.h * k));
    const auto px = v.read(r, cut, cw, ch);
    if (px.empty()) return false;
    // The square with the least on it: sums over small cells
    constexpr int cell = 6;
    const int gx = cw / cell, gy = ch / cell;
    std::vector<float> m(size_t(gx) * gy * 3);
    for (int y = 0; y < gy; y++) for (int x = 0; x < gx; x++) for (int c = 0; c < 3; c++) {
        float s = 0;
        for (int b = 0; b < cell; b++) for (int a = 0; a < cell; a++) s += px[(size_t(y * cell + b) * cw + x * cell + a) * 4 + c];
        m[(size_t(y) * gx + x) * 3 + c] = s / (cell * cell);
    }
    float usual[3];
    for (size_t c = 0; c < 3; c++) {
        std::vector<float> q;
        for (size_t i = c; i < m.size(); i += 3) q.push_back(m[i]);
        std::nth_element(q.begin(), q.begin() + std::ptrdiff_t(q.size() / 2), q.end());
        usual[c] = q[q.size() / 2];
    }
    int bx = 0, by = 0, size = std::max(3, std::min({gx, gy, 26}));
    float worst = 1e9f;
    for (;; size = std::max(3, size * 3 / 4)) {
        worst = 1e9f;
        for (int y = 0; y + size <= gy; y += 1 + size / 12) for (int x = 0; x + size <= gx; x += 1 + size / 12) {
            float bad = 0;
            for (int c = 0; c < 3; c++) {
                float lo = usual[c], hi = lo;
                for (int b = 0; b < size; b++) for (int a = 0; a < size; a++) { const float q = m[(size_t(y + b) * gx + x + a) * 3 + c]; lo = std::min(lo, q); hi = std::max(hi, q); }
                bad = std::max(bad, hi - lo);
            }
            if (bad < worst) { worst = bad; bx = x; by = y; }
        }
        if (worst < 15 || size <= 5) break;
    }
    // Without slow changes, which would show as clouds
    const int n = size * cell, X = bx * cell, Y = by * cell;
    std::vector<float> clean(size_t(n) * n * 3);
    float avg[3];
    for (int c = 0; c < 3; c++) {
        double s = 0, sx = 0, sy = 0, q = 0;
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { const float p = px[(size_t(Y + y) * cw + X + x) * 4 + c], a = x - (n - 1) / 2.f, b = y - (n - 1) / 2.f; s += p; sx += p * a; sy += p * b; q += a * a; }
        avg[c] = float(s / (n * n));
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) clean[(size_t(y) * n + x) * 3 + c] = px[(size_t(Y + y) * cw + X + x) * 4 + c] - avg[c] - float(sx / q) * (x - (n - 1) / 2.f) - float(sy / q) * (y - (n - 1) / 2.f);
    }
    mean = {uint8_t(avg[0] + .5f), uint8_t(avg[1] + .5f), uint8_t(avg[2] + .5f)};
    const int tile = std::max(8, n * 2 / 3) / 2 * 2, half = tile / 2;
    std::vector<float> sum(size_t(w) * h * 3);
    std::vector<float> fade(size_t(tile), 0.f);
    for (int i = 0; i < tile; i++) fade[size_t(i)] = std::sin((i + .5f) / tile * 3.14159265f); // the squares of two neighbours add up to 1
    Lfsr random;
    for (int ty = -half; ty < h; ty += half) for (int tx = -half; tx < w; tx += half) {
        const int ox = int(random() >> 8) % (n - tile + 1), oy = int(random() >> 8) % (n - tile + 1);
        const bool fx = random() & 1024, fy = random() & 1024;
        for (int y = std::max(0, -ty); y < tile && ty + y < h; y++) for (int x = std::max(0, -tx); x < tile && tx + x < w; x++) {
            const float f = fade[size_t(x)] * fade[size_t(y)];
            const float* p = &clean[(size_t(oy + (fy ? tile - 1 - y : y)) * n + ox + (fx ? tile - 1 - x : x)) * 3];
            float* q = &sum[(size_t(ty + y) * w + tx + x) * 3];
            for (int c = 0; c < 3; c++) q[c] += p[c] * f;
        }
    }
    out.resize(size_t(w) * h * 4);
    for (size_t i = 0; i < size_t(w) * h; i++) { for (int c = 0; c < 3; c++) out[i * 4 + c] = uint8_t(std::clamp(avg[c] + sum[i * 3 + c] + .5f, 0.f, 255.f)); out[i * 4 + 3] = 255; }
    return true;
}

bool Face::paint(SDL_Renderer* r, GameView& v, const std::vector<SDL_FRect>& holes) {
    want_.holes = holes;
    if (!load(r, v)) return false;
    if (rounds_.empty() && (want_.buttons || !holes.empty() || !want_.keep.empty())) logos(holes); // plain buttons may be anywhere
    const auto& A = want_.area;
    const int W = int(A.w), H = int(A.h);
    const float mm = want_.mm;
    const auto get = [&](Part p) { const auto g = groups_.find(int(p)); return g == groups_.end() ? nullptr : &g->second; };
    const Group* l = get(Part::Left);
    const float k = l && l->k > 0 ? l->k : 13 * mm / (v.unit_box()->w * .07f);
    std::vector<uint8_t> pic, other;
    if (W < 8 || H < 8 || !surface(r, v, int(flip_ ? Part::Second : Part::Base), k, W, H, pic, base_)) return false;
    const auto dot = [&](std::vector<uint8_t>& to, int x, int y, const float* c, float a) { uint8_t* p = &to[(size_t(y) * W + x) * 4]; for (int i = 0; i < 3; i++) p[i] = uint8_t(std::clamp(p[i] + (c[i] - p[i]) * a + .5f, 0.f, 255.f)); };
    const auto luma = [](Color c) { return (c.r * 3 + c.g * 6 + c.b) / 10; };

    // The second surface in its shape
    Color mean2{};
    if ((!plates_.empty() || !fields_.empty()) && surface(r, v, int(Part::Second), k, W, H, other, mean2)) {
        std::vector<SDL_FPoint> poly;
        const float round = second_ & (fEach | fRow) ? 1.6f * mm : 4 * mm;
        if (second_ & fTop) { // as on both halves of the unit, put together
            const auto& f = fields_[0];
            const float strip = (sign_.w > 0 ? sign_.y + sign_.h - A.y : 9 * mm) + 2 * mm, deep = std::max(strip, f.h + 2.2f * mm), slant = std::max(0.f, deep - strip) * .5f;
            const float x0 = f.x - A.x - 3 * mm, x1 = f.x + f.w - A.x + 3 * mm;
            poly = {{-50, -50}, {W + 50.f, -50}, {W + 50.f, strip}, {x1 + slant, strip}, {x1, deep}, {x0, deep}, {x0 - slant, strip}, {-50, strip}};
            if (f.y > A.y + 1) { // below the game: only behind them
                const float x2 = f.x - A.x - 1.6f * mm, x3 = f.x + f.w - A.x + 1.6f * mm, y = f.y - A.y - 1.4f * mm;
                poly = {{x2 - 1.4f * mm, H + 50.f}, {x2 - 1.4f * mm, y + 2.4f * mm}, {x2, y}, {x3, y}, {x3 + 1.4f * mm, y + 2.4f * mm}, {x3 + 1.4f * mm, H + 50.f}};
            }
        }
        if (second_ & fBottom) { // with the shoulders it has there
            const float y = fields_[0].y - A.y, in = 7 * mm, up = 3.4f * mm;
            poly = {{-50, H + 50.f}, {-50, y}, {W * .5f - in, y}, {W * .5f - in + up, y + up}, {W * .5f + in - up, y + up}, {W * .5f + in, y}, {W + 50.f, y}, {W + 50.f, H + 50.f}};
            poly = {{-50, H + 50.f}, {-50, y + up}, {4 * mm, y}, {W - 4 * mm, y}, {W + 50.f, y + up}, {W + 50.f, H + 50.f}};
        }
        const float line = std::max(1.2f, .3f * mm);
        // The line along it: grey where the unit has one, the colour of the case around the metal of the other
        const float grey[3] = {150, 140, 128}, dark[3] = {base_.r * .55f, base_.g * .55f, base_.b * .55f}, light[3] = {std::min(255.f, base_.r * 1.05f), std::min(255.f, base_.g * 1.05f), std::min(255.f, base_.b * 1.05f)};
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            float d = 1e9f;
            const float px = x + .5f, py = y + .5f;
            if (!poly.empty()) d = shape(poly, px, py);
            else {
                for (auto& p : plates_) d = std::min(d, rounded({p.x - A.x, p.y - A.y, p.w, p.h}, round, px, py));
                if (second_ & fUnder) d = std::min(d, rounded({fields_[0].x - A.x, fields_[0].y - A.y, fields_[0].w, fields_[0].h}, round, px, py));
            }
            if (d > line + 1) continue;
            const uint8_t* q = &other[(size_t(y) * W + x) * 4];
            const float c[3] = {float(q[0]), float(q[1]), float(q[2])};
            dot(pic, x, y, c, std::clamp(.5f - d, 0.f, 1.f));
            if (second_ & fEach) {
                dot(pic, x, y, dark, std::clamp(line * .5f + .5f - std::fabs(d), 0.f, 1.f) * .7f);
                dot(pic, x, y, light, std::clamp(line * .9f + .5f - std::fabs(d + 1.1f * mm), 0.f, 1.f));
            } else if (!(second_ & (fUnder | fRow))) dot(pic, x, y, grey, std::clamp(line + .5f - std::fabs(d), 0.f, 1.f));
        }
    }

    // The parts, each fitted to the surface it lies on
    const Group* right = get(Part::Right);
    const auto all = v.places();
    for (auto& [part, g] : groups_) {
        if (part >= int(Part::Base) || g.box.w <= 0 || (!want_.buttons && part < int(Part::Name))) continue;
        for (auto& a : g.atoms) {
            const int w = int(a.box.w), h = int(a.box.h), X = int(a.box.x - A.x), Y = int(a.box.y - A.y);
            if (w < 4 || h < 4) continue;
            // Much smaller than in the artwork: take the mean of 2x2, or fine print gets ragged
            const float detail = v.detail(a.cut) / (g.k * a.zoom);
            std::vector<uint8_t> px;
            if (detail > 1.7f) {
                const auto big = v.read(r, a.cut, w * 2, h * 2);
                if (big.empty()) return false;
                px.resize(size_t(w) * h * 4);
                for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) for (int c = 0; c < 4; c++) {
                    const size_t i = (size_t(y) * 2 * (w * 2) + x * 2) * 4 + c, row = size_t(w) * 8;
                    px[(size_t(y) * w + x) * 4 + c] = uint8_t((big[i] + big[i + 4] + big[i + row] + big[i + row + 4] + 2) / 4);
                }
            } else px = v.read(r, a.cut, w, h);
            if (px.empty()) return false;
            if (a.flags & fHard) {
                if (a.flags & fClean) {
                    const Ground under(px, w, h);
                    const auto keep = matte(px, w, h, under, .9f * mm);
                    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) for (int c = 0; c < 3; c++) { auto& q = px[(size_t(y) * w + x) * 4 + c]; const float u = under.at(x, y, c); if (std::fabs(q - u) > 14) q = uint8_t(std::clamp(u + (q - u) * keep[size_t(y) * w + x] + .5f, 0.f, 255.f)); }
                }
                const bool clear = a.flags & fClear;
                const float radius = a.flags & fPill ? h * .5f : 1.6f * mm, edge = std::max(1.f, .2f * mm), rim = clear ? 215.f : 60.f, dark[3] = {rim, rim * .98f, rim * .93f};
                if (clear) {
                    const Ground under(px, w, h);
                    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) for (int c = 0; c < 3; c++) { auto& q = px[(size_t(y) * w + x) * 4 + c]; const float u = under.at(x, y, c); q = uint8_t(std::clamp(u + (q - u) * (q > u ? 1.6f : 1.f), 0.f, 255.f)); }
                }
                for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
                    if (X + x < 0 || Y + y < 0 || X + x >= W || Y + y >= H) continue;
                    const uint8_t* p = &px[(size_t(y) * w + x) * 4];
                    const float c[3] = {float(p[0]), float(p[1]), float(p[2])}, d = rounded({0, 0, float(w), float(h)}, radius, x + .5f, y + .5f);
                    dot(pic, X + x, Y + y, c, std::clamp(.5f - d, 0.f, 1.f));
                    dot(pic, X + x, Y + y, dark, std::clamp(edge - std::fabs(d + edge * .5f), 0.f, 1.f) * (clear ? .85f : .5f));
                }
                continue;
            }
            const Ground from(px, w, h, a.flags & fFlat);
            // What it lies on here
            std::vector<uint8_t> here(size_t(w) * h * 4);
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) std::memcpy(&here[(size_t(y) * w + x) * 4], &pic[(size_t(std::clamp(Y + y, 0, H - 1)) * W + std::clamp(X + x, 0, W - 1)) * 4], 4);
            const bool band = a.flags & fBand;
            const auto on = middles(all, a.cut, w, h);
            const Color to = a.flags & fSecond && !other.empty() ? mean2 : base_;
            const float tone[3] = {float(to.r), float(to.g), float(to.b)};
            auto alpha = band ? std::vector<float>{} : a.flags & fKeep ? std::vector<float>(size_t(w) * h, 1) : matte(px, w, h, from, .9f * mm, nullptr, a.flags & fOnly ? &on : nullptr);
            if (const int fine = rounds_.empty() && part < int(Part::Name) ? 1 : std::clamp(300 / std::max(w, h) + 1, 1, 4); fine > 1 && !band && !(a.flags & fKeep)) { // small: found in a larger picture, or neighbours run into each other
                const int W2 = w * fine, H2 = h * fine;
                const auto big = v.read(r, a.cut, W2, H2);
                if (big.empty()) return false;
                const auto m = matte(big, W2, H2, Ground(big, W2, H2, a.flags & fFlat), .9f * mm * fine);
                for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { float sum = 0; for (int e = 0; e < fine; e++) for (int f = 0; f < fine; f++) sum += m[size_t(y * fine + e) * W2 + x * fine + f]; alpha[size_t(y) * w + x] = sum / float(fine * fine); }
            }
            const float soft = 1.6f * mm;
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
                if (X + x < 0 || Y + y < 0 || X + x >= W || Y + y >= H) continue;
                const uint8_t* p = &px[(size_t(y) * w + x) * 4];
                float c[3];
                float bg[3], differs = 0;
                for (int i = 0; i < 3; i++) { bg[i] = from.at(x, y, i); differs = std::max(differs, std::fabs(p[i] - bg[i])); }
                const float fit = 1 - smooth((differs - 25) / 60); // what is clearly something else keeps its colour
                for (int i = 0; i < 3; i++) c[i] = p[i] + (tone[i] - bg[i]) * fit;
                if (band || a.flags & fKeep) for (int i = 0; i < 3; i++) c[i] = p[i];
                if (a.flags & fClear) for (int i = 0; i < 3; i++) c[i] = tone[i] + (c[i] - tone[i]) * 1.8f;
                dot(pic, X + x, Y + y, c, band ? smooth(std::min(y, h - 1 - y) / soft) : alpha[size_t(y) * w + x]);
            }
            if (band && family_ >= 0) { // and to the edge of the display
                const bool on_left = part == int(Part::Left);
                for (int y = 0; y < h; y++) {
                    if (Y + y < 0 || Y + y >= H) continue;
                    float c[3];
                    for (int i = 0; i < 3; i++) c[i] = (px[(size_t(y) * w + (on_left ? 1 : w - 2)) * 4 + i] + px[(size_t(y) * w + (on_left ? 2 : w - 3)) * 4 + i]) / 2.f;
                    for (int x = on_left ? 0 : X + w - 2; x < (on_left ? X + 2 : W); x++) if (x >= 0 && x < W) dot(pic, x, Y + y, c, smooth(std::min(y, h - 1 - y) / soft));
                }
            }
            if (band && part == int(Part::Left)) { // the lines go on to the other side
                const int from_x = X + w, to_x = right && right->flags & fBand ? int(right->atoms[0].box.x - A.x) : W;
                const auto next = right && right->flags & fBand ? v.read(r, right->atoms[0].cut, int(right->atoms[0].box.w), h) : std::vector<uint8_t>{};
                const int rw = next.empty() ? 0 : int(right->atoms[0].box.w);
                for (int y = 0; y < h; y++) {
                    if (Y + y < 0 || Y + y >= H) continue;
                    float c0[3], c1[3];
                    for (int i = 0; i < 3; i++) { c0[i] = c1[i] = (px[(size_t(y) * w + w - 2) * 4 + i] + px[(size_t(y) * w + w - 3) * 4 + i]) / 2.f; if (rw) c1[i] = (next[(size_t(y) * rw + 1) * 4 + i] + next[(size_t(y) * rw + 2) * 4 + i]) / 2.f; }
                    for (int x = from_x - 2; x < to_x + 2 && x < W; x++) { float c[3]; const float t = smooth(float(x - from_x) / std::max(1, to_x - from_x)); for (int i = 0; i < 3; i++) c[i] = c0[i] + (c1[i] - c0[i]) * t; dot(pic, x, Y + y, c, smooth(std::min(y, h - 1 - y) / soft)); }
                }
            }
        }
    }

    if (!rounds_.empty()) paint_rounds(r, v, pic, W, H);

    // A dark frame around each LCD, as on the unit
    for (auto& h : holes) {
        const SDL_FRect b = grown({h.x - A.x, h.y - A.y, h.w, h.h}, 1.1f * mm);
        const float black[3] = {0, 0, 0}, rim[3] = {base_.r * .5f, base_.g * .5f, base_.b * .5f};
        for (int y = std::max(0, int(b.y) - 3); y < std::min(float(H), b.y + b.h + 3); y++) for (int x = std::max(0, int(b.x) - 3); x < std::min(float(W), b.x + b.w + 3); x++) {
            const float d = rounded(b, 2 * mm, x + .5f, y + .5f);
            dot(pic, x, y, rim, std::clamp(.12f * mm + 1 - std::fabs(d), 0.f, 1.f));
            dot(pic, x, y, black, std::clamp(.5f - d, 0.f, 1.f));
        }
    }
    if (sign_.w > 0) { // the app's own button
        const int cx = std::clamp(int(sign_.x + sign_.w / 2 - A.x), 0, W - 1), cy = std::clamp(int(sign_.y + sign_.h * .25f - A.y), 0, H - 1);
        const uint8_t* p = &pic[(size_t(cy) * W + cx) * 4];
        const bool on_dark = luma({p[0], p[1], p[2]}) < 118;
        const float c[3] = {on_dark ? 238.f : 30.f, on_dark ? 238.f : 30.f, on_dark ? 238.f : 30.f};
        const SDL_FRect b{sign_.x - A.x, sign_.y - A.y, sign_.w, sign_.h};
        const float line = .17f * mm, long_ = 1.6f * mm;
        for (int y = std::max(0, int(b.y) - 2); y < std::min(float(H), b.y + b.h + 2); y++) for (int x = std::max(0, int(b.x) - 2); x < std::min(float(W), b.x + b.w + 2); x++) {
            float d = std::fabs(rounded(b, b.h / 2, x + .5f, y + .5f)) - line;
            for (int i : {-1, 0, 1}) d = std::min(d, to_line(x + .5f, y + .5f, b.x + b.w / 2 - long_, b.y + b.h / 2 + i * 1.15f * mm, b.x + b.w / 2 + long_, b.y + b.h / 2 + i * 1.15f * mm) - line);
            dot(pic, x, y, c, std::clamp(.5f - d, 0.f, 1.f) * .9f);
        }
    }
    picture_.reset(SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, W, H));
    if (!picture_) return false;
    SDL_UpdateTexture(picture_.get(), nullptr, pic.data(), W * 4);
    SDL_SetTextureBlendMode(picture_.get(), SDL_BLENDMODE_NONE);
    return true;
}

void Face::draw(Gfx& g, GameView& v, bool pressed) {
    if (!picture_) return;
    const SDL_FRect to{want_.area.x, want_.area.y, std::floor(want_.area.w), std::floor(want_.area.h)};
    SDL_RenderTexture(g.sdl(), picture_.get(), nullptr, &to);
    if (!pressed || !want_.buttons) return;
    for (auto& d : downs_) if (v.holds(d.input)) SDL_RenderTexture(g.sdl(), d.t.get(), nullptr, &d.box);
    for (auto& [part, group] : groups_) if (part < int(Part::Name) && group.box.w > 0) for (auto& a : group.atoms) v.draw_pressed(g, a.box, a.cut);
}

} // namespace ui
