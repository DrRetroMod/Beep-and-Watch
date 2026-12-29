#include "runner.h"
#include "clock.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <ctime>

namespace ui {
namespace {
constexpr int kRate = gw::Machine::kTickRate;
constexpr double kAway = 3;           // a longer gap than this means the device slept or the app was in the background
}

Runner::Runner(std::unique_ptr<gw::Machine> m, std::vector<uint8_t> st, bool timing, std::FILE* tap)
    : machine_(std::move(m)), timing_(timing), tap_(tap) {
    queue_.resize(size_t(machine_->info().input_count));
    next_.resize(queue_.size());
    long long saved = 0;
    if (st.size() > 12 && !std::memcmp(st.data(), "GWS2", 4)) { // a time stamp comes first
        std::memcpy(&saved, &st[4], 8);
        st.erase(st.begin(), st.begin() + 12);
    }
    if (!st.empty() && !machine_->restore(st)) { machine_->power_on(); saved = 0; }
    // The clock kept time while the game was closed. Whole minutes only; the rest is owed.
    wall_ = std::time(nullptr);
    if (saved && wall_ > saved) debt_ = std::max(0, advance_clock(*machine_, wall_ - saved));
    // never come back with a button stuck down
    for (size_t i = 0; i < queue_.size(); i++) machine_->set_input(int(i), false);

    const SDL_AudioSpec spec{SDL_AUDIO_F32, 1, kRate};
    audio_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (audio_) {
        const std::vector<float> silence(size_t(target_ * kRate));
        SDL_PutAudioStreamData(audio_, silence.data(), int(silence.size() * 4));
        SDL_SetAudioStreamGetCallback(audio_, wanted, this);
        SDL_ResumeAudioStreamDevice(audio_);
    } else sound_error_ = SDL_GetError();
    thread_ = std::thread([this] { loop(); });
}

Runner::~Runner() {
    { std::lock_guard<std::mutex> l(m_); quit_ = true; }
    wake_.notify_all();
    thread_.join();
    if (audio_) SDL_DestroyAudioStream(audio_);
}

void Runner::set_input(int input, bool down) {
    std::lock_guard<std::mutex> l(m_);
    if (input >= 0 && size_t(input) < queue_.size()) queue_[size_t(input)].push_back(down);
}

void Runner::release_all() {
    std::lock_guard<std::mutex> l(m_);
    for (size_t i = 0; i < queue_.size(); i++) {
        queue_[i].clear();
        const auto& in = machine_->info().inputs[i];
        if (machine_->pressed(in.port, in.mask)) machine_->set_input(int(i), false);
    }
}

void Runner::pause(bool on) {
    { std::lock_guard<std::mutex> l(m_); paused_ = on; }
    wake_.notify_all();
}

gw::Snapshot Runner::look() {
    std::lock_guard<std::mutex> l(m_);
    return gw::Snapshot(*machine_);
}

std::vector<Runner::Change> Runner::changes() {
    std::lock_guard<std::mutex> l(m_);
    recording_ = true;
    return changes_;
}

Runner::Sound Runner::sound_state() {
    std::lock_guard<std::mutex> l(m_);
    return {audio_ ? SDL_GetAudioStreamQueued(audio_) / 4.0 / kRate : 0, target_, stats_.starved + starved_};
}

std::vector<uint8_t> Runner::save() {
    std::vector<uint8_t> out(12);
    std::lock_guard<std::mutex> l(m_);
    const long long stamp = wall_ - (long long)debt_;
    std::memcpy(&out[0], "GWS2", 4);
    std::memcpy(&out[4], &stamp, 8);
    const auto st = machine_->save();
    out.insert(out.end(), st.begin(), st.end());
    return out;
}

void SDLCALL Runner::wanted(void* self, SDL_AudioStream*, int additional, int) {
    if (additional > 0) static_cast<Runner*>(self)->starved_++;
}

void Runner::advance(int ticks) {
    auto& m = *machine_;
    while (ticks > 0) {
        int n = ticks;
        for (size_t i = 0; i < queue_.size(); i++) {
            auto& q = queue_[i];
            if (q.empty()) continue;
            if (m.ticks() >= next_[i]) {
                const bool down = q.front();
                m.set_input(int(i), down);
                if (recording_) changes_.push_back({int(i), down, m.ticks()});
                q.pop_front();
                next_[i] = m.ticks() + uint64_t(down ? min_press(m.info().inputs[i].action) : kMinRelease);
            }
            if (!q.empty()) n = int(std::min<uint64_t>(uint64_t(n), next_[i] - m.ticks()));
        }
        m.run(n, &levels_);
        ticks -= n;
    }
}

void Runner::sound(double queued, bool back) {
    const float v = volume, gain = .35f * v * v;
    samples_.resize(levels_.size());
    float loudest = 0;
    for (size_t i = 0; i < levels_.size(); i++) {
        const float in = levels_[i] ? 1.f : 0.f;
        dc_out_ = in - dc_in_ + .996f * dc_out_; // a piezo passes no DC
        dc_in_ = in;
        samples_[i] = dc_out_ * gain;
        loudest = std::max(loudest, std::fabs(dc_out_));
    }
    stats_.peak = std::max(stats_.peak, loudest * gain);
    if (queued > target_ + .025 && (back || loudest < .001f)) return; // sound cards start late: shorten a silence, or the moment of coming back, rather than lag behind
    if (tap_) std::fwrite(samples_.data(), 4, samples_.size(), tap_);
    SDL_PutAudioStreamData(audio_, samples_.data(), int(samples_.size() * 4));
}

void Runner::restart_sound() {
    if (!audio_) return;
    const double queued = SDL_GetAudioStreamQueued(audio_) / 4.0 / kRate;
    if (queued < target_) {
        const std::vector<float> silence(size_t((target_ - queued) * kRate));
        SDL_PutAudioStreamData(audio_, silence.data(), int(silence.size() * 4));
    }
    starved_ = 0; // what it asked for meanwhile says nothing about the reserve it needs
    SDL_ResumeAudioStreamDevice(audio_);
}

void Runner::loop() {
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);
    using Clock = std::chrono::steady_clock;
    auto last = Clock::now();
    bool gap = false; // coming back from a pause or from sleep
    auto settled = last;
    std::unique_lock<std::mutex> l(m_);
    while (!quit_) {
        if (paused_) {
            if (audio_) SDL_PauseAudioStreamDevice(audio_); // keeps what is queued, and saves power
            wake_.wait(l, [&] { return !paused_ || quit_; });
            last = Clock::now();
            gap = true;
            continue;
        }
        const auto now = Clock::now();
        const double dt = std::chrono::duration<double>(now - last).count();
        last = now;
        const long long wall = std::time(nullptr);
        if (double(wall - wall_) > kAway) { // slept, or was in the background: only the clock moves on
            debt_ = std::max(0, advance_clock(*machine_, wall - wall_ + (long long)debt_));
            wall_ = wall;
            const auto done = Clock::now(); // catching up takes a moment, which the clock is owed too
            debt_ += std::chrono::duration<double>(done - last).count();
            last = done;
            gap = true;
            continue;
        }
        wall_ = wall;
        if (gap) { // only now, with the clock right and sound on its way
            restart_sound();
            gap = false;
            settled = now + std::chrono::milliseconds(1500); // a Mac asks for what it missed at once, for about a second
        }

        // Follow the sound card's clock: run a touch faster or slower to keep the reserve steady.
        double queued = 0, rate = kRate;
        if (audio_) {
            if (const int n = starved_.exchange(0); n && now >= settled) { // this device needs a larger reserve
                stats_.starved += n;
                target_ = std::min(.12, target_ + .015);
            }
            queued = SDL_GetAudioStreamQueued(audio_) / 4.0 / kRate;
            if (queued < .002) { // after a pause, or if the whole device was held up
                const std::vector<float> silence(size_t((target_ - queued) * kRate));
                SDL_PutAudioStreamData(audio_, silence.data(), int(silence.size() * 4));
            }
            if (queued > .3) SDL_ClearAudioStream(audio_);
            rate *= 1 + std::clamp((target_ - queued) * .2, -.01, .01);
        }
        const double step = std::min(dt, .1);
        debt_ += dt - step;
        owed_ += step * rate;
        const int n = int(owed_);
        owed_ -= n;
        levels_.clear();
        advance(n);
        l.unlock();
        if (audio_) { sound(queued, now < settled); if (timing_) report(queued, dt); }
        l.lock();
        wake_.wait_for(l, std::chrono::milliseconds(4), [&] { return quit_ || paused_; });
    }
}

void Runner::report(double queued, double dt) {
    auto& s = stats_;
    s.time += dt;
    s.low = std::min(s.low, queued);
    s.high = std::max(s.high, queued);
    s.late = std::max(s.late, dt);
    if (s.time < s.report + 10) return;
    s.report = s.time;
    SDL_Log("audio %4.0f s: reserve %.1f-%.1f ms, longest wait %.0f ms, starved %d times in all, peak %.3f", s.time, s.low * 1000, s.high * 1000, s.late * 1000, s.starved, s.peak);
    s.low = 9; s.high = s.late = 0;
}

} // namespace ui
