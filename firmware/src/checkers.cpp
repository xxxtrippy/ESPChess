#include "checkers.h"
#include <algorithm>
using namespace std;

namespace checkers {

static inline int RC(int r,int c){ return r*8+c; }
static inline bool inb(int r,int c){ return r>=0&&r<8&&c>=0&&c<8; }
static inline bool dark(int r,int c){ return ((r+c)&1)!=0; }

void Board::setStart(){
    for(int i=0;i<64;i++) sq[i]=EMPTY;
    for(int r=0;r<8;r++)for(int c=0;c<8;c++){
        if(!dark(r,c)) continue;
        if(r<=2) sq[RC(r,c)]=BLK_MAN;       // black top, moves down
        else if(r>=5) sq[RC(r,c)]=RED_MAN;  // red bottom, moves up
    }
    side=RED;
}

// directions a piece may move/capture (dr,dc)
static int dirList(int piece,int s,int dr[4],int dc[4]){
    int n=0;
    bool king=isKing(piece);
    int fwd = (s==RED)? -1 : +1;           // red up, black down
    if(king){ int R[4]={-1,-1,1,1},C[4]={-1,1,-1,1};
        for(int i=0;i<4;i++){dr[n]=R[i];dc[n]=C[i];n++;} }
    else { dr[n]=fwd; dc[n]=-1; n++; dr[n]=fwd; dc[n]=1; n++; }
    return n;
}
static int kingRow(int s){ return s==RED? 0 : 7; }
static int makeKingPiece(int s){ return s==RED? RED_KING : BLK_KING; }

void Board::jumpsFrom(const int bd[64], int from, int piece, int s,
                      vector<int>& cap, int origFrom, vector<Move>& out) const {
    int fr=from/8, fc=from%8;
    int dr[4],dc[4]; int n=dirList(piece,s,dr,dc);
    bool extended=false;
    for(int i=0;i<n;i++){
        int mr=fr+dr[i], mc=fc+dc[i], lr=fr+2*dr[i], lc=fc+2*dc[i];
        if(!inb(lr,lc)) continue;
        int mid=RC(mr,mc), land=RC(lr,lc);
        if(bd[mid]==EMPTY || sidePiece(bd[mid],s)) continue;   // need enemy at mid
        if(find(cap.begin(),cap.end(),mid)!=cap.end()) continue; // already captured
        if(bd[land]!=EMPTY) continue;
        extended=true;
        bool promo = !isKing(piece) && lr==kingRow(s);
        int np = promo? makeKingPiece(s) : piece;
        int tmp[64]; for(int k=0;k<64;k++) tmp[k]=bd[k];
        tmp[from]=EMPTY; tmp[mid]=EMPTY; tmp[land]=np;
        cap.push_back(mid);
        if(promo){                             // man crowned mid-jump -> turn ends
            Move m; m.from=origFrom; m.to=land; m.king=true; m.cap=cap; out.push_back(m);
        } else {
            size_t before=out.size();
            jumpsFrom(tmp, land, np, s, cap, origFrom, out);
            if(out.size()==before){            // no further jumps -> terminal
                Move m; m.from=origFrom; m.to=land; m.king=isKing(np); m.cap=cap; out.push_back(m);
            }
        }
        cap.pop_back();
    }
    (void)extended;
}

void Board::genMoves(int s, vector<Move>& out) const {
    out.clear();
    // captures (mandatory if any exist)
    for(int i=0;i<64;i++) if(sidePiece(sq[i],s)){
        vector<int> cap; jumpsFrom(sq, i, sq[i], s, cap, i, out);
    }
    if(!out.empty()) return;
    // simple moves
    for(int i=0;i<64;i++) if(sidePiece(sq[i],s)){
        int fr=i/8, fc=i%8; int dr[4],dc[4]; int n=dirList(sq[i],s,dr,dc);
        for(int d=0;d<n;d++){ int tr=fr+dr[d], tc=fc+dc[d];
            if(!inb(tr,tc)) continue; int to=RC(tr,tc);
            if(sq[to]!=EMPTY) continue;
            Move m; m.from=i; m.to=to; m.king = (!isKing(sq[i]) && tr==kingRow(s));
            out.push_back(m);
        }
    }
}

void Board::apply(const Move& m){
    int p=sq[m.from];
    sq[m.from]=EMPTY;
    for(int c: m.cap) sq[c]=EMPTY;
    if(m.king) p = makeKingPiece(side);
    sq[m.to]=p;
    side^=1;
}

bool Board::sideToMoveHasMove() const {
    vector<Move> mv; genMoves(side, mv); return !mv.empty();
}

Result Board::result() const {
    vector<Move> mv; genMoves(side, mv);
    if(!mv.empty()) return ONGOING;
    return side==RED? BLK_WIN : RED_WIN;   // side to move has no move -> loses
}

// -------------------- AI --------------------
int evaluate(const Board& b){
    int sc=0;
    for(int i=0;i<64;i++){ int p=b.sq[i]; if(!p) continue; int r=i/8;
        if(isRed(p)){ sc += isKing(p)?170:100 + (7-r); }
        else        { sc -= isKing(p)?170:100 + r; }
    }
    return b.side==RED? sc : -sc;     // from side-to-move perspective
}
static int negamax(Board b,int depth,int alpha,int beta){
    vector<Move> mv; b.genMoves(b.side, mv);
    if(mv.empty()) return -30000+ (6-depth);     // side to move lost
    if(depth<=0) return evaluate(b);
    int best=-32000;
    for(auto& m: mv){ Board c=b; c.apply(m);
        int s=-negamax(c,depth-1,-beta,-alpha);
        if(s>best)best=s; if(s>alpha)alpha=s; if(alpha>=beta)break; }
    return best;
}
static uint32_t xr(uint32_t& s){ s^=s<<13; s^=s>>17; s^=s<<5; return s; }
bool pickMove(const Board& b,int level,uint32_t& rng,Move& out){
    vector<Move> mv; b.genMoves(b.side, mv);
    if(mv.empty()) return false;
    // graduated strength: deeper search + fewer blunders as level rises (1..10)
    static const int D[11] ={0, 1,1,2,2,3,3,4,4,5,6};
    static const int BL[11]={0,100,60,40,25,15,8,4,0,0,0};
    int lvl=level; if(lvl<1)lvl=1; if(lvl>10)lvl=10;
    int depth=D[lvl], blunder=BL[lvl];
    if((int)(xr(rng)%100) < blunder){ out=mv[xr(rng)%mv.size()]; return true; }
    int best=-32000; vector<Move> bestM;
    for(auto& m: mv){ Board c=b; c.apply(m);
        int s=-negamax(c,depth-1,-32000,32000);
        if(s>best){best=s;bestM.clear();bestM.push_back(m);} else if(s==best)bestM.push_back(m); }
    out=bestM[xr(rng)%bestM.size()]; return true;
}

// -------------------- Controller --------------------
void Controller::newGame(bool v,int as,int al,uint32_t seed){
    board.setStart(); vsAI=v; aiSide=as; aiLevel=al; rng=seed?seed:0xCEC2u;
    selFrom=-1; staged=false; refresh();
}
void Controller::refresh(){ result=board.result(); }

bool Controller::findMove(int from,int to, Move& out) const {
    vector<Move> mv; board.genMoves(board.side, mv);
    const Move* best=nullptr;
    for(auto& m: mv) if(m.from==from && m.to==to){
        if(!best || m.cap.size()>best->cap.size()) best=&m;   // prefer bigger capture
    }
    if(best){ out=*best; return true; } return false;
}

void Controller::onCell(int row,int col){
    if(over()) return;
    if(row<1||row>8||col<1||col>8) return;
    if(vsAI && board.side==aiSide) return;            // not your turn
    int sq=(row-1)*8+(col-1);
    int pc=board.sq[sq];
    if(selFrom<0){ if(sidePiece(pc,board.side)) selFrom=sq; return; }
    if(sq==selFrom){ selFrom=-1; staged=false; return; }
    if(sidePiece(pc,board.side)){ selFrom=sq; staged=false; return; }
    Move m; if(findMove(selFrom,sq,m)){ stagedMove=m; staged=true; }
}
void Controller::onClock(int player){
    if(over()) return;
    if(player!=board.side) return;
    if(vsAI && board.side==aiSide) return;
    if(!staged) return;
    board.apply(stagedMove); selFrom=-1; staged=false; refresh();
}
void Controller::update(){
    if(over()) return;
    if(vsAI && board.side==aiSide){ Move m; if(pickMove(board,aiLevel,rng,m)){ board.apply(m); refresh(); } }
}
void Controller::render(hal::ILeds& leds) const {
    leds.clear();
    static const hw::RGB RM={200,30,30}, RK={255,140,140}, BM={40,110,255}, BK={150,190,255};
    for(int i=0;i<64;i++){ int p=board.sq[i]; if(!p) continue; int r=i/8,c=i%8;
        hw::RGB col = p==RED_MAN?RM : p==RED_KING?RK : p==BLK_MAN?BM : BK;
        leds.set(hw::pixel(r+1,c+1), col);
    }
    if(selFrom>=0){
        int r=selFrom/8,c=selFrom%8; leds.set(hw::pixel(r+1,c+1),{255,255,255});
        vector<Move> mv; board.genMoves(board.side, mv);
        for(auto& m: mv) if(m.from==selFrom){ int tr=m.to/8,tc=m.to%8;
            leds.set(hw::pixel(tr+1,tc+1), m.cap.empty()? hw::RGB{0,120,0}:hw::RGB{0,200,0}); }
    }
    if(staged){ int tr=stagedMove.to/8,tc=stagedMove.to%8; leds.set(hw::pixel(tr+1,tc+1),{0,255,0}); }
    // clock corners show whose turn
    leds.set(hw::pixel(8,0), board.side==RED? hw::RGB{0,180,0}:hw::RGB{10,10,10});
    leds.set(hw::pixel(0,8), board.side==BLK? hw::RGB{0,180,0}:hw::RGB{10,10,10});
    leds.set(hw::pixel(0,0), {60,30,0});
    leds.show();
}

} // namespace checkers
