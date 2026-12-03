#pragma once

#include "position.h"
#include "type.h"
#include "movegen.h"
#include "eval.h"
#include "tt.h"
#include "perft.h"
#include <iostream>


constexpr int MATE_SCORE = 30000;
constexpr int INF        = 31000;
constexpr int MAX_PLY     = 128;

static inline bool isQuietMove(Move m) {
    int f = flagsMove(m);
    return !(f & CAPTURE) && f < PROMO_N;
}

constexpr int MVV_LVA[6][6] = {
    {105,104,103,102,101,100},
    {205,204,203,202,201,200},
    {305,304,303,302,301,300},
    {405,404,403,402,401,400},
    {505,504,503,502,501,500},
    {0,0,0,0,0,0}
};

extern uint64_t nodeCount;
extern U64 history[1024];
extern int historyCount ;
bool isRepetition(const Position &pos);

int  search(Position &pos, int depth, int alpha, int beta, int ply, bool allowNullMove = true);
int  quiescence(Position &pos, int alpha, int beta);
void orderMoves(const Position &pos, MoveList &list, Move ttMove = 0, int ply = -1);
Move searchPosition(Position &pos, int maxDepth, int timeLimitMs = 0);
