// Runs a handheld and its sound on a thread of its own, so slow drawing never disturbs either.
#pragma once
#include "game.h"
#include <SDL3/SDL.h>
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <mutex>
#include <thread>

namespace ui {

class Runner {
public:
    // `state`: a saved game, or empty. `tap`: receives a copy of the sound. The machine belongs to the runner from here on.
    Runner(std::unique_ptr<gw::Machine> m, std::vector<uint8_t> state, bool timing, std::FILE* tap);
    ~Runner();
    Runner(const Runner&) = delete;
    Runner& operator=(const Runner&) = delete;

    // All of these may be called at any time and return at once.
    void set_input(int input, bool down); // even the shortest press lasts long enough for the game to see it
    void release_all();
    void pause(bool on);
    gw::Snapshot look();
    std::vector<uint8_t> save();          // the machine, stamped with the time its clock is right for
    struct Sound { double reserve, target; int starved; }; // seconds queued, seconds wanted, times it ran dry
    Sound sound_state();
    // For tests: every press and release as the machine got it, from the first call on.
    struct Change { int input; bool down; uint64_t tick; };
    std::vector<Change> changes();
    // How long a press lasts at least, in ticks. An idle unit sleeps and looks at Game A, Game B and Time only now and then
    // (gw-runner-test measures it); during a game the buttons are read more often.
    static constexpr int min_press(gw::Action a) { return a >= gw::Action::GameA && a <= gw::Action::Alarm ? gw::Machine::kTickRate / 4 : gw::Machine::kTickRate / 15; }
    static constexpr int kMinRelease = gw::Machine::kTickRate / 30;
    std::atomic<float> volume{.7f};
    const std::string& sound_error() const { return sound_error_; }

private:
    void loop();
    void advance(int ticks);              // the machine, applying queued presses on the way
    void sound(double queued, bool back); // sends what advance() produced; `back`: just returned from a pause
    void restart_sound();                 // after a gap that was not the sound card's fault
    void report(double queued, double dt);
    static void SDLCALL wanted(void* self, SDL_AudioStream*, int additional, int total);

    std::mutex m_;                        // guards everything down to `quit_`
    std::condition_variable wake_;
    std::unique_ptr<gw::Machine> machine_;
    std::vector<std::deque<bool>> queue_; // per input: presses and releases not yet seen by the game
    std::vector<uint64_t> next_;          // per input: tick from which the next one may follow
    std::vector<uint8_t> levels_;
    std::vector<Change> changes_;
    bool recording_ = false;
    long long wall_ = 0;                  // time of day when the machine last ran, in seconds
    double debt_ = 0;                     // seconds the handheld's clock is behind that
    bool paused_ = false, quit_ = false;

    SDL_AudioStream* audio_ = nullptr;
    std::string sound_error_;
    std::atomic<int> starved_{0};         // times the sound card asked for more than there was

    // used by the thread only
    std::vector<float> samples_;
    double owed_ = 0, target_ = .045;
    float dc_in_ = 0, dc_out_ = 0;
    const bool timing_;
    std::FILE* const tap_;
    struct { double low = 9, high = 0, late = 0, time = 0, report = 0; int starved = 0; float peak = 0; } stats_;
    std::thread thread_;
};

} // namespace ui
