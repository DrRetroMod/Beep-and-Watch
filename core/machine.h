// license:BSD-3-Clause
// One handheld: chip + button matrix + LCD persistence + piezo output.
#pragma once
#include "sm5xx.h"

#include <array>
#include <string>
#include <vector>

namespace gw {

enum class Action : uint8_t {
    Up, Down, Left, Right,           // single d-pad / left-right games
    LUp, LDown, LLeft, LRight,       // left-hand pair
    RUp, RDown, RLeft, RRight,       // right-hand pair
    Button1, Button2, Button3,
    GameA, GameB, Time, Alarm, Acl,
    Cheat,                           // factory test pads
};

enum : uint8_t { PORT_BA = 8, PORT_B = 9, PORT_ACL = 10, PORT_COUNT = 11 };

struct InputDef {
    uint8_t port;       // 0-7 = matrix column, or PORT_*
    uint8_t mask;
    Action action;
    bool active_low;
    uint8_t player;     // 0 or 1
    const char* label;
};

struct ScreenDef { const char* svg; uint32_t crc; int w, h; };
enum class Layout : uint8_t { Single, Vertical, Horizontal };

struct GameInfo {
    const char *id, *parent, *title;
    int year;
    Chip chip;
    int r_mask, piezo_bit;
    int columns, fixed_column;
    int decay_pivot, decay_len;      // LCD on-delay / persistence, 1/1024 s
    const char* rom; uint32_t rom_crc;
    const char* melody; uint32_t melody_crc;
    Layout layout;
    int screen_count;
    ScreenDef screens[2];
    const InputDef* inputs;
    int input_count;
};

const GameInfo* find_game(const std::string& id);
const std::vector<const GameInfo*>& all_games();

class Machine final : public Bus {
public:
    static constexpr int kTickRate = 32768;
    static constexpr int kMaxRows = 18, kMaxCols = 16;

    explicit Machine(const GameInfo& info);
    bool load(const std::vector<uint8_t>& rom, const std::vector<uint8_t>& melody);
    void power_on();

    void set_input(int index, bool pressed);          // index into info().inputs
    void press(Action a, bool pressed, int player = 0);
    bool pressed(uint8_t port, uint8_t mask) const;    // for button artwork

    // Runs `ticks` crystal periods. Appends one 0/1 piezo level per tick to `audio`.
    void run(int ticks, std::vector<uint8_t>* audio = nullptr);

    // 0..1. `segment_on` is the hard on/off state with MAME's timing.
    // Segment ids follow the SVG titles: group.bit.common
    float segment_level(int group, int bit, int common) const;
    bool segment_on(int group, int bit, int common) const;

    std::vector<uint8_t> save() const;
    bool restore(const std::vector<uint8_t>& data);

    const GameInfo& info() const { return info_; }
    Sm5xx& cpu() { return cpu_; }
    uint64_t ticks() const { return ticks_; }

    uint8_t read_k() override;
    bool read_ba() override { return ports_[PORT_BA] & 1; }
    bool read_b() override { return ports_[PORT_B] & 1; }
    void write_s(uint8_t v) override { mux_ = v; }
    void write_r(uint8_t v) override;

private:
    void update_lcd();
    int index(int group, int bit, int common) const;

    const GameInfo& info_;
    Sm5xx cpu_;
    std::array<uint8_t, PORT_COUNT> ports_{}, idle_{};
    uint8_t mux_ = 0, piezo_ = 0;
    uint64_t ticks_ = 0;
    uint8_t decay_[kMaxRows][kMaxCols] = {};
};

} // namespace gw
