// Interactive LED matrix generator on the 8x8. The grid reacts to presses; the
// outer ring selects effect, colour, speed, brightness, decay and background.
// Portable (no Arduino).
#pragma once
#include <cstdint>
#include "hal.h"
#include "board_map.h"

namespace fxgrid {

enum Effect { FX_PAINT=0, FX_RIPPLE, FX_RAINBOW, FX_LIFE, FX_SPARKLE, FX_COUNT };
enum ColorMode { CM_FIXED=0, CM_RAINBOW, CM_RANDOM, CM_COUNT };

struct Ripple { int8_t cx, cy; long start; hw::RGB col; bool on; };

class Grid {
public:
    hw::RGB buf[64];           // current displayed field (pre-brightness)
    bool    life[64];          // Game of Life cells (FX_LIFE)

    Effect effect=FX_PAINT;
    int colorIdx=0;            // index into the 7-colour palette
    ColorMode colorMode=CM_FIXED;
    int speedIdx=2;            // 0=slow .. 5=fast
    int brightness=180;        // 16..255
    int decayIdx=1;            // 0=none,1,2,3 (trail fade)
    int bgMode=0;              // 0 off, 1 dim colour, 2 rainbow wash
    bool playing=true;

    long frame=0, lastTick=0;
    uint32_t rng=0x1234u, hue=0;
    static constexpr int NRIP=12;
    Ripple rip[NRIP];

    void reset(long now, uint32_t seed);
    void onGrid(int r,int c,long now);                 // press inside 8x8
    void onControl(hw::Control ctl,int seg,long now);  // outer-ring press
    void update(long now);
    void render(hal::ILeds& leds) const;

    // helpers / tests
    long tickMs() const;
    hw::RGB paletteColor(int i) const;
    hw::RGB eventColor(long now);
    void stepLife();
    void clearField();
private:
    void spawnRipple(int r,int c,hw::RGB col,long now);
    void composeRipples();
    void renderRainbow();
    void renderSparkle();
    hw::RGB bgColor(int r,int c) const;
};

} // namespace fxgrid
