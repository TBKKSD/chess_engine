#include "movegen.h"

void genKnightMoves(Position &pos, MoveList &moves) {
    int us = pos.whiteToMove ? 0 : 1;
    U64 knights = pos.pieces[us * 6 + 1]; // WN or BN

    while (knights) {
        int from = popLsb(knights);
        U64 targets = KNIGHT_ATTACKS[from] & ~pos.occupied[us];

        while (targets) {
            int to = popLsb(targets);
            bool isCapture = getBit(pos.occupied[1 - us], to);
            moves.add(makeMove(from, to, isCapture ? CAPTURE : QUIET));
        }
    }
}

void genKingMoves(Position &pos, MoveList &moves) {
    int us = pos.whiteToMove ? 0 : 1;
    U64 king = pos.pieces[us * 6 + 5]; // WK or BK

    if (king) {
        int from = popLsb(king);
        U64 targets = KING_ATTACKS[from] & ~pos.occupied[us];

        while (targets) {
            int to = popLsb(targets);
            bool isCapture = getBit(pos.occupied[1 - us], to);
            moves.add(makeMove(from, to, isCapture ? CAPTURE : QUIET));
        }
    }
}

void addPawnMoves(Position &pos, MoveList &moves, int from, int to, bool isCapture) {
    if ((pos.whiteToMove && (to / 8 == 7)) || (!pos.whiteToMove && (to / 8 == 0))) {
        // Promotion
        moves.add(makeMove(from, to, PROMO_N | (isCapture ? CAPTURE : 0)));
        moves.add(makeMove(from, to, PROMO_B | (isCapture ? CAPTURE : 0)));
        moves.add(makeMove(from, to, PROMO_R | (isCapture ? CAPTURE : 0)));
        moves.add(makeMove(from, to, PROMO_Q | (isCapture ? CAPTURE : 0)));
    } else {
        // Normal move
        moves.add(makeMove(from, to, isCapture ? CAPTURE : QUIET));
    }
}

void genPawnMoves(Position &pos, MoveList &moves) {
    int us = pos.whiteToMove ? 0 : 1;
    U64 pawns = pos.pieces[pos.whiteToMove ? WP : BP];
    bool WhiteToMove = pos.whiteToMove;

    while (pawns) {
        int from = popLsb(pawns);
        

        // Normal moves
        U64 Forwardtargets = pos.whiteToMove ? from + 8 : from - 8;
        if(!getBit(pos.occupied[2], Forwardtargets)) {
            addPawnMoves(pos, moves, from, Forwardtargets, false);
        }

        // Double push
        U64 DoublePushtargets = pos.whiteToMove ? from + 16 : from - 16;
        if ((WhiteToMove && (from / 8 == 1) && !getBit(pos.occupied[2], from + 8) && !getBit(pos.occupied[2], DoublePushtargets)) ||
            (!WhiteToMove && (from / 8 == 6) && !getBit(pos.occupied[2], from - 8) && !getBit(pos.occupied[2], DoublePushtargets))) {
            moves.add(makeMove(from, DoublePushtargets, DOUBLE_PUSH));
        }

        // Capture moves
        U64 Capturetargets = PAWN_ATTACKS[us][from] & pos.occupied[1 - us];
        while (Capturetargets) {
            int to = popLsb(Capturetargets);
            addPawnMoves(pos, moves, from, to, true);
        }

        // En passant
        if (pos.epSquare != -1) {
            U64 epTargets = PAWN_ATTACKS[us][from] & (1ULL << pos.epSquare);
            if (epTargets) {
                moves.add(makeMove(from, pos.epSquare, EP_CAPTURE));
            }
        }

    }
}


void genSlidingMoves(const Position &pos, MoveList &list) {
    bool white = pos.whiteToMove;
    int us = white ? 0 : 1;
    U64 blockers = pos.occupied[2];
    U64 notOurs  = ~pos.occupied[us];

    U64 bb = pos.pieces[white ? WB : BB];
    while (bb) {
        int from = popLsb(bb);
        U64 tb = getBishopAttacks(from, blockers) & notOurs;
        while (tb) {
            int to = popLsb(tb);
            bool isCapture = getBit(pos.occupied[1 - us], to);
            list.add(makeMove(from, to, isCapture ? CAPTURE : QUIET));
        }
    }
    bb = pos.pieces[white ? WR : BR];
    while (bb) {
        int from = popLsb(bb);
        U64 tr = getRookAttacks(from, blockers) & notOurs;
        while (tr) {
            int to = popLsb(tr);
            bool isCapture = getBit(pos.occupied[1 - us], to);
            list.add(makeMove(from, to, isCapture ? CAPTURE : QUIET));
        }
    }
    bb = pos.pieces[white ? WQ : BQ];
    while (bb) {
        int from = popLsb(bb);
        U64 tq = getQueenAttacks(from, blockers) & notOurs;
        while (tq) {
            int to = popLsb(tq);
            bool isCapture = getBit(pos.occupied[1 - us], to);
            list.add(makeMove(from, to, isCapture ? CAPTURE : QUIET));
        }
    }
}

void genCastling(const Position &pos, MoveList &list) {
    U64 occ = pos.occupied[2];

    if(pos.whiteToMove) {
        if(inCheck(pos)) return; // can't castle out of check

        if((pos.castlingRights & WK_CASTLE)
           && !(occ & ((1ULL << F1) | (1ULL << G1)))
           && !isSquareAttacked(pos, F1, false) 
           && !isSquareAttacked(pos, G1, false)) {
            list.add(makeMove(E1, G1, KING_CASTLE));
        }

        if((pos.castlingRights & WQ_CASTLE)
           && !(occ & ((1ULL << D1) | (1ULL << C1) | (1ULL << B1)))
           && !isSquareAttacked(pos, D1, false) 
           && !isSquareAttacked(pos, C1, false)) {
            list.add(makeMove(E1, C1, QUEEN_CASTLE));
        }
    } else {
        if(inCheck(pos)) return; // can't castle out of check

        if((pos.castlingRights & BK_CASTLE)
           && !(occ & ((1ULL << F8) | (1ULL << G8)))
           && !isSquareAttacked(pos, F8, true) 
           && !isSquareAttacked(pos, G8, true)) {
            list.add(makeMove(E8, G8, KING_CASTLE));
        }

        if((pos.castlingRights & BQ_CASTLE)
           && !(occ & ((1ULL << D8) | (1ULL << C8) | (1ULL << B8)))
           && !isSquareAttacked(pos, D8, true) 
           && !isSquareAttacked(pos, C8, true)) {
            list.add(makeMove(E8, C8, QUEEN_CASTLE));
        }
    }
}

void genAllMoves(Position &pos, MoveList &list) {
    genPawnMoves(pos, list);
    genKnightMoves(pos, list);
    genSlidingMoves(pos, list);
    genKingMoves(pos, list);
    genCastling(pos, list);
}

void genLegalMoves(Position &pos, MoveList &list) {
    MoveList allMoves;
    genAllMoves(pos, allMoves);

    for (int i = 0; i < allMoves.count; ++i) {
        Undo undo;
        bool white = pos.whiteToMove;
        doMove(pos, allMoves.moves[i], undo);
        int ksq = lsb(pos.pieces[white ? WK : BK]);
        if (!isSquareAttacked(pos, ksq, !white)) {
            list.add(allMoves.moves[i]);
        }
        undoMove(pos, allMoves.moves[i], undo);
    }
}