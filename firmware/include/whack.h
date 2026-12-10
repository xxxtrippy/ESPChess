// Whack-a-mole speed test on the 8x8. A "mole" lights on a random square; tap
// it before its time window elapses. Every few hits the window shrinks (faster).
// A missed mole (timeout) ends the run. Portable (no Arduino).
#pragma once
#include <cstdint>
#include "hal.h"
#include "board_map.h"

namespace whack {

class Game {
public:
    int mole;            // current mole square 0..63
    long moleStart, window;
    int score, level, hits;
    int hiscore=0;          // best score; persists across restarts
    bool over;
    int flash; long flashT; int flashSq;   // hit feedback
    uint32_t rng;

    void reset(long now, uint32_t seed);
    void onSquare(int sq, long now);        // tap a square 0..63
    void onRestart(long now){ reset(now, rng ^ (uint32_t)now ^ 0x3A9Eu); }
    void update(long now);                   // timeout -> game over
    void render(hal::ILeds& leds) const;

    long window0=1200, windowMin=260; int hitsPerLevel=5; long step=90;
private:
    void spawn(long now);
    long windowFor(int lvl) const { long w=window0-(lvl-1)*step; return w<windowMin?windowMin:w; }
};

} // namespace whack
