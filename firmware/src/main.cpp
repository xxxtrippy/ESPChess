// ESP32-S3 entry point. Wires the tested game core to the hardware HAL and adds
// a serial menu that selects the 24 configurations (8 game types x 3 opponents).
// The chess/game logic here is the SAME code proven by test/tests.cpp.
#include <Arduino.h>
#include "config.h"
#include "hal_hw.h"
#include "menu.h"
#include "tetris.h"
#include "board_map.h"

using namespace game;

static Session sess;
static tetris::Game tg;                               // Tetris game (GT_TETRIS)
static uint32_t lastScan=0, lastRender=0;
static bool calibrate=false; static int calStep=0;   // LED calibration walk
static inline bool tetrisMode(){ return sess.gameType==GT_TETRIS; }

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
            case 'n': if(tetrisMode()){ tg.reset(millis(), millis()^0xA17E51u);
                          Serial.println("TETRIS START"); }
                      else { sess.start(millis()); announce();
                          Serial.printf("GAME START (%s)\n", sess.ctrl.board.toFEN().c_str()); }
                      break;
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
        int r,c;
        while(halhw::getMatrix().nextPress(r,c)){
            if(tetrisMode()) tg.input(tetrisControl(r,c), now);
            else             routePress(r,c);
        }
    }

    if(tetrisMode()){
        tg.update(now);
    } else {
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
        if(calibrate){                       // light one physical LED at a time
            auto& leds=halhw::getLeds();
            leds.clear(); leds.set(calStep,{0,255,0}); leds.show();
        } else if(tetrisMode()){
            tg.render(halhw::getLeds());
        } else {
            sess.ctrl.render(halhw::getLeds());
        }
    }
}
