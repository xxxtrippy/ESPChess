#include "fxgrid.h"
#include <cmath>

namespace fxgrid {

static uint32_t xr(uint32_t& s){ s^=s<<13; s^=s>>17; s^=s<<5; return s; }

// 7-colour palette (matches the left S-segment picker)
static const hw::RGB PAL[7] = {
    {255,0,0},{255,120,0},{255,255,0},{0,255,0},{0,220,220},{0,80,255},{170,0,255}
};
static const long SPEEDS[6] = {400,250,150,90,50,22};   // ms/tick (slow..fast)

static hw::RGB hueWheel(int h){
    h &= 255; int r,g,b;
    if(h<85){ r=255-h*3; g=h*3; b=0; }
    else if(h<170){ h-=85; r=0; g=255-h*3; b=h*3; }
    else { h-=170; r=h*3; g=0; b=255-h*3; }
    return { (uint8_t)r,(uint8_t)g,(uint8_t)b };
}
static hw::RGB scaleRGB(hw::RGB c,int num,int den){
    return { (uint8_t)(c.r*num/den),(uint8_t)(c.g*num/den),(uint8_t)(c.b*num/den) };
}
static hw::RGB addRGB(hw::RGB a,hw::RGB b){
    int r=a.r+b.r,g=a.g+b.g,bl=a.b+b.b;
    return { (uint8_t)(r>255?255:r),(uint8_t)(g>255?255:g),(uint8_t)(bl>255?255:bl) };
}

long Grid::tickMs() const { return SPEEDS[speedIdx]; }
hw::RGB Grid::paletteColor(int i) const { return PAL[((i%7)+7)%7]; }

hw::RGB Grid::eventColor(long now){
    (void)now;
    if(colorMode==CM_FIXED)  return PAL[colorIdx];
    if(colorMode==CM_RANDOM) return PAL[xr(rng)%7];
    hw::RGB c=hueWheel((int)hue); hue=(hue+23)&255; return c;   // CM_RAINBOW
}

void Grid::clearField(){
    for(int i=0;i<64;i++){ buf[i]={0,0,0}; life[i]=false; }
    for(int i=0;i<NRIP;i++) rip[i].on=false;
}

void Grid::reset(long now, uint32_t seed){
    rng = seed? seed : 0xF00D1u;
    effect=FX_PAINT; colorIdx=0; colorMode=CM_FIXED; speedIdx=2; brightness=180;
    decayIdx=1; bgMode=0; playing=true; frame=0; lastTick=now; hue=0;
    clearField();
}

void Grid::spawnRipple(int r,int c,hw::RGB col,long now){
    for(int i=0;i<NRIP;i++) if(!rip[i].on){ rip[i]={(int8_t)c,(int8_t)r,now,col,true}; return; }
    rip[0]={(int8_t)c,(int8_t)r,now,col,true};   // reuse oldest slot
}

void Grid::onGrid(int r,int c,long now){
    if(r<0||r>7||c<0||c>7) return;
    int i=r*8+c;
    hw::RGB col=eventColor(now);
    switch(effect){
        case FX_PAINT:
            if(buf[i].r||buf[i].g||buf[i].b) buf[i]={0,0,0};  // toggle off
            else buf[i]=col;
            break;
        case FX_RIPPLE:
        case FX_RAINBOW:
            spawnRipple(r,c,col,now); break;
        case FX_LIFE:
            life[i]=!life[i]; break;
        case FX_SPARKLE:
            for(int k=0;k<6;k++){ int rr=r+(int)(xr(rng)%3)-1, cc=c+(int)(xr(rng)%3)-1;
                if(rr>=0&&rr<8&&cc>=0&&cc<8) buf[rr*8+cc]=col; }
            break;
        default: break;
    }
}

void Grid::onControl(hw::Control ctl,int seg,long now){
    switch(ctl){
        case hw::CTRL_M:    effect=(Effect)((effect+1)%FX_COUNT); clearField(); break;
        case hw::CTRL_S:    if(seg>=1&&seg<=7){ colorIdx=seg-1; colorMode=CM_FIXED; } break;
        case hw::CTRL_E:
            switch(seg){
                case 1: colorMode=(ColorMode)((colorMode+1)%CM_COUNT); break;
                case 2: if(speedIdx>0) speedIdx--; break;        // slower
                case 3: if(speedIdx<5) speedIdx++; break;        // faster
                case 4: brightness-=32; if(brightness<16) brightness=16; break;
                case 5: brightness+=32; if(brightness>255) brightness=255; break;
                case 6: decayIdx=(decayIdx+1)%4; break;
                case 7: clearField(); break;
            } break;
        case hw::CTRL_WCLK: playing=!playing; break;             // freeze/run
        case hw::CTRL_BCLK: bgMode=(bgMode+1)%3; break;
        default: break;
    }
    (void)now;
}

void Grid::composeRipples(){
    for(int i=0;i<64;i++) buf[i]=bgColor(i/8,i%8);
    for(int k=0;k<NRIP;k++){
        if(!rip[k].on) continue;
        long age=frame-rip[k].start; if(age<0)age=0;
        float radius=age*0.55f;
        bool alive=false;
        for(int r=0;r<8;r++)for(int c=0;c<8;c++){
            float dx=c-rip[k].cx, dy=r-rip[k].cy; float d=std::sqrt(dx*dx+dy*dy);
            float ring=1.0f-std::fabs(d-radius); if(ring<=0) continue;
            float fade=1.0f-age/22.0f; if(fade<=0) continue;
            float inten=ring*fade; if(inten>1)inten=1;
            buf[r*8+c]=addRGB(buf[r*8+c], scaleRGB(rip[k].col,(int)(inten*255),255));
            alive=true;
        }
        if(radius>12.0f || age>22) rip[k].on=false; else if(alive) {}
    }
}

void Grid::renderRainbow(){
    for(int r=0;r<8;r++)for(int c=0;c<8;c++)
        buf[r*8+c]=hueWheel((int)((c+r)*16 + frame*6));
    // overlay any tap ripples as bright white rings
    for(int k=0;k<NRIP;k++){ if(!rip[k].on) continue; long age=frame-rip[k].start;
        float radius=age*0.55f;
        for(int r=0;r<8;r++)for(int c=0;c<8;c++){ float dx=c-rip[k].cx,dy=r-rip[k].cy;
            float d=std::sqrt(dx*dx+dy*dy); float ring=1.0f-std::fabs(d-radius);
            if(ring>0){ float f=1.0f-age/22.0f; if(f>0){ int v=(int)(ring*f*255);
                buf[r*8+c]=addRGB(buf[r*8+c],{(uint8_t)v,(uint8_t)v,(uint8_t)v}); } } }
        if(radius>12||age>22) rip[k].on=false; }
}

void Grid::renderSparkle(){
    int keep[4]={255,220,180,120};
    for(int i=0;i<64;i++) buf[i]=scaleRGB(buf[i],keep[decayIdx],255);  // fade
    for(int k=0;k<3;k++){ int i=xr(rng)%64; buf[i]=PAL[xr(rng)%7]; }    // new sparks
}

void Grid::stepLife(){
    bool nxt[64];
    for(int r=0;r<8;r++)for(int c=0;c<8;c++){
        int n=0;
        for(int dr=-1;dr<=1;dr++)for(int dc=-1;dc<=1;dc++){
            if(!dr&&!dc) continue;
            int rr=(r+dr+8)&7, cc=(c+dc+8)&7;   // toroidal wrap
            if(life[rr*8+cc]) n++;
        }
        bool a=life[r*8+c];
        nxt[r*8+c] = a ? (n==2||n==3) : (n==3);
    }
    for(int i=0;i<64;i++) life[i]=nxt[i];
}

hw::RGB Grid::bgColor(int r,int c) const {
    if(bgMode==1) return scaleRGB(PAL[colorIdx],25,255);
    if(bgMode==2) return scaleRGB(hueWheel((c+r)*12+(int)frame*3),40,255);
    return {0,0,0};
}

void Grid::update(long now){
    if(now-lastTick < tickMs()) return;
    lastTick=now; frame++;
    if(!playing && effect!=FX_PAINT) { /* frozen: still allow compose of static */ }
    switch(effect){
        case FX_PAINT:
            if(decayIdx>0){ int keep[4]={255,235,205,150};
                for(int i=0;i<64;i++) buf[i]=scaleRGB(buf[i],keep[decayIdx],255); }
            break;
        case FX_RIPPLE:  if(playing) composeRipples(); break;
        case FX_RAINBOW: if(playing) renderRainbow(); break;
        case FX_LIFE:    if(playing){ stepLife();
            for(int i=0;i<64;i++) buf[i]= life[i]? PAL[colorIdx] : bgColor(i/8,i%8); } break;
        case FX_SPARKLE: if(playing) renderSparkle(); break;
        default: break;
    }
}

void Grid::render(hal::ILeds& leds) const {
    leds.clear();
    for(int i=0;i<64;i++){ int r=i/8,c=i%8;
        hw::RGB o=scaleRGB(buf[i],brightness,255);
        leds.set(hw::pixel(r+1,c+1), o);
    }
    // outer-ring control hints (dim)
    leds.set(hw::pixel(0,0), {60,40,0});                  // M = effect
    for(int i=1;i<=7;i++) leds.set(hw::pixel(i,0), scaleRGB(paletteColor(i-1),60,255)); // S = palette
    static const hw::RGB EH[8]={{0,0,0},{20,20,40},{0,30,0},{0,30,0},
                                {30,20,0},{30,20,0},{20,0,30},{40,0,0}};
    for(int i=1;i<=7;i++) leds.set(hw::pixel(0,i), EH[i]);   // E = modifiers
    leds.set(hw::pixel(8,0), playing? hw::RGB{0,60,0}:hw::RGB{60,30,0});  // WCLK run/freeze
    leds.set(hw::pixel(0,8), {0,20,40});                     // BCLK = background
    leds.show();
}

} // namespace fxgrid
