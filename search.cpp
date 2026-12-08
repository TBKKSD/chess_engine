#include <cstring>
#include <cmath>
#include "search.h"
#include <chrono>
using Clock = std::chrono::steady_clock;

static Clock::time_point searchStart;
static int      searchTimeLimit; // ms
static bool     stopSearch;
uint64_t nodeCount;
static Move killers[MAX_PLY][2] ;
static int historyTable[12][64] ; // [piece][to] 
static int lmrTable[64][256] ; // [depth][moveIndex]

static inline bool timeUp() {
    if (searchTimeLimit <= 0) return false;
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                  Clock::now() - searchStart).count();
    return ms >= searchTimeLimit;
}

static void initLMR() {
    for (int d=1; d<64; d++) {
        for (int m = 1;m < 256; m++) {
            lmrTable[d][m] = (int)(0.75 + std::log(d) * std::log(m) / 2.25);
        }
    }
}

static bool seenBefore(U64 key, U64 *seen, int seenCount) {
    for (int i = 0; i < seenCount; i++) {
        if (seen[i] == key) return true;
    }
    return false;
}

static bool inGameHistory(U64 key) {
    for (int i = historyCount - 1; i >= 0; i--) {
        if (history[i] == key) return true;
    }
    return false;
}

static std::string scoreToUci(int score) {
    if (score > MATE_SCORE - 1000) return "mate " + std::to_string((MATE_SCORE - score + 1) / 2);
    if (score < -MATE_SCORE + 1000) return "mate " + std::to_string(-(MATE_SCORE + score) / 2);
    return "cp " + std::to_string(score);
}

static std::string getPV(Position pos, int maxLen) {
    std::string pv;
    U64 seen[64];
    int seenCount = 0;

    for (int i = 0;i < maxLen; i++) {
        TTEntry entry;
        if (!ttProbe(pos.key, entry) || entry.bestMove == 0) break;
        MoveList list;
        genLegalMoves(pos, list);
        bool legal = false;
        for (int j = 0;j < list.count; j++) {
            if (list.moves[j] == entry.bestMove) {
                legal = true;
                break;
            }
        }
        if (!legal) break;
        pv += moveToString(entry.bestMove) + " ";
        seen[seenCount++] = pos.key;
        Undo undo;
        doMove(pos, entry.bestMove, undo);

        if (pos.halfmoveClock >= 100) break; // draw by 50-move rule
        if (seenBefore(pos.key, seen, seenCount)) break; // seen in pv
        if (inGameHistory(pos.key)) break; // seen in game history
    }
    return pv;
}

static bool hasNonPawnMaterial(const Position &pos) {
    int base = pos.whiteToMove ? WN : BN;
    return pos.pieces[base] | pos.pieces[base + 1] | pos.pieces[base + 2] | pos.pieces[base + 3] ; 
}

static int rootSearch(Position &pos, int depth, int alpha, int beta, Move prevBest, Move &best) {
    MoveList list;
    genLegalMoves(pos, list);
    orderMoves(pos, list, prevBest, 0);

    bool check = inCheck(pos);
    bool pvNode = (beta - alpha > 1);

    for (int i=0;i<list.count;i++) {
        Undo undo;
        history[historyCount++] = pos.key;
        doMove(pos, list.moves[i],undo);
        int score ;
        if (i == 0) score = -search(pos, depth - 1, -beta, -alpha, 1);
        else {
            int R = 0;
            if (depth >= 3 && !check && i >= 3 && isQuietMove(list.moves[i]) && !inCheck(pos)) {
                R = lmrTable[std::min(depth, 63)][std::min(i, 255)];
                if (pvNode) R--; 
                R = std::max(0, std::min(R, depth - 2));
            }

            score = -search(pos, depth - 1 - R, -alpha - 1, -alpha, 1);
            if( R > 0 && score > alpha) {
                score = -search(pos, depth -1, -alpha - 1, -alpha, 1);
            }
            if (score > alpha && score < beta)
                score = -search(pos, depth - 1, -beta, -alpha, 1);
        }
        undoMove(pos,list.moves[i],undo);
        historyCount--;

        if (stopSearch) return 0;
        if (score > alpha) {
            alpha = score;
            best = list.moves[i];
            if (alpha >= beta) return beta;
        }
    }
    return alpha;
}

U64 history[1024]; int historyCount = 0;

int toTT(int score, int ply) {
    return score > MATE_SCORE - 1000 ? score + ply : score < -MATE_SCORE + 1000 ? score - ply : score;
}

int search(Position &pos, int  depth, int alpha, int beta, int ply, bool allowNullMove) {
    if (stopSearch) return 0;
    if ((++nodeCount & 2047) == 0 && timeUp()) { stopSearch = true; return 0; }

    if (ply > 0 && (pos.halfmoveClock >= 100 || isRepetition(pos))) return 0; // draw by 50-move rule or repetition
    if (ply >= MAX_PLY) return evaluate(pos); // reached maximum ply

    bool check = inCheck(pos);
    if(check) depth++; // extend search depth if in check

    int alphaOrig = alpha;
    Move ttMove = 0;
    TTEntry entry;
    if (ttProbe(pos.key, entry)) {
        ttMove = entry.bestMove;
        if (entry.depth >= depth) {
            int score = entry.score;
            if (score > MATE_SCORE - 1000) score -= ply; // Adjust score for mate distance
            if (score < -MATE_SCORE + 1000) score += ply; // Adjust score for mate distance
            if (entry.flag == TT_EXACT) return score;
            else if (entry.flag == TT_LOWER && score >= beta) return score;
            else if (entry.flag == TT_UPPER && score <= alpha) return score;

        }
    }
    if (depth == 0) return quiescence(pos, alpha, beta);

    bool pvNode = (beta - alpha > 1);

    if(allowNullMove && !check && depth >= 3 && !pvNode && ply > 0 && hasNonPawnMaterial(pos))  {
        int R = depth > 6 ? 3 : 2;
        Undo undo;
        history[historyCount++] = pos.key;
        doNullMove(pos, undo);
        int score = -search(pos, std::max(0, depth - 1 - R), -beta, -beta + 1, ply + 1, false);
        undoNullMove(pos, undo);
        historyCount--;

        if (stopSearch) return 0;
        if (score >= beta) {
            if (score >=  MATE_SCORE - 1000) score = beta; 
            return beta;
        }
    }

    MoveList list;
    genLegalMoves(pos, list);
    if (list.count == 0)
        return check ? -MATE_SCORE + ply : 0;

    orderMoves(pos, list, ttMove, ply);

    Move bestMove = 0;
    for (int i = 0; i < list.count; i++) {
        Undo undo;
        history[historyCount++] = pos.key;
        doMove(pos, list.moves[i],undo);
        int score ;
        if (i == 0) score = -search(pos, depth - 1, -beta, -alpha, ply + 1);
        else {
            int R = 0;
            if (depth >= 3 && !check && i >= 3 && isQuietMove(list.moves[i]) && !inCheck(pos)) {
                R = lmrTable[std::min(depth, 63)][std::min(i, 255)];
                if (pvNode) R--; 
                R = std::max(0, std::min(R, depth - 2));
            }

            score = -search(pos, depth - 1 - R, -alpha - 1, -alpha, ply + 1);
            if( R > 0 && score > alpha) {
                score = -search(pos, depth -1, -alpha - 1, -alpha, ply +1);
            }
            if (score > alpha && score < beta)
                score = -search(pos, depth - 1, -beta, -alpha, ply + 1);
        }
        undoMove(pos,list.moves[i],undo);
        historyCount--;

        if (stopSearch) return 0;
        if (score >= beta)  {
            Move m = list.moves[i];
            if (isQuietMove(m)) {
                if(killers[ply][0] != m){
                    killers[ply][1] = killers[ply][0];
                    killers[ply][0] = m;
                }
                int piece = pieceAt(pos, fromMove(m));
                historyTable[piece][toMove(m)] += depth * depth;
                if ( historyTable[piece][toMove(m)] > 700000)
                    for (auto &row : historyTable) for (int &v : row) v/= 2;
            }
            ttStore(pos.key, depth, toTT(score, ply), TT_LOWER, list.moves[i]);
            return beta;
        }
        if (score > alpha) {
            alpha = score;
            bestMove = list.moves[i];
        }
    }
    ttStore(pos.key, depth, toTT(alpha, ply), alpha > alphaOrig ? TT_EXACT : TT_UPPER, bestMove);
    return alpha;
}

int quiescence(Position &pos, int alpha, int beta) {
    ++nodeCount;
    if (stopSearch) return 0;
    int standPat = evaluate(pos);        // "ถ้าไม่ทำอะไรเลยได้เท่านี้"
    if (standPat >= beta) return beta;
    if (standPat > alpha) alpha = standPat;

    MoveList list ;
    genPawnMoves(pos, list);
    genKnightMoves(pos, list);
    genSlidingMoves(pos, list);
    genKingMoves(pos, list);
    
    MoveList CaptureList ;
    for (int i = 0; i < list.count; ++i) {
        if (!(flagsMove(list.moves[i]) & CAPTURE)) continue;
        CaptureList.add(list.moves[i]);
    }
    orderMoves(pos, CaptureList);

    for (int i = 0; i < CaptureList.count; ++i) {
        Move m = CaptureList.moves[i];
        bool white = pos.whiteToMove;
        Undo undo;
        doMove(pos,m,undo);
        if (isSquareAttacked(pos, lsb(pos.pieces[white ? WK : BK]), !white)) {
            undoMove(pos,m,undo);
            continue; // illegal move, king is in check
        }
        int score = -quiescence(pos, -beta, -alpha);
        undoMove(pos,m,undo);
        if (score >= beta) return beta;
        if (score > alpha) alpha = score;
    }
    return alpha;
}

void orderMoves(const Position &pos, MoveList &list, Move ttMove, int ply) {
    int scores[256];
    for (int i = 0; i < list.count; ++i) {
        Move m = list.moves[i];
        int victim = pieceAt(pos, toMove(m));
        int attacker = pieceAt(pos, fromMove(m));
        scores[i] = (victim != NO_PIECE)
            ? MVV_LVA[victim % 6][attacker % 6] + 1000000
            : 0;
        if (flagsMove(m) == EP_CAPTURE)
            scores[i] = MVV_LVA[0][0] + 1000000;
        if (flagsMove(m) >= PROMO_N) scores[i] = 1000000 + MVV_LVA[(flagsMove(m) & 3) + 1][attacker % 6];
        if (m == ttMove) scores[i] += 10000000; // TT move gets highest priority
        if (isQuietMove(m) && ply >= 0) {
            if (killers[ply][0] == m) scores[i] += 900000;
            else if (killers[ply][1] == m) scores[i] += 800000;
            else {
                int piece = pieceAt(pos, fromMove(m));
                scores[i] += historyTable[piece][toMove(m)];
            }
        }
    }
    // insertion sort
    for (int i = 1; i < list.count; ++i) {
        Move m = list.moves[i]; int s = scores[i], j = i - 1;
        while (j >= 0 && scores[j] < s) {
            list.moves[j+1] = list.moves[j]; scores[j+1] = scores[j]; j--;
        }
        list.moves[j+1] = m; scores[j+1] = s;
    }
}

Move searchPosition(Position &pos, int maxDepth, int timeLimitMs) {
    searchStart = Clock::now() ;
    stopSearch = false ;
    nodeCount = 0 ;
    std::memset(killers, 0, sizeof(killers));
    std::memset(historyTable, 0, sizeof(historyTable));
    searchTimeLimit = timeLimitMs;
    static bool lmrInit = false;
    if (!lmrInit) {
        initLMR();
        lmrInit = true;
    }

    Move bestMove = 0;
    int prevScore = 0;
    for (int depth = 1; depth <= maxDepth; ++depth) {
        MoveList rootMoves;
        genLegalMoves(pos, rootMoves);
        if (rootMoves.count == 0) break; // no legal moves, game over

        int delta = 25;
        int alpha = -INF, beta = INF;
        if (depth >= 4) {
            alpha = std::max(-INF, prevScore - delta);
            beta = std::min(INF, prevScore + delta);
        }

        int score;
        Move iterBest = 0;
        while (true) {
            Move found = 0;
            score = rootSearch(pos, depth, alpha, beta, iterBest ? iterBest : bestMove, found);
            if (stopSearch) break;
            if (found) iterBest = found;

            if (score <= alpha) alpha = std::max(-INF, alpha - delta);
            else if (score >= beta) beta = std::min(INF, beta + delta);
            else break; // score is within [alpha, beta], no need to search again
            delta *= 2; // increase delta for next iteration
        }
        
        if (stopSearch) break;

        prevScore = score;
        if (iterBest) bestMove = iterBest;
        ttStore(pos.key, depth, score, TT_EXACT, bestMove);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                      Clock::now() - searchStart).count();
        std::cout << "info depth " << depth
                    << " score " << scoreToUci(score)
                    << " nodes " << nodeCount
                    << " nps " << (ms > 0? nodeCount * 1000 / ms : nodeCount)
                    << " time " << ms
                    << " pv " << getPV(pos, 20)
                    << std::endl;
    }
    return bestMove;
}

bool isRepetition(const Position &pos) {
    int stop = historyCount - pos.halfmoveClock;
    if (stop < 0) stop = 0;
    for (int i = historyCount - 2; i >= stop; i -= 2) {
        if (history[i] == pos.key) return true;
    }
    return false;
}