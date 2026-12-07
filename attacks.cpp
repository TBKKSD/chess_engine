#include <random>
#include <algorithm>
#include "attacks.h"

U64 PAWN_ATTACKS[2][64];
U64 KNIGHT_ATTACKS[64];
U64 KING_ATTACKS[64];
U64 ROOK_MASK[64], BISHOP_MASK[64];
U64 ROOK_MAGIC[64], BISHOP_MAGIC[64];
int ROOK_SHIFT[64], BISHOP_SHIFT[64];
U64 ROOK_TABLE[64][4096];
U64 BISHOP_TABLE[64][512];

static U64 rookMask(int sq){
    U64 m=0; int r=sq/8, f=sq%8;
    for(int rr = r+1; rr<=6; rr++) setBit(m, rr*8+f); // up
    for(int rr = r-1; rr>=1; rr--) setBit(m, rr*8+f); // down
    for(int ff = f+1; ff<=6; ff++) setBit(m, r*8+ff); // right
    for(int ff = f-1; ff>=1; ff--) setBit(m, r*8+ff); // left
    return m;
}

static U64 bishopMask(int sq){
    U64 m=0; int r=sq/8, f=sq%8;
    for(int rr = r+1, ff = f+1; rr<=6 && ff<=6; rr++, ff++) setBit(m, rr*8+ff); // up-right
    for(int rr = r+1, ff = f-1; rr<=6 && ff>=1; rr++, ff--) setBit(m, rr*8+ff); // up-left
    for(int rr = r-1, ff = f+1; rr>=1 && ff<=6; rr--, ff++) setBit(m, rr*8+ff); // down-right
    for(int rr = r-1, ff = f-1; rr>=1 && ff>=1; rr--, ff--) setBit(m, rr*8+ff); // down-left
    return m;
}

static U64 findMagic(int sq, U64 mask,  bool rook, U64 *table, std::mt19937_64 &rng) {
    int bits =popcount(mask), n = 1 << bits;
    static U64 occ[4096], att[4096], used[4096];

    U64 sub = 0; int i = 0;
    do {
        occ[i] = sub;
        att[i] = rook ? slowRookAttacks(sq, sub) : slowBishopAttacks(sq, sub);
        i++;
        sub = (sub - mask) & mask; // next subset
    } while(sub) ;

    while (true) {
        U64 magic = rng() & rng() & rng(); // random 64-bit number
        if (popcount((mask * magic) & 0xFF00000000000000ULL) < 6) continue; // skip if not enough bits in high part

        std::fill(used, used + n, 0);
        bool ok = true;
        for (int j = 0; j < n && ok; j++) {
            int index = (int)((occ[j] * magic) >> (64 - bits));
            if (used[index] == 0) {
                used[index] = att[j] ;
            } else if (used[index] != att[j]) {
                ok = false;
            }
        }
        if (ok) {
            std::copy(used, used + n, table);
            return magic;
        }
    }
}

void initAttacksTables() {
    const int kn_moves[8][2] = {
        {1, 2}, {2, 1}, {2, -1}, {1, -2},
        {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}
    };
    const int king_moves[8][2] = {
        {1, 0}, {1, 1}, {0, 1}, {-1, 1},
        {-1, 0}, {-1, -1}, {0, -1}, {1, -1}
    };

    for (int sq = 0; sq < 64; sq++) {
        int rank = sq / 8;
        int file = sq % 8;

        U64 kn_attacks = 0;
        U64 king_attacks = 0;
        U64 white_pawn_attacks = 0;
        U64 black_pawn_attacks = 0;
        for (int i=0; i<8; i++) {
            //Knight attacks
            int knr = rank + kn_moves[i][0];
            int knf = file + kn_moves[i][1];
            if (knr >= 0 && knr < 8 && knf >= 0 && knf < 8) {
                setBit(kn_attacks, knr * 8 + knf);
            }
            //King attacks
            int kr = rank + king_moves[i][0];
            int kf = file + king_moves[i][1];
            if (kr >= 0 && kr < 8 && kf >= 0 && kf < 8) {
                setBit(king_attacks, kr * 8 + kf);
            }
        }
        KNIGHT_ATTACKS[sq] = kn_attacks;
        KING_ATTACKS[sq] = king_attacks;

        const int white_pawn_moves[2][2] = {
        {1, 1}, {1, -1}
        };
        const int black_pawn_moves[2][2] = {
            {-1, 1}, {-1, -1}
        };
        for (int i = 0; i < 2; i++) {
            //White pawn attacks
            int wpr = rank + white_pawn_moves[i][0];
            int wpf = file + white_pawn_moves[i][1];
            if (wpr >= 0 && wpr < 8 && wpf >= 0 && wpf < 8) {
                setBit(white_pawn_attacks, wpr * 8 + wpf);
            }
            //Black pawn attacks
            int bpr = rank + black_pawn_moves[i][0];
            int bpf = file + black_pawn_moves[i][1];
            if (bpr >= 0 && bpr < 8 && bpf >= 0 && bpf < 8) {
                setBit(black_pawn_attacks, bpr * 8 + bpf);
            }
        }
        PAWN_ATTACKS[0][sq] = white_pawn_attacks;
        PAWN_ATTACKS[1][sq] = black_pawn_attacks;
    }

    std::mt19937_64 rng(728);
    for (int sq = 0;sq < 64; sq++) {
        ROOK_MASK[sq] = rookMask(sq);
        ROOK_SHIFT[sq] = 64 - popcount(ROOK_MASK[sq]);
        ROOK_MAGIC[sq] = findMagic(sq, ROOK_MASK[sq], true, ROOK_TABLE[sq], rng);
        BISHOP_MASK[sq] = bishopMask(sq);
        BISHOP_SHIFT[sq] = 64 - popcount(BISHOP_MASK[sq]);
        BISHOP_MAGIC[sq] = findMagic(sq, BISHOP_MASK[sq], false, BISHOP_TABLE[sq], rng);
    }
}

static const int ROOK_DIR[4][2]   = {{1,0},{-1,0},{0,1},{0,-1}};
static const int BISHOP_DIR[4][2] = {{1,1},{1,-1},{-1,1},{-1,-1}};

// เดินไล่ทีละช่องตามทิศที่กำหนด
static U64 slidingAttacks(int sq, U64 blockers, const int dir[4][2]) {
    U64 attacks = 0;
    int r = sq / 8, f = sq % 8;

    for (int d = 0; d < 4; ++d) {
        int nr = r, nf = f;
        while (true) {
            nr += dir[d][0];
            nf += dir[d][1];
            if (nr < 0 || nr > 7 || nf < 0 || nf > 7) break;   // หลุดกระดาน

            int to = nr * 8 + nf;
            setBit(attacks, to);                 // ใส่ก่อนเสมอ
            if (getBit(blockers, to)) break;     // มีหมาก → หยุดหลังใส่แล้ว
        }
    }
    return attacks;
}
U64 slowRookAttacks(int sq, U64 occ)   { return slidingAttacks(sq, occ, ROOK_DIR); }
U64 slowBishopAttacks(int sq, U64 occ) { return slidingAttacks(sq, occ, BISHOP_DIR); }
U64 slowQueenAttacks(int sq, U64 occ)  { return slowRookAttacks(sq, occ) | slowBishopAttacks(sq, occ); }