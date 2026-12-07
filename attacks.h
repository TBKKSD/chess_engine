#pragma once
#include "type.h"
#include "position.h"

extern U64 ROOK_MASK[64], BISHOP_MASK[64];
extern U64 ROOK_MAGIC[64], BISHOP_MAGIC[64];
extern int ROOK_SHIFT[64], BISHOP_SHIFT[64];
extern U64 ROOK_TABLE[64][4096];
extern U64 BISHOP_TABLE[64][512];

U64 slowRookAttacks(int sq, U64 b);
U64 slowBishopAttacks(int sq, U64 b);
U64 slowQueenAttacks(int sq, U64 b);

extern U64 PAWN_ATTACKS[2][64];
extern U64 KNIGHT_ATTACKS[64];
extern U64 KING_ATTACKS[64];
inline U64 getRookAttacks(int square, U64 occ){
    return ROOK_TABLE[square][((occ & ROOK_MASK[square]) * ROOK_MAGIC[square]) >> ROOK_SHIFT[square]];
}
inline U64 getBishopAttacks(int square, U64 occ){
    return BISHOP_TABLE[square][((occ & BISHOP_MASK[square]) * BISHOP_MAGIC[square]) >> BISHOP_SHIFT[square]];
}
inline U64 getQueenAttacks(int square, U64 occ){
    return getRookAttacks(square, occ) | getBishopAttacks(square, occ);
}

void initAttacksTables();