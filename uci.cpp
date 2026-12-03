#include "uci.h"
#include <chrono>

Move stringToMove(Position &pos, const std::string &str) {
    MoveList list;
    genLegalMoves(pos, list);
    for (int i = 0; i < list.count; ++i)
        if (moveToString(list.moves[i]) == str)
            return list.moves[i];
    return 0;
}

void uciLoop() {
    Position pos;
    parseFEN(pos, START_FEN);
    std::string line;

    while (std::getline(std::cin, line)) {
        std::istringstream ss(line);
        std::string token;
        ss >> token;

        if (token == "uci") {
            std::cout << "id name MyEngine 0.1\n"
                      << "id author " << "..." << "\n"
                      << "uciok" << std::endl;
        }
        else if (token == "isready") {
            std::cout << "readyok" << std::endl;
        }
        else if (token == "ucinewgame") {
            parseFEN(pos, START_FEN);
            ttClear();
        }
        else if (token == "position") {
            handlePosition(pos, ss);
        }
        else if (token == "go") {
            handleGo(pos, ss);
        }
        else if (token == "bench") {
            std::string fen[5] = {
                START_FEN,
                Kiwi_FEN,
                pos3_FEN,
                QGD_FEN,
                midgame_FEN
            };
            int depth = 9;
            U64 total = 0;
            auto totalms = 0;
            for (int i=0;i<5;i++) {
                Position pos;
                parseFEN(pos, fen[i]);
                ttClear();
                historyCount = 0;
                auto start = std::chrono::steady_clock::now();
                searchPosition(pos, depth);
                U64 nodes = nodeCount;
                total += nodes;
                auto end = std::chrono::steady_clock::now();
                auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
                totalms += ms;
                std::cout << "fen " << fen[i] << "\n";
                std::cout << "bench: nodes " << nodes << " time " << ms << " ms nps " << (ms > 0 ? nodes * 1000 / ms : nodes) << std::endl;
            }
            std::cout << "bench: total nodes " << total << " time " << totalms << " ms nps " << (totalms > 0 ? total * 1000 / totalms : total) << std::endl;
        }
        else if (token == "quit") {
            break;
        }
        else {
            std::cerr << "unknown command :" << token << std::endl; ;
        }
    }
}

void handlePosition(Position &pos, std::istringstream &ss) {
    std::string token;
    ss >> token;

    if (token == "startpos") {
        parseFEN(pos, START_FEN);
        historyCount = 0;
        ss >> token;
    } else if (token == "fen") {
        std::string fen, part;
        for (int i = 0; i < 6 && ss >> part && part != "moves"; ++i)
            fen += part + " ";
        parseFEN(pos, fen);
        historyCount = 0;
        if (part == "moves") token = part;
        else ss >> token ;
    }

    if (token == "moves") {
        std::string moveStr;
        while (ss >> moveStr) {
            Move m = stringToMove(pos, moveStr);
            if (m) {
                Undo undo;
                history[historyCount++] = pos.key;
                doMove(pos, m, undo);
            }
        }
    }
}

void handleGo(Position &pos, std::istringstream &ss) {
    int depth = 64;
    int wtime = 0, btime = 0, movetime = 0;
    std::string token;

    while (ss >> token) {
        if (token == "depth")         ss >> depth;
        else if (token == "movetime") ss >> movetime;
        else if (token == "wtime")    ss >> wtime;
        else if (token == "btime")    ss >> btime;
    }

    
    int timeLimit = movetime;
    if (timeLimit == 0) {
        int myTime = pos.whiteToMove ? wtime : btime;
        if (myTime) timeLimit = myTime / 30;
    }
    if (timeLimit == 0) timeLimit = 5000;

    Move best = searchPosition(pos, depth, timeLimit);
    if (best == 0) std::cout << "bestmove (none)" << std::endl;
    else std::cout << "bestmove " << moveToString(best) << std::endl;
     
}

