#include "tetris.h"

namespace tetris {

// Rotation states. Each entry: list of up to 4 (dr,dc) cells.
// Small-board set only: O (2x2 square, 4 cells) + trominoes (3 cells).
static const int8_t O_dr[1][4]  = {{0,0,1,1}};
static const int8_t O_dc[1][4]  = {{0,1,0,1}};
static const int8_t I_dr[2][4]  = {{0,0,0,0},{0,1,2,0}};
static const int8_t I_dc[2][4]  = {{0,1,2,0},{0,0,0,0}};
static const int8_t L_dr[4][4]  = {{0,0,1,0},{0,0,1,0},{0,1,1,0},{0,1,1,0}};
static const int8_t L_dc[4][4]  = {{0,1,0,0},{0,1,1,0},{0,0,1,0},{0,1,0,0}};
static const int NSTATES[PC_COUNT]={1,2,4};
static const int NCELLS [PC_COUNT]={4,3,3};

int Game::shape(int type,int rot,int8_t dr[4],int8_t dc[4]){
    int n=NCELLS[type]; rot%=NSTATES[type];
    const int8_t *sr,*sc;
    if(type==PC_O){ sr=O_dr[rot]; sc=O_dc[rot]; }
    else if(type==PC_I3){ sr=I_dr[rot]; sc=I_dc[rot]; }
    else { sr=L_dr[rot]; sc=L_dc[rot]; }
    for(int i=0;i<n;i++){ dr[i]=sr[i]; dc[i]=sc[i]; }
    return n;
}

static uint32_t xr(uint32_t& s){ s^=s<<13; s^=s>>17; s^=s<<5; return s; }

bool Game::hit(int t,int rt,int ox,int oy) const {
    int8_t dr[4],dc[4]; int n=shape(t,rt,dr,dc);
    for(int i=0;i<n;i++){
        int r=oy+dr[i], c=ox+dc[i];
        if(c<0||c>=W||r<0||r>=H) return true;
        if(field[r][c]) return true;
    }
    return false;
}

bool Game::cell(int r,int c,uint8_t& colId) const {
    if(field[r][c]){ colId=field[r][c]; return true; }
    if(over) return false;
    int8_t dr[4],dc[4]; int n=shape(type,rot,dr,dc);
    for(int i=0;i<n;i++) if(py+dr[i]==r && px+dc[i]==c){ colId=(uint8_t)(type+1); return true; }
    return false;
}

void Game::spawn(long now){
    type = (int)(xr(rng)%PC_COUNT);
    rot  = 0;
    px   = W/2-1;      // 3
    py   = 0;
    lastDrop = now;
    if(hit(type,rot,px,py)) over=true;
}

void Game::reset(long now, uint32_t seed){
    for(int r=0;r<H;r++)for(int c=0;c<W;c++) field[r][c]=0;
    rng = seed? seed : 0x7E7213u;
    over=false; paused=false; started=true;
    score=0; lines=0; level=0; dropMs=700;
    spawn(now);
}

int Game::clearFullRows(){
    int cleared=0;
    for(int r=H-1;r>=0;){
        bool full=true; for(int c=0;c<W;c++) if(!field[r][c]){ full=false; break; }
        if(full){
            for(int rr=r;rr>0;rr--) for(int c=0;c<W;c++) field[rr][c]=field[rr-1][c];
            for(int c=0;c<W;c++) field[0][c]=0;
            cleared++;              // recheck same row index (rows shifted down)
        } else r--;
    }
    return cleared;
}

void Game::lockPiece(long now){
    int8_t dr[4],dc[4]; int n=shape(type,rot,dr,dc);
    for(int i=0;i<n;i++){ int r=py+dr[i], c=px+dc[i];
        if(r>=0&&r<H&&c>=0&&c<W) field[r][c]=(uint8_t)(type+1); }
    int c=clearFullRows();
    if(c){ static const int pts[5]={0,100,300,600,1000};
        score+=pts[c]; lines+=c; level=lines/8;
        dropMs = 700 - level*60; if(dropMs<120) dropMs=120; }
    spawn(now);
}

void Game::input(Input in, long now){
    if(in==IN_RESTART){ reset(now, rng^(uint32_t)now^0x9E3779B9u); return; }
    if(over) return;
    if(in==IN_PAUSE){ paused=!paused; return; }
    if(paused) return;
    switch(in){
        case IN_LEFT:   if(!hit(type,rot,px-1,py)) px--; break;
        case IN_RIGHT:  if(!hit(type,rot,px+1,py)) px++; break;
        case IN_ROTATE:{ int nr=(rot+1)%NSTATES[type];
            if(!hit(type,nr,px,py)) rot=nr;
            else if(!hit(type,nr,px-1,py)){ rot=nr; px--; }
            else if(!hit(type,nr,px+1,py)){ rot=nr; px++; } } break;
        case IN_SOFT:   if(!hit(type,rot,px,py+1)){ py++; lastDrop=now; } else lockPiece(now); break;
        case IN_HARD:   while(!hit(type,rot,px,py+1)) py++; lockPiece(now); break;
        default: break;
    }
}

void Game::update(long now){
    if(over||paused||!started) return;
    if(now-lastDrop >= dropMs){
        if(!hit(type,rot,px,py+1)) py++;
        else lockPiece(now);
        lastDrop=now;
    }
}

void Game::render(hal::ILeds& leds) const {
    static const hw::RGB COL[4]={{0,0,0},{255,255,0},{0,255,255},{255,140,0}};
    leds.clear();
    for(int r=0;r<H;r++) for(int c=0;c<W;c++){
        uint8_t id; if(cell(r,c,id)){
            hw::RGB rgb = over ? hw::RGB{70,0,0} : COL[id];
            if(paused) rgb = hw::scale(rgb,1,4);
            leds.set(hw::pixel(r+1,c+1), rgb);   // field maps to chess squares 1..8
        }
    }
    // outer-ring control hints (dim) so the player can see the buttons
    leds.set(hw::pixel(0,1),{30,30,40});   // LEFT
    leds.set(hw::pixel(0,2),{40,30,0});    // ROTATE
    leds.set(hw::pixel(0,3),{30,30,40});   // RIGHT
    leds.set(hw::pixel(0,5),{0,30,30});    // SOFT
    leds.set(hw::pixel(0,6),{0,40,0});     // HARD
    leds.set(hw::pixel(8,0),{0,30,30});    // WCLK = soft
    leds.set(hw::pixel(0,8),{40,30,0});    // BCLK = rotate
    // level bar on the left S-segments (S1..S7)
    int lb=level; if(lb>7)lb=7;
    for(int i=1;i<=7;i++) leds.set(hw::pixel(i,0), i<=lb? hw::RGB{50,0,60}:hw::RGB{0,0,0});
    leds.show();
}

} // namespace tetris
