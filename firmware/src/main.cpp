// ESP32-S3 entry point. Wires the tested game core to the hardware HAL and adds
// a serial menu that selects the 24 configurations (8 game types x 3 opponents).
// The chess/game logic here is the SAME code proven by test/tests.cpp.
#include <Arduino.h>
#include "config.h"
#include "hal_hw.h"
#include "menu.h"
#include "tetris.h"
#include "memory_game.h"
#include "whack.h"
#include "checkers.h"
#include "fxgrid.h"
#include "board_map.h"

using namespace game;

static Session sess;
static tetris::Game  tg;        // GT_TETRIS
static memgame::Game mg;        // GT_MEMORY
static whack::Game   wg;        // GT_WHACK
static checkers::Controller cc; // GT_CHECKERS
static fxgrid::Grid fx;         // GT_FX  (interactive LED matrix)
static uint32_t lastScan=0, lastRender=0;
static bool calibrate=false; static int calStep=0;   // LED calibration walk

static inline bool tetrisMode()   { return sess.gameType==GT_TETRIS; }
static inline bool memoryMode()   { return sess.gameType==GT_MEMORY; }
static inline bool whackMode()    { return sess.gameType==GT_WHACK; }
static inline bool checkersMode() { return sess.gameType==GT_CHECKERS; }
static inline bool fxMode()       { return sess.gameType==GT_FX; }
static inline bool chessMode()    { return isChess(sess.gameType); }
// inner 8x8 square (0..63) for a physical press, or -1
static inline int innerSquare(int r,int c){
    return (r>=1&&r<=8&&c>=1&&c<=8) ? (r-1)*8+(c-1) : -1;
}

// Map an outer-ring button to a Tetris control.
//   E1=Left  E2=Rotate  E3=Right  E5=Soft  E6=Hard
//   White CLK=Soft  Black CLK=Rotate   M=Pause (Restart when over)
static tetris::Input tetrisControl(int r,int c){
    using namespace tetris;
    int seg; hw::Control ctl=hw::controlAt(r,c,seg);
    if(ctl==hw::CTRL_WCLK) return IN_SOFT;
    if(ctl==hw::CTRL_BCLK) return IN_ROTATE;
    if(ctl==hw::CTRL_M)    return tg.over? IN_RESTART : IN_PAUSE;
    if(ctl==hw::CTRL_E){
        switch(seg){ case 1:return IN_LEFT; case 2:return IN_ROTATE; case 3:return IN_RIGHT;
                     case 5:return IN_SOFT; case 6:return IN_HARD; case 7:return IN_RESTART; }
    }
    return IN_NONE;   // inner board presses do nothing in Tetris
}

static void announce(){
    Serial.printf("Selected: %s | %s | %s\n",
        gameTypeName(sess.gameType), oppName(sess.opp),
        sess.opp==OPP_AI ? (std::string("L")+std::to_string(sess.aiLevel)).c_str()
        : sess.opp==OPP_CHAMPIONSHIP ? "ladder@L1" : "-");
}

// Route a physical (row,col) press to the right handler.
static void routePress(int r,int c){
    long now=millis();
    int seg; hw::Control ctl=hw::controlAt(r,c,seg);
    if(ctl==hw::CTRL_WCLK)      sess.ctrl.onClock(chess::WHITE, now);
    else if(ctl==hw::CTRL_BCLK) sess.ctrl.onClock(chess::BLACK, now);
    else                        sess.ctrl.onCell(r,c,now);   // handles M-reset + squares
}

// Serial menu: g=game type, o=opponent, l=AI level, c=colour, n=start, p=fen.
static void handleSerial(){
    while(Serial.available()){
        switch(Serial.read()){
            case 'g': sess.menuNextType(); announce(); break;
            case 'o': sess.menuNextOpp();  announce(); break;
            case 'l': sess.menuLevelUp();  announce(); break;
            case 'c': sess.humanColor^=1;
                      Serial.printf("human plays %s\n", sess.humanColor==chess::WHITE?"white":"black"); break;
            case 'n': {
                      long t=millis(); uint32_t sd=(uint32_t)t^0xA17E51u;
                      if(tetrisMode()){ tg.reset(t,sd); Serial.println("TETRIS START"); }
                      else if(memoryMode()){ mg.reset(t,sd); Serial.println("MEMORY START"); }
                      else if(whackMode()){ wg.reset(t,sd); Serial.println("WHACK START"); }
                      else if(checkersMode()){ cc.newGame(sess.opp!=OPP_HUMAN, checkers::BLK, sess.aiLevel, sd);
                          Serial.printf("CHECKERS START (%s)\n", sess.opp==OPP_HUMAN?"2P":"vs AI"); }
                      else if(fxMode()){ fx.reset(t,sd); Serial.println("LED FX START"); }
                      else { sess.start(t); announce();
                          Serial.printf("GAME START (%s)\n", sess.ctrl.board.toFEN().c_str()); }
                      } break;
            case 'p': Serial.println(sess.ctrl.board.toFEN().c_str()); break;
            case 'x': calibrate=!calibrate;      // LED calibration: walk the strip
                      Serial.printf("calibration %s (strip has %d LEDs)\n",
                                    calibrate?"ON":"OFF", hw::NPIX); break;
            case '.': if(calibrate){ calStep=(calStep+1)%hw::NPIX;
                      Serial.printf("lighting physical LED %d\n",calStep);} break;
            case ',': if(calibrate){ calStep=(calStep+hw::NPIX-1)%hw::NPIX;
                      Serial.printf("lighting physical LED %d\n",calStep);} break;
            default: break;
        }
    }
}

void setup(){
    Serial.begin(115200);
    halhw::begin();
    sess.gameType=GT_STANDARD; sess.opp=OPP_HUMAN; sess.aiLevel=DEFAULT_AI_LEVEL;
    sess.start(millis());
    Serial.println("Chessboard ready. Menu: g=game o=opponent l=level c=colour n=start p=fen");
    announce();
}

void loop(){
    uint32_t now=millis();
    handleSerial();

    if(now-lastScan >= SCAN_INTERVAL_MS){
        lastScan=now;
        halhw::scan();
        int r,c; int seg;
        while(halhw::getMatrix().nextPress(r,c)){
            hw::Control ctl=hw::controlAt(r,c,seg);
            int sq=innerSquare(r,c);
            if(tetrisMode())        tg.input(tetrisControl(r,c), now);
            else if(memoryMode()){  if(ctl==hw::CTRL_M) mg.onRestart(now); else if(sq>=0) mg.onSquare(sq,now); }
            else if(whackMode()){   if(ctl==hw::CTRL_M) wg.onRestart(now); else if(sq>=0) wg.onSquare(sq,now); }
            else if(checkersMode()){
                if(ctl==hw::CTRL_M) cc.newGame(sess.opp!=OPP_HUMAN,checkers::BLK,sess.aiLevel,(uint32_t)now);
                else if(ctl==hw::CTRL_WCLK) cc.onClock(checkers::RED);
                else if(ctl==hw::CTRL_BCLK) cc.onClock(checkers::BLK);
                else cc.onCell(r,c);
            }
            else if(fxMode()){
                if(sq>=0) fx.onGrid(sq/8, sq%8, now);    // grid press
                else      fx.onControl(ctl, seg, now);    // outer-ring modifier
            }
            else routePress(r,c);
        }
    }

    if(tetrisMode())        tg.update(now);
    else if(memoryMode())   mg.update(now);
    else if(whackMode())    wg.update(now);
    else if(checkersMode()) cc.update();
    else if(fxMode())       fx.update(now);
    else {
        bool wasOver = sess.ctrl.gameOver();
        sess.ctrl.update(now);                 // clock tick + AI move on its turn
        if(!wasOver && sess.ctrl.gameOver()){
            Serial.printf("Game over: result=%d\n", sess.ctrl.result);
            if(sess.opp==OPP_CHAMPIONSHIP){
                bool more = sess.onGameEnd(now);
                if(more) Serial.printf("Championship: next match at level %d\n", sess.champ.level);
                else if(sess.champ.finished) Serial.println("Championship: LADDER COMPLETE!");
                else Serial.println("Championship: run restarted (press n for a new ladder)");
            }
        }
    }

    if(now-lastRender >= RENDER_INTERVAL_MS){
        lastRender=now;
        auto& leds=halhw::getLeds();
        if(calibrate){ leds.clear(); leds.set(calStep,{0,255,0}); leds.show(); }
        else if(tetrisMode())   tg.render(leds);
        else if(memoryMode())   mg.render(leds);
        else if(whackMode())    wg.render(leds);
        else if(checkersMode()) cc.render(leds);
        else if(fxMode())       fx.render(leds);
        else                    sess.ctrl.render(leds);
    }
}
