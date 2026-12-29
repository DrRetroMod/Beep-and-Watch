// license:BSD-3-Clause
// Board behaviour derived from MAME's hh_sm510.cpp (copyright-holders: hap, Henrik Algestam).
#include "machine.h"

#include <algorithm>
#include <cstring>

namespace gw {

#include "games.inc"

const std::vector<const GameInfo*>& all_games() {
    static const std::vector<const GameInfo*> list = [] {
        std::vector<const GameInfo*> v;
        for (auto& g : kGames) v.push_back(&g);
        return v;
    }();
    return list;
}

const GameInfo* find_game(const std::string& id) {
    for (auto* g : all_games()) if (id == g->id) return g;
    return nullptr;
}

Machine::Machine(const GameInfo& info) : info_(info), cpu_(info.chip, *this, info.r_mask) {
    idle_[PORT_BA] = idle_[PORT_B] = 1; // pulled up when not wired
    for (int i = 0; i < info.input_count; i++) {
        const auto& in = info.inputs[i];
        if (in.port == PORT_BA || in.port == PORT_B) idle_[in.port] = 0; // wired: not floating
        if (in.active_low) idle_[in.port] |= in.mask;
    }
    ports_ = idle_;
}

bool Machine::load(const std::vector<uint8_t>& rom, const std::vector<uint8_t>& melody) {
    if (!cpu_.load(rom.data(), rom.size(), melody.data(), melody.size())) return false;
    power_on();
    return true;
}

void Machine::power_on() {
    mux_ = piezo_ = 0;
    ticks_ = 0;
    std::memset(decay_, 0, sizeof decay_);
    cpu_.power_on();
}

void Machine::set_input(int index, bool pressed) {
    const auto& in = info_.inputs[index];
    const bool was = this->pressed(in.port, in.mask);
    if (pressed != in.active_low) ports_[in.port] |= in.mask; else ports_[in.port] &= ~in.mask;
    if (in.port == PORT_ACL && was && !pressed) cpu_.reset();
}

void Machine::press(Action a, bool pressed, int player) {
    for (int i = 0; i < info_.input_count; i++)
        if (info_.inputs[i].action == a && info_.inputs[i].player == player) set_input(i, pressed);
}

bool Machine::pressed(uint8_t port, uint8_t mask) const {
    return port < PORT_COUNT && ((ports_[port] ^ idle_[port]) & mask);
}

uint8_t Machine::read_k() {
    uint8_t k = 0;
    for (int i = 0; i < info_.columns; i++)
        if (mux_ >> i & 1) k |= ports_[i];
    if (info_.fixed_column >= 0) k |= ports_[info_.fixed_column];
    return k;
}

void Machine::write_r(uint8_t v) {
    if (info_.chip == Chip::SM5A) { // R1 = piezo, R2-R4 = button strobes
        piezo_ = v & 1;
        mux_ = v >> 1;
    } else {
        piezo_ = v >> info_.piezo_bit & 1;
    }
}

void Machine::run(int ticks, std::vector<uint8_t>* audio) {
    const bool held = ports_[PORT_ACL] & 1;
    for (int i = 0; i < ticks; i++) {
        cpu_.tick(held);
        if ((++ticks_ & 31) == 0) update_lcd();
        if (audio) audio->push_back(piezo_);
    }
}

void Machine::update_lcd() {
    const int cols = info_.chip == Chip::SM5A ? 4 : 16;
    const int top = info_.decay_pivot + info_.decay_len;
    for (int r = 0; r < cpu_.segment_rows(); r++) {
        const uint16_t row = cpu_.segment_row(r);
        for (int b = 0; b < cols; b++) {
            uint8_t& d = decay_[r][b];
            if (row >> b & 1) { if (d < top) d++; } else if (d > 0) d--;
        }
    }
}

int Machine::index(int group, int bit, int common) const {
    const bool a = info_.chip == Chip::SM5A;
    // SVG group order on SM51x is a, b, bs, c - the same as the row order
    const int commons = a ? 2 : 4, groups = a ? 9 : 4, bits = a ? 4 : 16;
    if (group < 0 || group >= groups || bit < 0 || bit >= bits || common < 0 || common >= commons) return -1;
    return (group * commons + common) * kMaxCols + bit;
}

bool Machine::segment_on(int group, int bit, int common) const {
    const int i = index(group, bit, common);
    return i >= 0 && decay_[i / kMaxCols][i % kMaxCols] >= info_.decay_pivot;
}

float Machine::segment_level(int group, int bit, int common) const {
    const int i = index(group, bit, common);
    if (i < 0) return 0;
    // Below the pivot MAME shows nothing: those are multiplexing glitches, not
    // visible segments. Above it, darkness follows the remaining persistence.
    const int d = decay_[i / kMaxCols][i % kMaxCols];
    if (d < info_.decay_pivot) return 0;
    return std::min(1.0f, float(d - info_.decay_pivot + 1) / float(std::max(1, info_.decay_len / 2)));
}

// --- save states -------------------------------------------------------------
// Little-endian, field by field, so files move between platforms.

namespace {
constexpr uint32_t kMagic = 0x31535747; // "GWS1"

struct Writer {
    std::vector<uint8_t>& out;
    template <class T> void operator()(const T& v) {
        for (size_t i = 0; i < sizeof(T); i++) out.push_back(uint8_t(uint64_t(v) >> (8 * i)));
    }
    template <class T, size_t N> void operator()(const T (&a)[N]) { for (auto& v : a) (*this)(v); }
};
struct Reader {
    const std::vector<uint8_t>& in;
    size_t pos = 0;
    bool ok = true;
    template <class T> void operator()(T& v) {
        if (pos + sizeof(T) > in.size()) { ok = false; return; }
        uint64_t x = 0;
        for (size_t i = 0; i < sizeof(T); i++) x |= uint64_t(in[pos++]) << (8 * i);
        v = T(x);
    }
    template <class T, size_t N> void operator()(T (&a)[N]) { for (auto& v : a) (*this)(v); }
};
template <class V, class S> void visit(V& v, S& s) {
    v(s.pc); v(s.prev_pc); v(s.op); v(s.prev_op); v(s.div); v(s.stack); v(s.lag);
    v(s.param); v(s.acc); v(s.bl); v(s.bm); v(s.bmask); v(s.c); v(s.w);
    v(s.r); v(s.r_out); v(s.gamma); v(s.clk_div);
    v(s.l); v(s.x); v(s.y); v(s.bp); v(s.bc); v(s.skip); v(s.halt);
    v(s.mel_rd); v(s.mel_step); v(s.mel_duty); v(s.mel_index); v(s.mel_addr);
    v(s.ox); v(s.o); v(s.mx); v(s.cb); v(s.rsub); v(s.ram);
}
} // namespace

std::vector<uint8_t> Machine::save() const {
    std::vector<uint8_t> out;
    Writer w{out};
    w(kMagic);
    w(info_.rom_crc);
    visit(w, cpu_.state());
    w(mux_); w(piezo_); w(ticks_); w(decay_);
    return out;
}

bool Machine::restore(const std::vector<uint8_t>& data) {
    Reader r{data};
    uint32_t magic = 0, crc = 0;
    r(magic); r(crc);
    if (!r.ok || magic != kMagic || crc != info_.rom_crc) return false;
    Sm5xx::State s;
    uint8_t mux = 0, piezo = 0, decay[kMaxRows][kMaxCols];
    uint64_t ticks = 0;
    visit(r, s);
    r(mux); r(piezo); r(ticks); r(decay);
    // reject values that would index out of range
    if (!r.ok || r.pos != data.size() || (s.clk_div != 2 && s.clk_div != 4) || s.mel_index > 3 || s.lag > 64 || s.lag < -64 || s.bl > 15 || s.bm > 7 || s.acc > 15) return false;
    cpu_.state() = s;
    mux_ = mux; piezo_ = piezo; ticks_ = ticks;
    std::memcpy(decay_, decay, sizeof decay_);
    return true;
}

} // namespace gw
