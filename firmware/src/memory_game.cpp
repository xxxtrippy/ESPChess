#include "memory_game.h"

namespace memgame {

static uint32_t xr(uint32_t& s){ s^=s<<13; s^=s>>17; s^=s<<5; return s; }

void Game::addStep(){ if(len<MAXLEN) seq[len++]=(uint8_t)(xr(rng)%64); }

void Game::startShow(long now){
    phase=PH_SHOW; showIdx=0; showOn=true; showT=now; inputPos=0;
}

void Game::reset(long now, uint32_t seed){
    rng = seed? seed : 0x5EED01u;
    len=0; level=1; over=false; feedback=0; fbSquare=-1;   // hiscore persists
    addStep();                 // level 1 = one square
    startShow(now);
}

void Game::onSquare(int sq, long now){
    if(over){ return; }
    if(phase!=PH_INPUT) return;             // ignore taps during playback
    feedback = (sq==seq[inputPos])?1:2; fbSquare=sq; fbT=now;
    if(sq==seq[inputPos]){
        inputPos++;
        if(inputPos>=len){                // completed this level
            level=len; if(level>hiscore) hiscore=level;
            addStep();                     // grow for next level
            // brief pause then replay
            phase=PH_SHOW; showIdx=0; showOn=false; showT=now; inputPos=0;
        }
    } else {
        phase=PH_FAIL; over=true;           // wrong -> run ends
    }
}

void Game::update(long now){
    if(feedback && now-fbT>=fbMs) feedback=0;
    if(phase!=PH_SHOW) return;
    long dur = showOn? onMs : offMs;
    if(now-showT < dur) return;
    showT=now;
    if(showOn){ showOn=false; showIdx++; }      // finished lighting this one -> gap
    else {
        if(showIdx>=len){ phase=PH_INPUT; inputPos=0; }   // playback done -> player's turn
        else showOn=true;                               // light next
    }
}

void Game::render(hal::ILeds& leds) const {
    leds.clear();
    if(phase==PH_SHOW && showOn && showIdx<len){
        int sq=seq[showIdx]; int r=sq/8, c=sq%8;
        leds.set(hw::pixel(r+1,c+1), {0,200,255});       // cyan playback
    }
    if(phase==PH_INPUT){
        // faint board so the player sees the pads
        for(int r=0;r<8;r++)for(int c=0;c<8;c++)
            leds.set(hw::pixel(r+1,c+1), {4,4,8});
    }
    if(feedback && fbSquare>=0){
        int r=fbSquare/8, c=fbSquare%8;
        leds.set(hw::pixel(r+1,c+1), feedback==1? hw::RGB{0,220,0}:hw::RGB{220,0,0});
    }
    if(over){                                            // flash whole board red
        for(int r=0;r<8;r++)for(int c=0;c<8;c++)
            leds.set(hw::pixel(r+1,c+1), {60,0,0});
    }
    // current level bar on the left S-segments (S1..S7)
    int lb=level; if(lb>7)lb=7;
    for(int i=1;i<=7;i++) leds.set(hw::pixel(i,0), i<=lb? hw::RGB{0,40,60}:hw::RGB{0,0,0});
    // HIGH SCORE bar on the top E-segments (E1..E7), gold; brightens every 7
    int hb = hiscore>7?7:hiscore; int v=35+(hiscore/7)*25; if(v>120)v=120;
    hw::RGB g{(uint8_t)v,(uint8_t)(v*3/4),0};
    for(int i=1;i<=7;i++) leds.set(hw::pixel(0,i), i<=hb? g : hw::RGB{0,0,0});
    leds.set(hw::pixel(0,0), {60,30,0});                 // M = restart hint
    leds.show();
}

} // namespace memgame
