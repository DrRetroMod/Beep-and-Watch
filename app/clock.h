#pragma once
#include "../core/machine.h"
namespace ui {
// Moves a handheld's clock forward by the time it was closed. A unit showing the time redraws
// it; a game in progress is not run. Returns the seconds still owed (under a minute), or -1
// with nothing changed when the clock is not running (for example, not set after a reset).
int advance_clock(gw::Machine& m, long long seconds);
// The time of day in minutes, or -1. Without a PM mark, afternoon reads as morning.
int clock_minutes(gw::Machine& m);
} // namespace ui
