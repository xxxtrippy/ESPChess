// Memory tester (Simon-style) on the 8x8. Each level adds one square to a
// growing sequence; watch it play back, then repeat it by tapping. One wrong
// tap ends the run. Level = sequence length. Portable (no Arduino).
#pragma once
#include <cstdint>
#include "hal.h"
#include "board_map.h"

namespace memgame {

enum Phase { PH_SHOW, PH_INPUT, PH_FAIL };
constexpr int MAXLEN = 64;

class Game {
public:
    uint8_t seq[MAXLEN]; int len;
    int level=0;
    int hiscore=0;          // best level reached; persists across restarts
    Phase phase;
    int showIdx; bool showOn; long showT;
    int inputPos;
    int feedback;        // 0 none, 1 good, 2 bad (flash colour on last square)
    int fbSquare; long fbT;
    bool over;
    uint32_t rng;

    void reset(long now, uint32_t seed);
    void onSquare(int sq, long now);   // sq = (row-1)*8 + (col-1), 0..63
    void onRestart(long now){ reset(now, rng ^ (uint32_t)now ^ 0x51A1u); }
    void update(long now);
    void render(hal::ILeds& leds) const;

    // tunables (ms)
    long onMs=460, offMs=200, fbMs=250;
private:
    void addStep();
    void startShow(long now);
};

} // namespace memgame
