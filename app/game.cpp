#include "game.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace ui {
namespace {
#include "hotspots.inc"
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
    d->warning = rs->warning;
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
    tex_.clear();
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

void GameView::draw(SDL_Renderer* r, SDL_FRect area, const gw::RectF* region, bool buttons) {
    const auto& v = data->views[data->view];
    const gw::RectF b = region ? *region : v.bounds;
    const float k = std::min(area.w / b.w, area.h / b.h);
    const float ox = area.x + (area.w - b.w * k) / 2 - b.x * k;
    const float oy = area.y + (area.h - b.h * k) / 2 - b.y * k;
    SDL_Rect clip{int(std::floor(ox + b.x * k)), int(std::floor(oy + b.y * k)), int(std::ceil(b.w * k)) + 1, int(std::ceil(b.h * k)) + 1};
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
    if (buttons) hits_.clear();
    // Black behind the LCDs, a little past their edges: no hairline of background between LCD and case, as in MAME
    bool pictures = false;
    for (auto& it : v.items) pictures |= !it.image.empty();
    for (auto& it : v.items) {
        if (it.screen < 0 || !pictures) continue;
        const float m = std::max(it.bounds.w, it.bounds.h) * .02f;
        const SDL_FRect box{ox + (it.bounds.x - m) * k, oy + (it.bounds.y - m) * k, (it.bounds.w + 2 * m) * k, (it.bounds.h + 2 * m) * k};
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderFillRect(r, &box);
    }
    for (auto& it : v.items) {
        SDL_FRect dst{ox + it.bounds.x * k, oy + it.bounds.y * k, it.bounds.w * k, it.bounds.h * k};
        SDL_Texture* t = nullptr;
        if (it.screen >= 0) t = screens_[it.screen].get();
        else if (!it.image.empty()) {
            const auto f = tex_.find(it.image);
            if (f == tex_.end()) continue;
            const Tex& x = f->second;
            t = x.t.get();
            // place the cropped part where it was in the full picture
            const int cx = it.flip_x ? x.fw - x.x - x.w : x.x, cy = it.flip_y ? x.fh - x.y - x.h : x.y;
            dst = {dst.x + dst.w * cx / x.fw, dst.y + dst.h * cy / x.fh, dst.w * x.w / x.fw, dst.h * x.h / x.fh};
        }
        if (it.port >= 0) {
            for (int i = 0; buttons && i < data->info->input_count; i++)
                if (data->info->inputs[i].port == it.port && data->info->inputs[i].mask == it.mask) hits_.push_back({dst, i});
            if (!shown_.pressed(it.port, it.mask)) continue;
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
        std::vector<bool> has(data->info->input_count);
        for (auto& h : hits_) has[h.input] = true;
        for (auto& spot : kHotspots) {
            if (std::strcmp(spot.game, data->info->id)) continue;
            for (auto& it : v.items) {
                if (it.image != spot.image) continue;
                const SDL_FRect box{ox + (it.bounds.x + it.bounds.w * spot.x0) * k, oy + (it.bounds.y + it.bounds.h * spot.y0) * k,
                                    it.bounds.w * (spot.x1 - spot.x0) * k, it.bounds.h * (spot.y1 - spot.y0) * k};
                for (int i = 0; i < data->info->input_count; i++) {
                    const auto& in = data->info->inputs[i];
                    if (in.action != spot.act || has[i]) continue;
                    hits_.push_back({box, i});
                    if (shown_.pressed(in.port, in.mask)) Gfx(r).round(box, std::min(box.w, box.h) * .4f, {0, 0, 0, 110});
                }
                break;
            }
        }
    }
    SDL_SetRenderClipRect(r, nullptr);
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

int GameView::input_at(float x, float y) const {
    auto inside = [&](const HitArea& h, float grow) {
        const float gx = h.box.w * grow, gy = h.box.h * grow;
        return x >= h.box.x - gx && x < h.box.x + h.box.w + gx && y >= h.box.y - gy && y < h.box.y + h.box.h + gy;
    };
    const HitArea* best = nullptr;
    float dist = 1e18f;
    for (auto& h : hits_) {
        if (!inside(h, .25f)) continue;
        const float dx = x - h.box.x - h.box.w / 2, dy = y - h.box.y - h.box.h / 2, d = dx * dx + dy * dy;
        if (d < dist - 1) { dist = d; best = &h; }
    }
    if (!best) return -1;
    // Cross pads often use one full-size picture per direction: pick by angle instead.
    const auto dir = [&](const HitArea& h) { return int(data->info->inputs[h.input].action); };
    if (dir(*best) > int(gw::Action::Right)) return best->input;
    const float cx = best->box.x + best->box.w / 2, cy = best->box.y + best->box.h / 2;
    int stacked = 0;
    for (auto& h : hits_)
        if (dir(h) <= int(gw::Action::Right) && std::fabs(h.box.x + h.box.w / 2 - cx) < h.box.w * .2f && std::fabs(h.box.y + h.box.h / 2 - cy) < h.box.h * .2f) stacked++;
    if (stacked < 2) return best->input;
    const float dx = x - cx, dy = y - cy;
    const auto want = std::fabs(dx) > std::fabs(dy) ? (dx < 0 ? gw::Action::Left : gw::Action::Right) : (dy < 0 ? gw::Action::Up : gw::Action::Down);
    for (auto& h : hits_) if (dir(h) == int(want)) return h.input;
    return best->input;
}

} // namespace ui
