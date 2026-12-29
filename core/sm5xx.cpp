// license:BSD-3-Clause
// Derived from MAME's src/devices/cpu/sm510 (copyright-holders: hap; thanks-to: Igor).
#include "sm5xx.h"

#include <algorithm>
#include <cstring>

namespace gw {

Sm5xx::Sm5xx(Chip chip, Bus& bus, int r_mask)
    : chip_(chip), bus_(bus), r_mask_(r_mask), levels_(chip == Chip::SM5A ? 1 : 2),
      prg_mask_(chip == Chip::SM5A ? 0x7ff : 0xfff), rom_(0x1000, 0) {}

bool Sm5xx::load(const uint8_t* rom, size_t size, const uint8_t* melody, size_t melody_size) {
    std::fill(rom_.begin(), rom_.end(), 0);
    melody_.clear();
    if (chip_ == Chip::SM5A) {
        if (size < 0x740 || size > 0x800) return false;
        std::copy(rom, rom + 0x740, rom_.begin());
        for (int m = 0x740; m < 0x800; m += 0x40) // last page is mirrored
            std::copy(rom + 0x700, rom + 0x740, rom_.begin() + m);
        return true;
    }
    if (size != 0x1000) return false;
    std::copy(rom, rom + size, rom_.begin());
    if (chip_ == Chip::SM510) { // only 0x2c0 of every 0x400 bytes exist
        for (int b = 0; b < 0x1000; b += 0x400)
            std::fill(rom_.begin() + b + 0x2c0, rom_.begin() + b + 0x400, 0);
        return true;
    }
    if (melody_size != 0x100) return false;
    melody_.assign(melody, melody + melody_size);
    return true;
}

void Sm5xx::power_on() {
    s_ = State{};
    reset();
}

void Sm5xx::reset() {
    s_.skip = s_.halt = 0;
    s_.bmask = 0;
    s_.op = s_.prev_op = 0;
    if (chip_ == Chip::SM5A) branch(0, 0xf, 0); else branch(3, 7, 0);
    s_.prev_pc = s_.pc;
    s_.bp = 1;
    s_.bc = 0;
    s_.y = 0;
    s_.r = s_.r_out = 0;
    bus_.write_r(0);

    if (chip_ == Chip::SM5A) {
        push();
        s_.div &= 0x3f;
        s_.gamma = 1;
        s_.cb = 0;
        s_.rsub = 0;
        s_.r = 0xf;
    } else if (chip_ != Chip::SM510) {
        s_.mel_rd &= ~1;
        s_.clk_div = 4; // SM511/SM512 start at 8 kHz
    }
}

void Sm5xx::tick(bool held) {
    // The CPU runs just before the divider advances, and an instruction's cost is
    // charged at the clock rate in effect when it ends. Both match MAME exactly.
    for (s_.lag++; s_.lag >= s_.clk_div; s_.lag -= cycles_ * s_.clk_div) {
        cycles_ = 0;
        if (held) { cycles_ = 1; continue; } // the CPU stops, the crystal does not
        if (s_.halt) {
            cycles_ = 1;
            if (!s_.gamma && bus_.read_k() == 0) continue;
            s_.halt = 0;
            if (chip_ == Chip::SM5A) { s_.cb = 0; branch(0, 0, 0); } else branch(1, 0, 0);
        }
        step();
    }
    s_.div = (s_.div + 1) & 0x7fff;
    if (s_.div == 0) s_.gamma = 1;
    sound();
}

void Sm5xx::step() {
    if (on_step && !s_.skip) on_step(s_);
    cycles_++;
    s_.prev_op = s_.op;
    s_.prev_pc = s_.pc;
    const uint8_t op = rom(s_.pc);
    s_.op = op;
    inc_pc();
    if (two_byte(op)) {
        cycles_++;
        s_.param = rom(s_.pc);
        inc_pc();
    }
    if (s_.skip) { // a skipped instruction still takes its full time
        s_.skip = 0;
        s_.op = 0;
        return;
    }
    if (!exec_common(op)) {
        switch (chip_) {
        case Chip::SM5A: exec_sm5a(op); break;
        case Chip::SM510: exec_sm510(op); break;
        default: exec_sm511(op); break;
        }
    }
    // SBM on SM51x lasts for exactly one following instruction
    s_.bmask = (chip_ != Chip::SM5A && s_.op == 0x02) ? 0x40 : 0;
}

// --- helpers ---------------------------------------------------------------

uint8_t Sm5xx::ram_addr() const {
    uint8_t a = (s_.bmask | s_.bm << 4 | s_.bl) & 0x7f;
    if (chip_ == Chip::SM5A) { // 5 x 13 nibbles
        if ((a & 0xf) > 0xc) a &= 0x7c;
        if (a & 0x40) a &= 0x4f;
    }
    return a;
}

void Sm5xx::push() {
    if (levels_ == 2) s_.stack[1] = s_.stack[0];
    s_.stack[0] = s_.pc;
}

void Sm5xx::pop() {
    s_.pc = s_.stack[0] & prg_mask_;
    if (levels_ == 2) s_.stack[0] = s_.stack[1];
}

void Sm5xx::branch(uint8_t pu, uint8_t pm, uint8_t pl) {
    s_.pc = ((pu << 10) | ((pm << 6) & 0x3c0) | (pl & 0x3f)) & prg_mask_;
}

void Sm5xx::inc_pc() { // the low 6 bits are a shift register, not a counter
    const int feed = ((s_.pc >> 1 ^ s_.pc) & 1) ? 0 : 0x20;
    s_.pc = feed | (s_.pc >> 1 & 0x1f) | (s_.pc & ~0x3f);
}

bool Sm5xx::two_byte(uint8_t op) const {
    switch (chip_) {
    case Chip::SM5A: return op == 0x5e || op == 0x5f;
    case Chip::SM510: return op == 0x5f || (op & 0xf0) == 0x70;
    default: return (op >= 0x5f && op <= 0x61) || (op & 0xf0) == 0x70 || (op & 0xfc) == 0x68;
    }
}

void Sm5xx::shift_w(uint8_t v) {
    for (int i = 0; i < 8; i++) s_.ox[i] = s_.ox[i + 1];
    s_.ox[8] = v;
}

uint8_t Sm5xx::digit() const {
    static const uint8_t lut[0x20] = {
        0xe, 0x0, 0xc, 0x8, 0x2, 0xa, 0xe, 0x2, 0xe, 0xa, 0x0, 0x0, 0x2, 0xa, 0x2, 0x2,
        0xb, 0x9, 0x7, 0xf, 0xd, 0xe, 0xe, 0xb, 0xf, 0xf, 0x4, 0x0, 0xd, 0xe, 0x4, 0x0};
    const uint8_t sel = s_.bp >> 3 & 1;
    return lut[sel << 4 | s_.acc] | (~sel & s_.mx);
}

// --- display ---------------------------------------------------------------

uint16_t Sm5xx::segment_row(int index) const {
    if (chip_ == Chip::SM5A) {
        const int o = index >> 1;
        return (s_.bp & 1) ? ((index & 1) ? s_.ox[o] : s_.o[o]) : 0;
    }
    if (s_.bc || !(s_.bp & 1)) return 0;
    const int h = index & 3;
    int base;
    switch (index >> 2) {
    case 0: base = 0x60; break;
    case 1: base = 0x70; break;
    case 2: {
        const uint8_t blink = (s_.div & 0x4000) ? s_.y : 0;
        return ((s_.l & ~blink) >> h & 1) | ((s_.x * 2) >> h & 2);
    }
    default:
        if (chip_ != Chip::SM512) return 0;
        base = 0x50;
    }
    uint16_t row = 0;
    for (int i = 0; i < 16; i++) row |= (s_.ram[base + i] >> h & 1) << i;
    return row;
}

// --- sound -----------------------------------------------------------------

void Sm5xx::set_r(uint8_t out) {
    if (out != s_.r_out) {
        s_.r_out = out;
        bus_.write_r(out);
    }
}

void Sm5xx::sound() {
    if (chip_ == Chip::SM5A) {
        const uint8_t mask = r_mask_ == kRDirect ? 1 : (s_.div >> r_mask_ & 1);
        set_r((mask & ~s_.r) | (~s_.r & 0xe));
        return;
    }
    if (chip_ == Chip::SM510) {
        if (r_mask_ == kRDirect) { set_r(s_.r & 3); return; }
        uint8_t out = s_.div >> r_mask_ & 1;
        out |= (out << 1) ^ 2; // R2 is the inverse phase
        set_r(out & s_.r);
        return;
    }

    // SM511/SM512 melody generator
    if (melody_.empty()) return;
    static const uint8_t cycles[4][16] = {
        {0, 0, 7, 8, 8, 9, 9, 10, 11, 11, 12, 13, 14, 14, 0, 0},
        {0, 0, 8, 8, 9, 9, 10, 11, 11, 12, 13, 13, 14, 15, 0, 0},
        {0, 0, 8, 8, 9, 9, 10, 10, 11, 12, 12, 13, 14, 15, 0, 0},
        {0, 0, 8, 9, 9, 10, 10, 11, 11, 12, 13, 14, 14, 15, 0, 0}};
    const uint8_t cmd = melody_[s_.mel_addr] & 0x3f;
    const uint8_t note = cmd & 0xf;
    uint8_t out = 0;
    if (note >= 2 && note <= 13) {
        out = s_.mel_index & s_.mel_rd & 1;
        s_.mel_duty++;
        const int shift = ~cmd >> 4 & 1; // octave
        if (s_.mel_duty >= (cycles[s_.mel_index][note] << shift)) {
            s_.mel_duty = 0;
            s_.mel_index = (s_.mel_index + 1) & 3;
        }
    } else if (note == 1) {
        s_.mel_rd |= 2; // end of tune
    }
    if ((s_.div & 0x7f) == 0) {
        s_.mel_step = (s_.mel_step + 1) & ((cmd & 0x20) ? 0x1f : 0x0f);
        if (s_.mel_step == 0) s_.mel_addr++;
    }
    set_r(out);
}

// --- instructions ----------------------------------------------------------

bool Sm5xx::exec_common(uint8_t op) {
    State& s = s_;
    const bool sm5a = chip_ == Chip::SM5A;
    auto incb = [&] { s.bl = (s.bl + 1) & 0xf; s.skip = sm5a ? s.bl == 8 : s.bl == 0; };
    auto decb = [&] { s.bl = (s.bl - 1) & 0xf; s.skip = s.bl == 0xf; };
    auto exc = [&] { const uint8_t a = s.acc; s.acc = ram_r(); ram_w(a); s.bm ^= op & 3; };
    const uint8_t bit = 1 << (op & 3);

    switch (op & 0xf0) {
    case 0x20: // LAX: only the first of a run counts
        if ((s.op & ~0xf) != (s.prev_op & ~0xf)) s.acc = op & 0xf;
        return true;
    case 0x30: // ADX
        s.acc += op & 0xf;
        s.skip = (op & 0xf) != 10 && (s.acc & 0x10);
        s.acc &= 0xf;
        return true;
    case 0x40: // LB
        if (sm5a) {
            s.bm = op & 3;
            s.bl = (op >> 2 & 3) | ((op & 0xc) ? 8 : 0);
        } else {
            s.bm = (s.bm & 4) | (op & 3);
            s.bl = (op >> 2 & 3) | ((op & 0xc) ? 0xc : 0);
        }
        return true;
    }
    switch (op & 0xfc) {
    case 0x04: ram_w(ram_r() & ~bit); return true;                // RM
    case 0x0c: ram_w(ram_r() | bit); return true;                 // SM
    case 0x10: exc(); return true;                                // EXC
    case 0x14: exc(); incb(); return true;                        // EXCI
    case 0x18: s.acc = ram_r(); s.bm ^= op & 3; return true;      // LDA
    case 0x1c: exc(); decb(); return true;                        // EXCD
    case 0x54: s.skip = (ram_r() & bit) != 0; return true;        // TMI
    }
    switch (op) {
    case 0x08: s.acc = (s.acc + ram_r()) & 0xf; return true;      // ADD
    case 0x09:                                                    // ADD11
        s.acc += ram_r() + s.c;
        s.c = s.acc >> 4 & 1;
        s.skip = s.c;
        s.acc &= 0xf;
        return true;
    case 0x0a: s.acc ^= 0xf; return true;                         // COMA
    case 0x0b: std::swap(s.acc, s.bl); return true;               // EXBLA
    case 0x51: s.skip = bus_.read_b(); return true;               // TB
    case 0x52: s.skip = !s.c; return true;                        // TC
    case 0x53: s.skip = s.acc == ram_r(); return true;            // TAM
    case 0x58: s.skip = !s.gamma; s.gamma = 0; return true;       // TIS
    case 0x5a: s.skip = !s.acc; return true;                      // TA0
    case 0x5b: s.skip = s.acc == s.bl; return true;               // TABL
    case 0x5f: s.bl = s.param & 0xf; s.bm = (s.param & 0x7f) >> 4; return true; // LBL
    case 0x64: incb(); return true;                               // INCB
    case 0x65: s.div = sm5a ? s.div & 0x3f : 0; return true;      // IDIV
    case 0x66: s.c = 0; return true;                              // RC
    case 0x67: s.c = 1; return true;                              // SC
    case 0x6c: decb(); return true;                               // DECB
    case 0x6e: pop(); if (sm5a) s.rsub = 0; return true;          // RTN0
    case 0x6f: pop(); if (sm5a) s.rsub = 0; s.skip = 1; return true; // RTN1
    }
    return false;
}

void Sm5xx::exec_sm5a(uint8_t op) {
    State& s = s_;
    if (op >= 0x80 && op < 0xc0) { // TR: jump, long unless in a subroutine
        s.pc = (s.pc & ~0x3f) | (op & 0x3f);
        if (!s.rsub) branch(s.cb, s.stack[0] >> 6 & 0xf, s.pc & 0x3f);
        return;
    }
    if (op >= 0xc0) { // TRS: call
        if (!s.rsub) {
            s.rsub = 1;
            const uint8_t su = s.stack[0] >> 6 & 0xf;
            push();
            branch(1, 0, op & 0x3f);
            if ((s.prev_op & 0xf0) == 0x70) branch(s.cb, su, s.pc & 0x3f); // after SSR
        } else {
            s.pc = (s.pc & ~0xff) | ((op << 2) & 0xc0) | (op & 0xf);
        }
        return;
    }
    if ((op & 0xf0) == 0x70) { // SSR
        s.stack[0] = (s.stack[0] & ~0x3c0) | ((op & 0xf) << 6);
        return;
    }
    switch (op) {
    case 0x01: s.r = s.acc; sound(); break;            // ATR
    case 0x02: s.bm |= 4; break;                       // SBM
    case 0x03: s.bp = s.acc; break;                    // ATBP
    case 0x50: s.skip = bus_.read_ba(); break;         // TAL
    case 0x59: s.o[8] = s.ox[8]; s.o[7] = s.ox[7]; break; // PTW
    case 0x5c: std::copy(s.ox, s.ox + 9, s.o); break;  // TW
    case 0x5d: shift_w(digit()); break;                // DTW
    case 0x5e:
        s.op = op << 8 | s.param;
        if (s.param == 0x00) s.halt = 1;               // CEND
        else if (s.param == 0x04) s.acc = s.div >> 11 & 0xf; // DTA
        break;
    case 0x60: s.bp ^= 8; break;                       // COMCN
    case 0x61: s.ox[7] = s.ox[8]; s.ox[8] = digit(); break; // PDTW
    case 0x62: shift_w(s.acc & 7); break;              // WR
    case 0x63: shift_w(s.acc | 8); break;              // WS
    case 0x68: s.mx = 0; s.acc = 0; break;             // RMF
    case 0x69: s.mx = 1; break;                        // SMF
    case 0x6a: s.acc = bus_.read_k() & 0xf; break;     // KTA
    case 0x6b: s.bm &= ~4; break;                      // RBM
    case 0x6d: s.cb ^= 1; break;                       // COMCB
    default: break;                                    // SKIP / undefined
    }
}

void Sm5xx::exec_sm510(uint8_t op) {
    State& s = s_;
    if (op >= 0x80 && op < 0xc0) { s.pc = (s.pc & ~0x3f) | (op & 0x3f); return; } // T
    if (op >= 0xc0) { // TM: call through the pointer table on page 0
        cycles_++;
        push();
        const uint8_t idx = rom(op & 0x3f);
        branch(idx >> 6 & 3, 4, idx & 0x3f);
        return;
    }
    if ((op & 0xf0) == 0x70) {
        if (op >= 0x7c) { push(); branch(s.param >> 6 & 3, op & 3, s.param & 0x3f); } // TML
        else branch(s.param >> 6 & 3, op & 0xf, s.param & 0x3f);                      // TL
        return;
    }
    switch (op) {
    case 0x01: s.bp = s.acc; break;                              // ATBP
    case 0x03: s.pc = (s.prev_pc & ~0xf) | s.acc; break;         // ATPL
    case 0x59: s.l = s.acc; break;                               // ATL
    case 0x5d: s.halt = 1; break;                                // CEND
    case 0x5e: s.skip = bus_.read_ba(); break;                   // TAL
    case 0x60: s.y = s.acc; break;                               // ATFC
    case 0x61: s.r = s.acc; sound(); break;                      // ATR
    case 0x62: s.w = s.w << 1; bus_.write_s(s.w); break;         // WR
    case 0x63: s.w = s.w << 1 | 1; bus_.write_s(s.w); break;     // WS
    case 0x68: s.skip = (s.div & 0x4000) != 0; break;            // TF1
    case 0x69: s.skip = (s.div & 0x0800) != 0; break;            // TF4
    case 0x6a: s.acc = bus_.read_k() & 0xf; break;               // KTA
    case 0x6b: { const uint8_t c = s.acc & 1; s.acc = s.acc >> 1 | s.c << 3; s.c = c; break; } // ROT
    case 0x6d: s.bc = s.c; break;                                // BDC
    default: break;                                              // SKIP, SBM, undefined
    }
}

void Sm5xx::exec_sm511(uint8_t op) {
    State& s = s_;
    if (op >= 0x80 && op < 0xc0) { s.pc = (s.pc & ~0x3f) | (op & 0x3f); return; } // T
    if (op >= 0xc0) { // TM
        cycles_++;
        push();
        const uint8_t idx = rom(op & 0x3f);
        branch(idx >> 6 & 3, 4, idx & 0x3f);
        return;
    }
    if ((op & 0xf0) == 0x70) { branch(s.param >> 6 & 3, op & 0xf, s.param & 0x3f); return; } // TL
    if ((op & 0xfc) == 0x68) { push(); branch(s.param >> 6 & 3, op & 3, s.param & 0x3f); return; } // TML
    switch (op) {
    case 0x00: { const uint8_t c = s.acc & 1; s.acc = s.acc >> 1 | s.c << 3; s.c = c; break; } // ROT
    case 0x01: s.acc = s.div >> 11 & 0xf; break;                 // DTA
    case 0x03: s.pc = (s.prev_pc & ~0xf) | s.acc; break;         // ATPL
    case 0x50: s.acc = bus_.read_k() & 0xf; break;               // KTA
    case 0x59: s.l = s.acc; break;                               // ATL
    case 0x5c: s.x = s.acc; break;                               // ATX
    case 0x5d: s.halt = 1; break;                                // CEND
    case 0x5e: s.skip = bus_.read_ba(); break;                   // TAL
    case 0x60:
        s.op = op << 8 | s.param;
        switch (s.param) {
        case 0x30: s.mel_rd &= ~1; break;                        // RME
        case 0x31: s.mel_rd |= 1; break;                         // SME
        case 0x32: s.skip = (s.mel_rd & 2) != 0; s.mel_rd &= ~2; break; // TMEL
        case 0x33: s.y = s.acc; break;                           // ATFC
        case 0x34: s.bc = s.c; break;                            // BDC
        case 0x35: s.bp = s.acc; break;                          // ATBP
        case 0x36: s.clk_div = 2; break;                         // 16 kHz
        case 0x37: s.clk_div = 4; break;                         // 8 kHz
        }
        break;
    case 0x61: s.mel_addr = s.param; s.mel_step = 0; break;      // PRE
    case 0x62: s.w = s.w << 1; break;                            // WR
    case 0x63: s.w = s.w << 1 | 1; break;                        // WS
    case 0x6d: bus_.write_s(s.w); break;                         // PTW
    default: break;                                              // SBM, undefined
    }
}

} // namespace gw
