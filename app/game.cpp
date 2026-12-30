#include "game.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace ui {
namespace {
#include "hotspots.inc"
#include "shells.inc"
#include "cuts.inc"
}

// Whether a list as in cuts.inc names this game; an empty one is for all.
bool named(const char* games, const char* id) {
    const std::string all = " " + std::string(games) + " ";
    return !*games || all.find(" " + std::string(std::strncmp(id, "gnw_", 4) ? id : id + 4) + " ") != std::string::npos;
}

bool is_screen_view(const gw::View& v) {
    if (v.name.rfind("Background Only", 0) == 0 || v.name.rfind("Backgrounds Only", 0) == 0) return true; // as the usual packs name them
    return std::none_of(v.items.begin(), v.items.end(), [](const gw::LayoutItem& i) { return !i.image.empty(); }); // the plain LCD
}

void load_view_images(GameData& d, const std::string& art_zip, int quality) {
    d.images.clear();
    if (d.view < 0 || d.view >= int(d.views.size())) return;
    std::optional<gw::Zip> zip;
    for (auto& it : d.views[d.view].items) {
        if (it.image.empty() || d.images.count(it.image)) continue;
        if (!zip) zip = gw::Zip::open(art_zip);
        gw::Image img;
        auto file = zip ? zip->read(it.image) : std::nullopt;
        if (file && gw::decode_image(*file, img, quality)) d.images[it.image] = std::move(img);
        else if (d.warning.empty()) d.warning = "Artwork file " + it.image + " could not be read";
    }
}

void load_art(GameData& d, const std::string& art_zip, const std::string& view_name, int quality, bool screen_only) {
    const auto& g = *d.info;
    d.views.clear();
    if (!art_zip.empty()) {
        if (auto art = gw::Zip::open(art_zip)) {
            std::string err;
            d.views = gw::read_pack(*art, err);
            if (d.views.empty()) d.warning = "Artwork not used: " + err;
        } else d.warning = "The artwork zip could not be opened";
    }
    // drop items for screens that do not exist
    for (auto& v : d.views)
        v.items.erase(std::remove_if(v.items.begin(), v.items.end(), [&](const gw::LayoutItem& i) { return i.screen >= g.screen_count; }), v.items.end());
    d.view = gw::default_view(d.views);
    if (screen_only) for (size_t i = d.views.size(); i-- > 0;) if (is_screen_view(d.views[i])) d.view = int(i); // the first one
    d.views.push_back(gw::plain_view(g));
    for (size_t i = 0; i < d.views.size(); i++) if (d.views[i].name == view_name) d.view = int(i);
    load_view_images(d, art_zip, quality);
}

std::unique_ptr<GameData> load_game(const gw::GameInfo& g, const std::string& rom_zip, const std::string& art_zip, const std::string& view_name, int quality, bool screen_only) {
    auto d = std::make_unique<GameData>();
    d->info = &g;
    auto zip = gw::Zip::open(rom_zip);
    if (!zip) { d->error = "The ROM zip could not be opened"; return d; }
    auto rs = gw::load_romset(g, *zip, d->error);
    if (!rs) { d->error = "ROM zip has a problem: " + d->error; return d; }
    d->rom_note = rs->warning;
    d->machine = std::make_unique<gw::Machine>(g);
    if (!d->machine->load(rs->rom, rs->melody)) { d->error = "The program ROM has the wrong size"; return d; }
    for (int i = 0; i < g.screen_count; i++) {
        // two-screen games are half size in MAME; draw them at full detail
        const int k = g.screens[i].h < 800 && g.screen_count > 1 ? 2 : 1;
        d->panels.push_back(gw::LcdPanel::build(rs->svgs[i], g.screens[i].w * k, g.screens[i].h * k));
        if (!d->panels.back() || !d->panels.back()->segment_count()) { d->error = "The LCD graphics could not be read"; return d; }
    }
    load_art(*d, art_zip, view_name, quality, screen_only);
    return d;
}

void GameView::upload(SDL_Renderer* r) {
    if (!data->images.empty()) tex_.clear(); // otherwise they are here already
    for (auto& [name, img] : data->images) {
        Tex t{Texture(SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, img.w, img.h)), img.full_w, img.full_h, img.x, img.y, img.w, img.h};
        if (!t.t) continue;
        SDL_UpdateTexture(t.t.get(), nullptr, img.rgba.data(), img.w * 4);
        SDL_SetTextureScaleMode(t.t.get(), SDL_SCALEMODE_LINEAR);
        tex_[name] = std::move(t);
    }
    data->images.clear(); // the GPU has them now
    if (screens_.empty())
        for (auto& p : data->panels) {
            screens_.emplace_back(SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, p->width(), p->height()));
            SDL_UpdateTexture(screens_.back().get(), nullptr, p->pixels(), p->width() * 4);
            SDL_SetTextureScaleMode(screens_.back().get(), SDL_SCALEMODE_LINEAR);
        }
}

bool GameView::update(const gw::Snapshot& now, float ghost) {
    bool changed = std::memcmp(shown_.held, now.held, sizeof now.held) != 0; // the pictures of the buttons
    shown_ = now;
    for (size_t i = 0; i < data->panels.size(); i++) {
        auto& p = *data->panels[i];
        const gw::Rect d = p.update(now, ghost);
        if (d.empty()) continue;
        changed = true;
        const SDL_Rect sr{d.x0, d.y0, d.x1 - d.x0, d.y1 - d.y0};
        SDL_UpdateTexture(screens_[i].get(), &sr, p.pixels() + (size_t(d.y0) * p.width() + d.x0) * 4, p.width() * 4);
    }

    return changed;
}

void GameView::make_edge(SDL_Renderer* r) {
    halo_ = {};
    const auto b = bounds();
    const float k = 300 / std::max(b.w, b.h);
    const int w = std::max(1, int(b.w * k)), h = std::max(1, int(b.h * k));
    Texture target(SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h));
    if (!target) return;
    SDL_SetRenderTarget(r, target.get());
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);
    draw(r, {0, 0, float(w), float(h)}, nullptr, false);
    SDL_Surface* raw = SDL_RenderReadPixels(r, nullptr);
    SDL_SetRenderTarget(r, nullptr);
    SDL_Surface* px = raw ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : nullptr;
    if (px) halo_ = Halo::make(r, static_cast<const uint8_t*>(px->pixels), px->w, px->h, px->pitch);
    SDL_DestroySurface(px);
    SDL_DestroySurface(raw);
}

gw::RectF GameView::lcd_bounds(int screen) const {
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (auto& i : data->views[data->view].items) {
        if (i.screen < 0 || (screen >= 0 && i.screen != screen)) continue;
        x0 = std::min(x0, i.bounds.x); y0 = std::min(y0, i.bounds.y);
        x1 = std::max(x1, i.bounds.x + i.bounds.w); y1 = std::max(y1, i.bounds.y + i.bounds.h);
    }
    return x1 > x0 ? gw::RectF{x0, y0, x1 - x0, y1 - y0} : bounds();
}

void GameView::measure(SDL_Renderer* r) {
    openings_.clear();
    const auto view = bounds();
    const int n = data->info->screen_count;
    for (int i = 0; i < n; i++) {
        // Where to look: around this LCD, only where there are pictures, and not beyond the middle between it and the other one
        const auto b = lcd_bounds(i);
        const bool even = is_screen_view(data->views[data->view]); // the pictures of these views end with the frame, and two meet in the middle
        gw::RectF p = b;
        float px0 = 1e9f, py0 = 1e9f, px1 = -1e9f, py1 = -1e9f;
        for (auto& it : data->views[data->view].items) if (!it.image.empty()) {
            px0 = std::min(px0, it.bounds.x); py0 = std::min(py0, it.bounds.y);
            px1 = std::max(px1, it.bounds.x + it.bounds.w); py1 = std::max(py1, it.bounds.y + it.bounds.h);
        }
        if (px1 > px0) p = {px0, py0, px1 - px0, py1 - py0};
        const auto both = [](gw::RectF a, gw::RectF b) {
            const float x = std::max(a.x, b.x), y = std::max(a.y, b.y);
            return gw::RectF{x, y, std::min(a.x + a.w, b.x + b.w) - x, std::min(a.y + a.h, b.y + b.h) - y};
        };
        const auto seen_lcd = both(b, view);
        const bool cuts = n == 1 && seen_lcd.w * seen_lcd.h < b.w * b.h * .85f; // a view that leaves parts of the LCD out
        const auto look = even ? cuts ? both(p, b) : both(p, view) : both(p, b);
        float x0 = look.x, y0 = look.y, x1 = look.x + look.w, y1 = look.y + look.h;
        for (int o = 0; o < n; o++) if (o != i) {
            const auto c = lcd_bounds(o);
            if (data->info->layout == gw::Layout::Vertical) {
                const float mid = even ? view.y + view.h / 2 : o > i ? (b.y + b.h + c.y) / 2 : (c.y + c.h + b.y) / 2;
                if (o > i) y1 = std::min(y1, mid); else y0 = std::max(y0, mid);
            } else {
                const float mid = even ? view.x + view.w / 2 : o > i ? (b.x + b.w + c.x) / 2 : (c.x + c.w + b.x) / 2;
                if (o > i) x1 = std::min(x1, mid); else x0 = std::max(x0, mid);
            }
        }
        const gw::RectF all{x0, y0, x1 - x0, y1 - y0};
        openings_.push_back({both(all, b), 0, {}});
        if (all.w < 1 || all.h < 1) { openings_.back().box = b; continue; }
        const float k = 1000 / std::max(all.w, all.h);
        const int w = std::max(8, int(std::lround(all.w * k))), h = std::max(8, int(std::lround(all.h * k)));
        Texture target(SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h));
        if (!target) continue;
        SDL_SetRenderTarget(r, target.get());
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderClear(r);
        const Color rim = edge;
        edge.a = 0;
        blank_ = true;
        draw(r, {0, 0, float(w), float(h)}, &all, false);
        blank_ = false;
        edge = rim;
        SDL_Surface* raw = SDL_RenderReadPixels(r, nullptr);
        SDL_SetRenderTarget(r, nullptr);
        SDL_Surface* px = raw ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : nullptr;
        SDL_DestroySurface(raw);
        if (!px) continue;
        const auto at = [&](int x, int y) { return static_cast<const uint8_t*>(px->pixels) + y * px->pitch + x * 4; };
        // The frames are much darker than the glass. Only the see-through units have a white one.
        bool white = true;
        for (int q = 1; q < 8; q++) for (const uint8_t* c : {at(1, h * q / 8), at(w - 2, h * q / 8)}) white &= std::min({c[0], c[1], c[2]}) > 226;
        const auto dark = [&](int x, int y) { const uint8_t* c = at(x, y); return white ? std::min({c[0], c[1], c[2]}) > 226 : std::max({c[0], c[1], c[2]}) < 48; };
        // How far the frame reaches in from each side: where the lines across it first meet something light. Dark parts of the
        // printed background make some lines longer and the round corners as well, so the shorter lines tell.
        const auto reach = [&](bool across, bool far) {
            const int lines = across ? h : w, deep = across ? w : h;
            std::vector<int> d;
            for (int l = lines / 6; l < lines * 5 / 6; l++) {
                int i = 0;
                if (white) while (i < deep / 50 && !(across ? dark(far ? deep - 1 - i : i, l) : dark(l, far ? deep - 1 - i : i))) i++; // the very edge of the picture
                if (white && i == deep / 50) i = 0;
                while (i < deep / 5 && (across ? dark(far ? deep - 1 - i : i, l) : dark(l, far ? deep - 1 - i : i))) i++;
                d.push_back(i);
            }
            std::sort(d.begin(), d.end());
            return d[d.size() / 4] < deep / 5 ? d[d.size() / 4] : 0;
        };
        int l = reach(true, false), t = reach(false, false), rr = reach(true, true), bb = reach(false, true);
        if (even && n == 1 && l && rr && std::max(l, rr) * 2 > std::min(l, rr) * 3) l = rr = std::min(l, rr); // a black drawing all along one side is not the frame
        // Bright drawings on black have no frame of their own
        int black = 0, seen = 0;
        for (int y = h / 6; y < h * 5 / 6; y += 5) for (int x = w / 6; x < w * 5 / 6; x += 5) { seen++; black += dark(x, y); }
        if (black * 2 < seen) {
            const auto cut = [](int v) { return v ? v + 3 : 0; }; // the edge itself is a little soft
            const int X0 = cut(l), Y0 = cut(t), X1 = w - cut(rr), Y1 = h - cut(bb);
            // How round the corners are: along the diagonal from each; a dark drawing in one of them does not count
            std::vector<int> c;
            for (int q = 0; q < 4; q++) {
                int i = 0;
                while (i < h / 6 && dark(q & 1 ? X1 - 1 - i : X0 + i, q & 2 ? Y1 - 1 - i : Y0 + i)) i++;
                c.push_back(i);
            }
            std::sort(c.begin(), c.end());
            const float round = c[1] && l && t && rr && bb ? c[white ? 2 : 1] / .293f + (white ? 9 : 4) : 0;
            openings_.back() = {{all.x + X0 / k, all.y + Y0 / k, (X1 - X0) / k, (Y1 - Y0) / k}, std::min(round, (X1 - X0) * (white ? .07f : .019f)) / k, {}};
            // A frame that is wider further down on both sides alike (Ball)
            std::vector<int> in(size_t(Y1 - Y0));
            for (int y = Y0; y < Y1; y++) {
                int a = 0, z = 0;
                while (a < w / 8 && dark(X0 + a, y)) a++;
                while (z < w / 8 && dark(X1 - 1 - z, y)) z++;
                if (a > 1 && z > 1 && std::abs(a - z) <= 4 + std::max(a, z) / 8 && std::max(a, z) < w / 8) in[size_t(y - Y0)] = std::max(a, z) + 2;
            }
            int run = 0, longest = 0;
            for (int v : in) { run = v > w / 50 ? run + 1 : 0; longest = std::max(longest, run); }
            if (longest > h / 4) for (int v : in) openings_.back().sides.push_back(v / k);
        }
        SDL_DestroySurface(px);
    }
}

void GameView::draw_part(SDL_Renderer* r, SDL_FRect box, const gw::RectF& region, bool buttons) {
    exact_ = true;
    draw(r, box, &region, buttons);
    exact_ = false;
}

void GameView::draw_lcd(Gfx& g, int screen, SDL_FRect box, Color around) {
    const auto& o = openings_[size_t(screen)];
    const Color rim = edge;
    edge.a = 0;
    draw_part(g.sdl(), box, o.box, false);
    edge = rim;
    const float k = box.w / o.box.w;
    if (o.radius > 0) g.corners(box, o.radius * k, around);
    if (!o.sides.empty()) {
        const float step = box.h / o.sides.size();
        for (size_t a = 0; a < o.sides.size();) { // rows alike in one piece
            size_t z = a + 1;
            while (z < o.sides.size() && o.sides[z] == o.sides[a]) z++;
            if (const float in = o.sides[a] * k; in > 0) {
                const float y = std::round(box.y + a * step), h = std::round(box.y + z * step) - y;
                g.fill({box.x, y, in, h}, around);
                g.fill({box.x + box.w - in, y, in + 1, h}, around);
            }
            a = z;
        }
    }
}

void GameView::draw(SDL_Renderer* r, SDL_FRect area, const gw::RectF* region, bool buttons) {
    const auto& v = data->views[data->view];
    const gw::RectF b = region ? *region : v.bounds;
    const float k = exact_ ? std::max(area.w / b.w, area.h / b.h) : std::min(area.w / b.w, area.h / b.h);
    const float ox = area.x + (area.w - b.w * k) / 2 - b.x * k;
    const float oy = area.y + (area.h - b.h * k) / 2 - b.y * k;
    SDL_Rect clip{int(std::floor(ox + b.x * k)), int(std::floor(oy + b.y * k)), int(std::ceil(b.w * k)) + 1, int(std::ceil(b.h * k)) + 1};
    if (exact_) clip = {int(area.x), int(area.y), int(area.w), int(area.h)};
    if (edge.a && halo_.t) {
        // Only past the unit's own outside edges, not where a region cuts through it
        const auto& u = v.bounds;
        const float far = 1e4f, x0 = b.x <= u.x + .5f ? -far : float(clip.x), y0 = b.y <= u.y + .5f ? -far : float(clip.y);
        const float x1 = b.x + b.w >= u.x + u.w - .5f ? far : float(clip.x + clip.w), y1 = b.y + b.h >= u.y + u.h - .5f ? far : float(clip.y + clip.h);
        const SDL_Rect wide{int(x0), int(y0), int(x1 - x0), int(y1 - y0)};
        SDL_SetRenderClipRect(r, &wide);
        halo_.draw(r, {ox + u.x * k, oy + u.y * k, u.w * k, u.h * k}, edge);
    }
    SDL_SetRenderClipRect(r, &clip);
    // Black behind the LCDs, a little past their edges: no hairline of background between LCD and case, as in MAME
    bool pictures = false;
    for (auto& it : v.items) pictures |= !it.image.empty();
    for (auto& it : v.items) {
        if (it.screen < 0 || !pictures || only_) continue;
        const float m = std::max(it.bounds.w, it.bounds.h) * .02f;
        const SDL_FRect box{ox + (it.bounds.x - m) * k, oy + (it.bounds.y - m) * k, (it.bounds.w + 2 * m) * k, (it.bounds.h + 2 * m) * k};
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderFillRect(r, &box);
    }
    for (auto& it : v.items) {
        SDL_FRect dst{ox + it.bounds.x * k, oy + it.bounds.y * k, it.bounds.w * k, it.bounds.h * k};
        SDL_Texture* t = nullptr;
        if (it.screen >= 0) t = from_->screens_[it.screen].get();
        else if (!it.image.empty()) {
            const auto f = tex_.find(it.image);
            if (f == tex_.end()) continue;
            const Tex& x = f->second;
            t = x.t.get();
            // place the cropped part where it was in the full picture
            const int cx = it.flip_x ? x.fw - x.x - x.w : x.x, cy = it.flip_y ? x.fh - x.y - x.h : x.y;
            dst = {dst.x + dst.w * cx / x.fw, dst.y + dst.h * cy / x.fh, dst.w * x.w / x.fw, dst.h * x.h / x.fh};
        }
        if (only_ && it.port < 0) continue; // just what is held
        if (blank_ && it.screen >= 0) t = nullptr;
        if (it.port >= 0) {
            if (still_ || !from_->shown_.pressed(it.port, it.mask)) continue;
        }
        const SDL_BlendMode mode = it.blend == gw::Blend::None ? SDL_BLENDMODE_NONE : it.blend == gw::Blend::Multiply ? SDL_BLENDMODE_MOD
                                 : it.blend == gw::Blend::Add ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND;
        if (!t) {
            SDL_SetRenderDrawBlendMode(r, mode);
            SDL_SetRenderDrawColorFloat(r, it.color[0], it.color[1], it.color[2], it.color[3]);
            SDL_RenderFillRect(r, &dst);
            continue;
        }
        SDL_SetTextureBlendMode(t, mode);
        SDL_SetTextureColorModFloat(t, it.color[0], it.color[1], it.color[2]);
        SDL_SetTextureAlphaModFloat(t, it.color[3]);
        SDL_RenderTextureRotated(r, t, nullptr, &dst, 0, nullptr, SDL_FlipMode((it.flip_x ? SDL_FLIP_HORIZONTAL : 0) | (it.flip_y ? SDL_FLIP_VERTICAL : 0)));
    }
    // Units without pressed-button images: use the printed positions and darken what is held
    if (buttons) {
        hits_ = places();
        for (auto& h : hits_) {
            for (SDL_FRect* b : {&h.box, &h.shade}) *b = {ox + b->x * k, oy + b->y * k, b->w * k, b->h * k};
            const auto& info = *data->info;
            const auto& in = info.inputs[h.input];
            if (h.printed && from_->shown_.pressed(in.port, in.mask)) Gfx(r).round(h.shade, std::min(h.shade.w, h.shade.h) * (info.inputs[h.input].action <= gw::Action::RRight && std::fabs(h.shade.w - h.shade.h) > 2 ? .12f : .5f), h.light ? Color{255, 255, 255, 85} : Color{0, 0, 0, 150});
        }
    }
    SDL_SetRenderClipRect(r, nullptr);
}

std::vector<HitArea> GameView::places() const {
    std::vector<HitArea> r;
    const auto& info = *data->info;
    const auto& items = data->views[data->view].items;
    std::vector<bool> has(info.input_count);
    for (auto& it : items) {
        if (it.port < 0) continue;
        SDL_FRect b{it.bounds.x, it.bounds.y, it.bounds.w, it.bounds.h};
        if (it.screen < 0 && !it.image.empty()) {
            const auto f = tex_.find(it.image);
            if (f == tex_.end()) continue;
            const Tex& x = f->second; // the picture often is as large as the unit, with only the button on it
            const int cx = it.flip_x ? x.fw - x.x - x.w : x.x, cy = it.flip_y ? x.fh - x.y - x.h : x.y;
            b = {b.x + b.w * cx / x.fw, b.y + b.h * cy / x.fh, b.w * x.w / x.fw, b.h * x.h / x.fh};
        }
        for (int i = 0; i < info.input_count; i++) if (info.inputs[i].port == it.port && info.inputs[i].mask == it.mask) { r.push_back({b, i}); has[i] = true; }
    }
    for (auto& spot : kHotspots) {
        if (std::strcmp(spot.game, info.id)) continue;
        for (auto& it : items) {
            if (it.image != spot.image) continue;
            const SDL_FRect b{it.bounds.x + it.bounds.w * spot.x0, it.bounds.y + it.bounds.h * spot.y0, it.bounds.w * (spot.x1 - spot.x0), it.bounds.h * (spot.y1 - spot.y0)};
            for (int i = 0; i < info.input_count; i++) if (info.inputs[i].action == spot.act && !has[i]) {
                HitArea h{b, i, true, false, b};
                for (auto& p : kPressed) if (p.act == spot.act && named(p.games, info.id)) { h.shade = {it.bounds.x + it.bounds.w * p.x0, it.bounds.y + it.bounds.h * p.y0, it.bounds.w * (p.x1 - p.x0), it.bounds.h * (p.y1 - p.y0)}; h.light = p.light; }
                r.push_back(h);
            }
            break;
        }
    }
    return r;
}

const gw::RectF* GameView::unit_box() const {
    for (auto& spot : kHotspots) {
        if (std::strcmp(spot.game, data->info->id)) continue;
        for (auto& it : data->views[data->view].items) if (it.image == spot.image && tex_.count(it.image)) return &it.bounds;
    }
    return nullptr;
}

float GameView::detail(const gw::RectF& where) const {
    float most = 0;
    for (auto& it : data->views[data->view].items) {
        const auto f = it.image.empty() || it.port >= 0 ? tex_.end() : tex_.find(it.image);
        if (f == tex_.end() || it.bounds.w <= 0 || where.x + where.w / 2 < it.bounds.x || where.x + where.w / 2 > it.bounds.x + it.bounds.w || where.y + where.h / 2 < it.bounds.y || where.y + where.h / 2 > it.bounds.y + it.bounds.h) continue;
        most = std::max(most, f->second.fw / it.bounds.w);
    }
    return most;
}

std::vector<uint8_t> GameView::read(SDL_Renderer* r, const gw::RectF& region, int w, int h) {
    Texture target(SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h));
    if (!target) return {};
    SDL_Texture* before = SDL_GetRenderTarget(r);
    SDL_SetRenderTarget(r, target.get());
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    const Color rim = edge;
    edge.a = 0;
    still_ = true;
    draw_part(r, {0, 0, float(w), float(h)}, region, false);
    still_ = false;
    edge = rim;
    SDL_Surface* raw = SDL_RenderReadPixels(r, nullptr);
    SDL_SetRenderTarget(r, before);
    SDL_Surface* px = raw ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : nullptr;
    SDL_DestroySurface(raw);
    std::vector<uint8_t> out;
    if (px && px->w == w && px->h == h) {
        out.resize(size_t(w) * h * 4);
        for (int y = 0; y < h; y++) std::memcpy(&out[size_t(y) * w * 4], static_cast<const uint8_t*>(px->pixels) + y * px->pitch, size_t(w) * 4);
    }
    SDL_DestroySurface(px);
    return out;
}

void GameView::draw_pressed(Gfx& g, SDL_FRect box, const gw::RectF& cut) {
    const auto keep = hits_;
    const Color rim = edge;
    edge.a = 0;
    only_ = true;
    draw_part(g.sdl(), box, cut, true);
    only_ = false;
    edge = rim;
    hits_ = keep;
}

std::vector<Plate> GameView::plates(bool panels) const {
    const auto& info = *data->info;
    const gw::RectF* unit = unit_box();
    if (!unit || unit->h <= 0) return {};
    const auto all = places();
    std::vector<bool> on(info.input_count);
    std::vector<Plate> r;
    // Takes this piece if it has any button that is not on one yet
    const auto add = [&](Cut kind) {
        for (auto& c : kCuts) {
            if (c.kind != kind || std::fabs(unit->w / unit->h / c.shape - 1) > .03f || !named(c.games, info.id)) continue;
            const gw::RectF cut{unit->x + unit->w * c.x0, unit->y + unit->h * c.y0, unit->w * (c.x1 - c.x0), unit->h * (c.y1 - c.y0)};
            bool news = false;
            for (auto& h : all) {
                const float x = h.box.x + h.box.w / 2, y = h.box.y + h.box.h / 2;
                if (x < cut.x || x > cut.x + cut.w || y < cut.y || y > cut.y + cut.h || on[h.input]) continue;
                on[h.input] = news = true;
            }
            if (news || (panels && (kind == Cut::PanelL || kind == Cut::PanelR))) r.push_back({kind, cut, (c.x0 + c.x1) / 2});
            return;
        }
    };
    add(panels ? Cut::PanelL : Cut::Left);
    add(panels ? Cut::PanelR : Cut::Right);
    add(Cut::Small);
    add(Cut::Small2);
    for (int i = 0; i < info.input_count; i++) if (info.inputs[i].action < gw::Action::Alarm && !on[i]) return {};
    return r;
}

void GameView::draw_plate(Gfx& g, SDL_FRect box, const gw::RectF& cut, float radius, Color around) {
    const auto keep = hits_; // those of the whole unit, which may be shown as well
    const Color rim = edge;
    edge.a = 0;
    draw_part(g.sdl(), box, cut, true);
    edge = rim;
    hits_ = keep;
    g.corners(box, radius, around);
}

// True when everything needed to play can be pressed on the unit itself (ACL and Alarm aside).
bool GameView::has_button_art() const {
    const auto& items = data->views[data->view].items;
    for (int i = 0; i < data->info->input_count; i++) {
        const auto& in = data->info->inputs[i];
        if (in.action >= gw::Action::Alarm) continue;
        const bool found = std::any_of(items.begin(), items.end(), [&](const gw::LayoutItem& it) {
            if (it.port == in.port && it.mask == in.mask) return true;
            return std::any_of(std::begin(kHotspots), std::end(kHotspots), [&](const Hotspot& h) { return h.act == in.action && it.image == h.image && !std::strcmp(h.game, data->info->id); });
        });
        if (!found) return false;
    }
    return true;
}

int GameView::input_at(float x, float y) const { return pick(hits_, *data->info, x, y); }

int GameView::pick(const std::vector<HitArea>& hits, const gw::GameInfo& info, float x, float y) {
    auto inside = [&](const HitArea& h, float grow) {
        const float gx = h.box.w * grow, gy = h.box.h * grow;
        return x >= h.box.x - gx && x < h.box.x + h.box.w + gx && y >= h.box.y - gy && y < h.box.y + h.box.h + gy;
    };
    const HitArea* best = nullptr;
    float dist = 1e18f;
    for (auto& h : hits) {
        if (!inside(h, .25f)) continue;
        const float dx = x - h.box.x - h.box.w / 2, dy = y - h.box.y - h.box.h / 2, d = dx * dx + dy * dy;
        if (d < dist - 1) { dist = d; best = &h; }
    }
    if (!best) return -1;
    // Cross pads often use one full-size picture per direction: pick by angle instead.
    const auto dir = [&](const HitArea& h) { return int(info.inputs[h.input].action); };
    if (dir(*best) > int(gw::Action::Right)) return best->input;
    const float cx = best->box.x + best->box.w / 2, cy = best->box.y + best->box.h / 2;
    int stacked = 0;
    for (auto& h : hits)
        if (dir(h) <= int(gw::Action::Right) && std::fabs(h.box.x + h.box.w / 2 - cx) < h.box.w * .2f && std::fabs(h.box.y + h.box.h / 2 - cy) < h.box.h * .2f) stacked++;
    if (stacked < 2) return best->input;
    const float dx = x - cx, dy = y - cy;
    const auto want = std::fabs(dx) > std::fabs(dy) ? (dx < 0 ? gw::Action::Left : gw::Action::Right) : (dy < 0 ? gw::Action::Up : gw::Action::Down);
    for (auto& h : hits) if (dir(h) == int(want)) return h.input;
    return best->input;
}

} // namespace ui
