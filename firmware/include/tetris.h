// Tetris on the 8x8 chess area. Small-board piece set: the two trominoes
// (I3 = 3 in a line, L3 = corner) and the O (2x2 square). The outer ring of
// control buttons is used for the game controls. Portable (no Arduino).
#pragma once
#include <cstdint>
#include "hal.h"
#include "board_map.h"

namespace tetris {

enum Input { IN_NONE=0, IN_LEFT, IN_RIGHT, IN_ROTATE, IN_SOFT, IN_HARD, IN_PAUSE, IN_RESTART };
constexpr int W=8, H=8;               // 8x8 playfield (chess squares)

// piece ids / colours: 1=O(yellow) 2=I3(cyan) 3=L3(orange)
enum { PC_O=0, PC_I3=1, PC_L3=2, PC_COUNT=3 };

class Game {
public:
    uint8_t field[H][W];              // 0 empty, else colour id 1..3
    int type, rot, px, py;            // current piece: kind, rotation, origin col/row
    bool over, paused, started;
    int score, lines, level;
    uint32_t rng;
    long lastDrop, dropMs;

    void reset(long now, uint32_t seed);
    void input(Input in, long now);
    void update(long now);            // gravity tick
    void render(hal::ILeds& leds) const;

    // --- helpers (also used by tests) ---
    bool hit(int t,int rt,int ox,int oy) const;   // would this placement collide?
    bool cell(int r,int c,uint8_t& colId) const;  // field OR current piece at (r,c)?
    int  clearFullRows();                          // clear completed rows, return count
    static int shape(int type,int rot,int8_t dr[4],int8_t dc[4]); // cells; returns n

private:
    void spawn(long now);
    void lockPiece(long now);
};

} // namespace tetris
