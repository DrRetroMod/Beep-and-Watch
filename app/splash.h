// The start screen: every LCD segment lights up, as on the real units, then the name stays.
#pragma once
#include "app.h"

namespace ui {
void set_window_icon(SDL_Window* w); // where the system does not take it from the app itself

class Splash {
public:
    explicit Splash(SDL_Renderer* r);
    bool frame(App& a, float dt); // draws over everything; false when it is over
    void skip() { t_ = std::max(t_, kEnd - kFade); }
private:
    static constexpr float kEnd = 2.0f, kFade = .25f;
    Texture on_, off_;             // the lit segments of "32", and the other ones
    float t_ = 0;
};
} // namespace ui
