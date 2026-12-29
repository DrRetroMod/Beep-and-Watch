// license:BSD-3-Clause
// Sharp SM5A / SM510 / SM511 / SM512 microcontroller cores.
// Behaviour derived from MAME's src/devices/cpu/sm510 (BSD-3-Clause, copyright-holders: hap).
// See third_party/LICENSES.md.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace gw {

enum class Chip : uint8_t { SM5A, SM510, SM511, SM512 };

// Pins, as seen by the CPU. The board (Machine) implements these.
struct Bus {
    virtual ~Bus() = default;
    virtual uint8_t read_k() = 0;          // 4-bit K input
    virtual bool read_ba() = 0;            // BA (alpha), pulled up
    virtual bool read_b() = 0;             // B (beta), pulled up
    virtual void write_s(uint8_t v) = 0;   // strobe outputs (not on SM5A)
    virtual void write_r(uint8_t v) = 0;   // buzzer / generic outputs
};

class Sm5xx {
public:
    static constexpr int kRDirect = -1;

    // Everything that changes at run time. Plain data: copying it is a save state.
    struct State {
        uint16_t pc = 0, prev_pc = 0, op = 0, prev_op = 0, div = 0;
        uint16_t stack[2] = {};
        int32_t lag = 0;            // crystal ticks not yet spent on instructions
        uint8_t param = 0, acc = 0, bl = 0, bm = 0, bmask = 0, c = 0, w = 0;
        uint8_t r = 0, r_out = 0, gamma = 0, clk_div = 2;
        uint8_t l = 0, x = 0, y = 0, bp = 0, bc = 0;
        uint8_t skip = 0, halt = 0;
        uint8_t mel_rd = 0, mel_step = 0, mel_duty = 0, mel_index = 0, mel_addr = 0;
        uint8_t ox[9] = {}, o[9] = {}, mx = 0, cb = 0, rsub = 0; // SM5A display latches
        uint8_t ram[128] = {};
    };

    // `r_mask`: which divider bit gates the buzzer (kRDirect = none).
    Sm5xx(Chip chip, Bus& bus, int r_mask);

    // Copies the ROM. Returns false when the size cannot be right for the chip.
    bool load(const uint8_t* rom, size_t size, const uint8_t* melody, size_t melody_size);

    void power_on();   // clears RAM, then resets
    void reset();      // the ACL button: RAM survives
    void tick(bool held = false); // one 32768 Hz crystal period; `held` = ACL is down

    // LCD row outputs. SM51x: index = group(a,b,bs,c) * 4 + common, 16 bits.
    // SM5A: index = output group * 2 + common, 4 bits.
    int segment_rows() const { return chip_ == Chip::SM5A ? 18 : 16; }
    uint16_t segment_row(int index) const;

    void (*on_step)(const State&) = nullptr; // debugging: called before each executed instruction

    Chip chip() const { return chip_; }
    State& state() { return s_; }
    const State& state() const { return s_; }

private:
    uint8_t rom(uint16_t a) const { return rom_[a & 0xfff]; }
    uint8_t ram_addr() const;
    uint8_t ram_r() const { return s_.ram[ram_addr()]; }
    void ram_w(uint8_t v) { s_.ram[ram_addr()] = v & 0xf; }
    void push();
    void pop();
    void branch(uint8_t pu, uint8_t pm, uint8_t pl);
    void inc_pc();
    void step();                 // one instruction
    void sound();
    bool two_byte(uint8_t op) const;
    bool exec_common(uint8_t op); // opcodes that are identical on every chip
    void exec_sm5a(uint8_t op);
    void exec_sm510(uint8_t op);
    void exec_sm511(uint8_t op);
    void shift_w(uint8_t v);
    uint8_t digit() const;
    void set_r(uint8_t out);

    Chip chip_;
    Bus& bus_;
    int r_mask_;
    int levels_;
    int cycles_ = 0;             // machine cycles used by the current instruction
    uint16_t prg_mask_;
    std::vector<uint8_t> rom_, melody_;
    State s_;
};

} // namespace gw
