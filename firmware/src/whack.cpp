#include "whack.h"

namespace whack {

static uint32_t xr(uint32_t& s){ s^=s<<13; s^=s>>17; s^=s<<5; return s; }

void Game::spawn(long now){
    int prev=mole; do { mole=(int)(xr(rng)%64); } while(mole==prev);
    moleStart=now; window=windowFor(level);
}

void Game::reset(long now, uint32_t seed){
    rng = seed? seed : 0x3A9E22u;
    score=0; level=1; hits=0; over=false; flash=0; flashSq=-1; mole=-1;
    spawn(now);
}

void Game::onSquare(int sq, long now){
    if(over) return;
    if(sq==mole){
        score++; hits++; flash=1; flashSq=sq; flashT=now;
        if(score>hiscore) hiscore=score;        // session best
        if(hits % hitsPerLevel == 0) level++;   // speed up
        spawn(now);
    }
    // wrong taps are ignored (pure speed test: only a timeout fails)
}

void Game::update(long now){
    if(over) return;
    if(flash && now-flashT>=120) flash=0;
    if(now - moleStart >= window) over=true;      // missed the mole -> game over
}

void Game::render(hal::ILeds& leds) const {
    leds.clear();
    if(!over && mole>=0){
        int r=mole/8, c=mole%8;
        leds.set(hw::pixel(r+1,c+1), {255,150,0});   // bright amber mole
    }
    if(flash && flashSq>=0){
        int r=flashSq/8, c=flashSq%8;
        leds.set(hw::pixel(r+1,c+1), {0,220,0});
    }
    if(over){
        for(int r=0;r<8;r++)for(int c=0;c<8;c++)
            leds.set(hw::pixel(r+1,c+1), {60,0,0});
    }
    // current level bar on the left S-segments (S1..S7)
    int lb=level; if(lb>7)lb=7;
    for(int i=1;i<=7;i++) leds.set(hw::pixel(i,0), i<=lb? hw::RGB{60,40,0}:hw::RGB{0,0,0});
    // session HIGH SCORE bar on the top E-segments (E1..E7); ~3 pts per segment,
    // brightening each full lap of the bar (resets on power cycle)
    int seg=(hiscore+2)/3; int laps=seg/7; int hb=seg-laps*7; if(hb==0&&seg>0)hb=7;
    int v=40+laps*25; if(v>130)v=130; hw::RGB g{(uint8_t)v,(uint8_t)(v*2/3),0};
    for(int i=1;i<=7;i++) leds.set(hw::pixel(0,i), i<=hb? g : hw::RGB{0,0,0});
    leds.set(hw::pixel(0,0), {60,30,0});    // M restart
    leds.show();
}

} // namespace whack
