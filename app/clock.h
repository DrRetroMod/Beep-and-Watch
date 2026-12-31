#pragma once
#include "../core/machine.h"
#include <functional>
namespace ui {
// Moves a handheld's clock forward by the time it was closed. A unit showing the time redraws
// it; a game in progress is not run. Returns the seconds still owed (under a minute), or -1
// with nothing changed when the clock is not running (for example, not set after a reset).
int advance_clock(gw::Machine& m, long long seconds);
// The unit's own count of the time in minutes, or -1; two hours behind the time of day. Without a PM mark, afternoon reads as morning.
int clock_minutes(gw::Machine& m);

// The other way: the clock as it should be, `second` seconds after midnight.
struct ClockFix {
    enum { None, Stands, Right, Shown, Hidden } what = None; // no clock known; not running yet; nothing to do; the unit has been run on
    int minute = 0;                                          // until its display is right; only the hidden time was changed: to this, as clock_minutes()
};
// Puts a running clock right. A unit showing the time redraws it by itself; of a game or another display nothing changes.
ClockFix set_clock(gw::Machine& m, int second);
// Before the clock runs (after a reset it waits for a button): the time from which it will start. False if there is none to set.
bool lay_clock(gw::Machine& m, int minute_of_day);
void put_clock(gw::Machine& m, int minute); // as clock_minutes()
// What the unit's Time or Alarm button would do now, found out by pressing it on `m`, which is left as it was.
enum class Press {
    Free,     // it does its work, and no round is lost
    Nothing,  // the unit does not take it: most of them during a round
    EndsRound // it works, but the round would be over; also when that cannot be told for sure
};
Press try_press(gw::Machine& m, gw::Action a);
// Back to where the unit shows the time and waits for a game, whatever it does now. Most units ignore Time during a round: then the
// round goes on by itself until it is lost, so that the unit counts its high score as always. The clock stands still meanwhile, the
// alarm stays. `stop` is asked now and then. False, with nothing changed, if it did not get there.
bool show_time(gw::Machine& m, const std::function<bool()>& stop = nullptr);
} // namespace ui
