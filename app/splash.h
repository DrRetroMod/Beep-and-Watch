// The logo of tools/make_logo.py, and the start screen: the button beeps, then the name stays.
#pragma once
#include "app.h"

namespace ui {
void set_window_icon(SDL_Window* w); // where the system does not take it from the app itself

class Logo {
public:
    explicit Logo(SDL_Renderer* r);
    bool ok() const { return arcs_[0] && arcs_[1] && arcs_[2] && small_; }
    void draw(Gfx& g, SDL_FRect box, Color ink, Color ghost, const bool* lit = nullptr); // square; lit: which of the arcs, else the first two
private:
    Texture arcs_[3], small_;
};

class Splash {
public:
    bool tick(App& a, float dt);  // time passes, also for the page on the second display, which comes as this goes; false when both are done
    void draw(App& a);            // over everything
    bool gone() const { return t_ >= kEnd; }
    void skip() { t_ = std::max(t_, kEnd - kFade); }
private:
    static constexpr float kEnd = 2.0f, kFade = .25f;
    float t_ = 0;
};
} // namespace ui
