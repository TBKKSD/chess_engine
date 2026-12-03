#pragma once

#include <iostream>
#include <string>
#include <sstream>
#include "type.h"
#include "movegen.h"
#include "position.h"
#include "perft.h"
#include "search.h"

Move stringToMove(Position &pos, const std::string &str);

const std::string START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
const std::string Kiwi_FEN = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";
const std::string pos3_FEN = "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1";
const std::string QGD_FEN = "rnbqkbnr/ppp2ppp/4p3/3p4/2PP4/8/PP2PPPP/RNBQKBNR w KQkq - 0 3";
const std::string midgame_FEN = "r1bq1rk1/pp2ppbp/2np1np1/8/3NP3/2N1BP2/PPPQ2PP/2KR1B1R w - - 2 9";

void uciLoop();
void handlePosition(Position &pos, std::istringstream &ss);
void handleGo(Position &pos, std::istringstream &ss);