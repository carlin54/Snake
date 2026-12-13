// Solver.h - autopilots that choose the snake's next move.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Game.h"

namespace snake {

class Solver {
public:
    virtual ~Solver() = default;
    virtual Dir next(const Game& game) = 0;
    // Where the snake should start (tail first). Empty means the game default.
    virtual std::vector<Point> startCells(int /*width*/, int /*height*/) const { return {}; }
    virtual std::string name() const = 0;
};

// Follows a Hamiltonian cycle (a closed path that visits every cell exactly
// once) and takes shortcuts across it only when they cannot trap the snake.
// Guaranteed to fill the board. Needs width or height to be even.
class HamiltonianSolver : public Solver {
public:
    // Shortcuts are only taken while the snake fills less than `shortcutBelow`
    // of the board (0 = never, 1 = always). Safety does not depend on it.
    HamiltonianSolver(int width, int height, double shortcutBelow = 0.5);
    Dir next(const Game& game) override;
    std::vector<Point> startCells(int width, int height) const override;
    std::string name() const override { return "hamiltonian"; }

    // Position of each cell along the cycle, indexed by Game::index.
    const std::vector<int>& order() const { return order_; }
    const std::vector<Point>& cycle() const { return cycle_; }

private:
    int dist(int from, int to) const;  // forward distance along the cycle
    double shortcutBelow_;
    std::vector<Point> cycle_;  // cycle_[k] is the k-th cell on the cycle
    std::vector<int> order_;
};

// The obvious heuristic: take the shortest path to the apple if the snake
// could still reach its own tail after eating; otherwise chase the tail.
// Usually gets far, but is NOT guaranteed to win.
//
// With `longestTail`, the "safepath" variant: when the apple isn't safe,
// follow the longest path to the tail it can find instead of the move
// furthest from the apple.
class GreedySolver : public Solver {
public:
    explicit GreedySolver(bool longestTail = false) : longestTail_(longestTail) {}
    Dir next(const Game& game) override;
    std::string name() const override { return longestTail_ ? "safepath" : "greedy"; }

private:
    bool longestTail_;
};

// The per-move rule: for each of the three moves, (1) is the cell safe,
// (2) after taking it can the head still reach the tail, and (3) among the
// moves that pass, take the one with the shortest path to the apple. If none
// keeps the tail reachable, take the safe move with the most room.
// Looks only one move ahead. NOT guaranteed to win.
class OneStepSolver : public Solver {
public:
    Dir next(const Game& game) override;
    std::string name() const override { return "onestep"; }
};

std::unique_ptr<Solver> makeSolver(const std::string& name, int width, int height);

}  // namespace snake
