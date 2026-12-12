// HamiltonianSolver.cpp
//
// The invariant that makes this safe:
//
//   Walking forward along the cycle from the head, every cell is empty
//   until you reach the tail.
//
// Equivalently, the body read from tail to head only ever moves forward
// along the cycle. Each move goes to a neighbour `n` whose forward distance
// from the head is at most the forward distance to the tail. Such a move
// skips only cells in that empty stretch, so the invariant still holds
// afterwards, and the head can never land on its body. The next cell on the
// cycle is always one of the allowed moves, so the snake is never stuck.
//
// Among the allowed moves we pick the one with the smallest forward distance
// to the apple. That distance drops by at least one every tick, so each
// apple is eaten within width*height ticks. The snake can't die and always
// eats the next apple, so it fills the board.
//
// Shortcuts are only taken while the snake covers less than half the board.
// Every shortcut leaves skipped cells behind the head, and once the snake is
// long, apples keep landing in those gaps and cost a whole lap to reach.
// Measured on 20x20: always shortcutting ~37,800 ticks to win, never
// shortcutting ~39,600, shortcutting below half the board ~20,800.
#include <stdexcept>

#include "Solver.h"

namespace snake {

namespace {

// Builds a cycle for a board with an even number of rows:
//
//   row 0 runs right from column 0, the rows below snake left and right
//   between columns 1 and width-1, and column 0 is the way back up.
std::vector<Point> evenRowsCycle(int width, int height) {
    std::vector<Point> c;
    for (int x = 0; x < width; ++x) c.push_back({x, 0});
    for (int y = 1; y < height; ++y) {
        if (y % 2 == 1)
            for (int x = width - 1; x >= 1; --x) c.push_back({x, y});
        else
            for (int x = 1; x < width; ++x) c.push_back({x, y});
    }
    for (int y = height - 1; y >= 1; --y) c.push_back({0, y});
    return c;
}

}  // namespace

HamiltonianSolver::HamiltonianSolver(int width, int height, double shortcutBelow)
    : shortcutBelow_(shortcutBelow), order_(width * height, -1) {
    if (height % 2 == 0) {
        cycle_ = evenRowsCycle(width, height);
    } else if (width % 2 == 0) {
        for (Point p : evenRowsCycle(height, width)) cycle_.push_back({p.y, p.x});
    } else {
        // Colour the board like a chessboard: every move changes colour, so a
        // closed tour has as many black cells as white ones. An odd x odd board
        // has one more of one colour, so no Hamiltonian cycle exists.
        throw std::invalid_argument("hamiltonian solver needs an even width or height");
    }
    for (int k = 0; k < static_cast<int>(cycle_.size()); ++k)
        order_[cycle_[k].y * width + cycle_[k].x] = k;
}

std::vector<Point> HamiltonianSolver::startCells(int, int) const {
    // The first three cells of the cycle, so the body starts in cycle order.
    return {cycle_[0], cycle_[1], cycle_[2]};
}

int HamiltonianSolver::dist(int from, int to) const {
    int n = static_cast<int>(cycle_.size());
    return ((to - from) % n + n) % n;
}

Dir HamiltonianSolver::next(const Game& game) {
    const int n = game.cells();
    const int head = order_[game.index(game.head())];
    const int tail = order_[game.index(game.tail())];
    const int toTail = game.length() == 1 ? n : dist(head, tail);
    const int apple = game.apple() ? order_[game.index(*game.apple())] : head;
    const bool shortcuts = game.length() < shortcutBelow_ * n;

    Dir best = Dir::Up;
    int bestScore = n + 1;
    for (Dir d : kAllDirs) {
        Point p = step(game.head(), d);
        if (!game.inBounds(p)) continue;
        int k = order_[game.index(p)];
        int ahead = dist(head, k);
        // Stay inside the empty stretch between the head and the tail. Landing
        // on the tail itself is fine: it moves away this tick, because the
        // tail is never the apple.
        if (ahead == 0 || ahead > toTail) continue;
        if (!shortcuts && ahead != 1) continue;
        if (game.occupied(p) && p != game.tail()) continue;
        int score = dist(k, apple);
        if (score < bestScore) {
            bestScore = score;
            best = d;
        }
    }
    return best;
}

}  // namespace snake
