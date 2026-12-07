#pragma once
#include "type.h"
#include <string>
#include "attacks.h"
#include <cassert>
#include <array>

struct Position {
    U64 pieces[12] = {0};
    U64 occupied[3] = {0};
    bool whiteToMove = true;
    int castlingRights = 0;
    int epSquare = -1;
    int halfmoveClock = 0;
    U64 key = 0;
    uint8_t board[64];
};

struct Undo {
    int capturedPiece;
    int castlingRights;
    int epSquare;
    int halfmoveClock;
    U64 key;
};

// bit utilities
inline void setBit(U64 &b, int square) {
    b |= (1ULL << square);
}
inline void clearBit(U64 &b, int square) {
    b &= ~(1ULL << square);
}
inline bool getBit(const U64 &b, int square) {
    return (b >> square) & 1ULL;
}

inline int lsb(U64 b) {
    assert(b != 0);
    return __builtin_ctzll(b);
}

inline int popcount(U64 b) { return __builtin_popcountll(b); }

inline int popLsb(U64 &b) {
    int sq = lsb(b);
    b &= b - 1;
    return sq;
}

inline int pieceAt(const Position &pos, int square) {
    return pos.board[square];
}

inline void addPiece(Position &pos, int  p ,int  sq) {
    setBit(pos.pieces[p], sq);
    setBit(pos.occupied[p < 6 ? 0 : 1], sq);
    pos.board[sq] = p;
}

inline void removePiece(Position &pos, int p, int sq) {
    clearBit(pos.pieces[p], sq);
    clearBit(pos.occupied[p < 6 ? 0 : 1], sq);
    pos.board[sq] = NO_PIECE;
}

inline void movePiece(Position &pos, int p, int from, int to) {
    clearBit(pos.pieces[p], from);
    setBit(pos.pieces[p], to);
    clearBit(pos.occupied[p < 6 ? 0 : 1], from);
    setBit(pos.occupied[p < 6 ? 0 : 1], to);
    pos.board[from] = NO_PIECE;
    pos.board[to] = p;
}

extern const std::string pieceToChar;

int charToPiece(char c);
void parseFEN(Position &pos, const std::string &fen);

void printBoard(const Position &pos);

bool isSquareAttacked(const Position &pos, int sq, bool byWhite);
bool inCheck(const Position &pos);

void doMove(Position &pos, Move move, Undo &undo);
void undoMove(Position &pos, Move move, const Undo &undo);

void doNullMove(Position &pos, Undo &undo);
void undoNullMove(Position &pos, const Undo &undo);

extern U64 pieceKeys[12][64];
extern U64 sideKey;
extern U64 castleKeys[16];
extern U64 epKeys[8];

void initZobrist();
U64 computeKey(const Position &pos);