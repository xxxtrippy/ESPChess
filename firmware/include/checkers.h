// Checkers (English draughts) on the 8x8 dark squares. Mandatory capture,
// multi-jumps, kings. 2-player or vs a simple AI. Portable (no Arduino).
#pragma once
#include <cstdint>
#include <vector>
#include "hal.h"
#include "board_map.h"

namespace checkers {

enum { EMPTY=0, RED_MAN=1, RED_KING=2, BLK_MAN=3, BLK_KING=4 };
enum { RED=0, BLK=1 };            // RED = bottom (rows 5-7), moves up
enum Result { ONGOING=0, RED_WIN, BLK_WIN };

inline bool isRed(int p){ return p==RED_MAN||p==RED_KING; }
inline bool isBlk(int p){ return p==BLK_MAN||p==BLK_KING; }
inline bool isKing(int p){ return p==RED_KING||p==BLK_KING; }
inline bool sidePiece(int p,int s){ return s==RED? isRed(p):isBlk(p); }

struct Move { int from, to; bool king; std::vector<int> cap; };

class Board {
public:
    int sq[64];           // index r*8+c, r=0 top
    int side;
    void setStart();
    void genMoves(int s, std::vector<Move>& out) const;
    void apply(const Move& m);          // also flips side
    Result result() const;              // terminal check for side to move
    bool  sideToMoveHasMove() const;
private:
    void jumpsFrom(const int bd[64], int from, int piece, int s,
                   std::vector<int>& cap, int origFrom, std::vector<Move>& out) const;
};

// --- simple AI (negamax) ---
int  evaluate(const Board& b);
bool pickMove(const Board& b, int level, uint32_t& rng, Move& out);

// --- 2-player / vs-AI controller (select square, confirm on clock) ---
class Controller {
public:
    Board board;
    Result result=ONGOING;
    bool vsAI=false; int aiSide=BLK; int aiLevel=4; uint32_t rng=0xCEC2u;
    int selFrom=-1; bool staged=false; Move stagedMove;

    void newGame(bool vsAI_, int aiSide_, int aiLevel_, uint32_t seed);
    void onCell(int row, int col);
    void onClock(int player);
    void update();                      // AI plays on its turn
    void render(hal::ILeds& leds) const;
    bool over() const { return result!=ONGOING; }
private:
    bool findMove(int from,int to, Move& out) const;
    void refresh();
};

} // namespace checkers
