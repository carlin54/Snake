// test_solvers.cpp - plain asserts, no framework needed.
#include <cstdio>
#include <cstdlib>
#include <set>
#include <stdexcept>

#include "Game.h"
#include "Solver.h"

using namespace snake;

namespace {

int failures = 0;

#define CHECK(cond, ...)                                    \
    do {                                                    \
        if (!(cond)) {                                      \
            std::fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__); \
            std::fprintf(stderr, __VA_ARGS__);              \
            std::fputc('\n', stderr);                       \
            ++failures;                                     \
        }                                                   \
    } while (0)

void testCycleIsHamiltonian(int w, int h) {
    HamiltonianSolver s(w, h);
    const auto& c = s.cycle();
    CHECK(static_cast<int>(c.size()) == w * h, "%dx%d: cycle has %zu cells", w, h, c.size());
    std::set<std::pair<int, int>> seen;
    for (std::size_t i = 0; i < c.size(); ++i) {
        seen.insert({c[i].x, c[i].y});
        Point a = c[i], b = c[(i + 1) % c.size()];
        int manhattan = std::abs(a.x - b.x) + std::abs(a.y - b.y);
        CHECK(manhattan == 1, "%dx%d: cells %zu and %zu are not adjacent", w, h, i, (i + 1) % c.size());
    }
    CHECK(static_cast<int>(seen.size()) == w * h, "%dx%d: cycle repeats cells", w, h);
}

void testHamiltonianAlwaysWins(int w, int h, int games, double shortcutBelow = 0.5) {
    for (int seed = 0; seed < games; ++seed) {
        HamiltonianSolver s(w, h, shortcutBelow);
        Game g(w, h, seed, s.startCells(w, h));
        long limit = 2L * g.cells() * g.cells();
        while (g.status() == Status::Running && g.steps() < limit) g.advance(s.next(g));
        CHECK(g.status() == Status::Won, "%dx%d seed %d: %s at length %d after %ld ticks", w, h, seed,
              g.status() == Status::Lost ? "lost" : "stalled", g.length(), g.steps());
    }
}

void testOddBoardRejected() {
    bool threw = false;
    try {
        HamiltonianSolver s(5, 5);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw, "5x5 should be rejected: no Hamiltonian cycle exists");
}

void testGameRules() {
    // Moving into the cell the tail is leaving is legal.
    Game g(4, 4, 1, {{0, 1}, {0, 0}, {1, 0}, {1, 1}});  // tail (0,1), head (1,1)
    g.advance(Dir::Left);
    CHECK(g.status() == Status::Running, "chasing the tail should be legal");

    Game wall(3, 3, 1);
    wall.advance(Dir::Up);
    CHECK(wall.status() == Status::Lost, "leaving the board should lose");

    Game self(4, 4, 1, {{0, 0}, {1, 0}, {2, 0}, {2, 1}, {1, 1}});
    self.advance(Dir::Up);  // (1,0) is body and not the tail
    CHECK(self.status() == Status::Lost, "running into the body should lose");
}

}  // namespace

int main() {
    testGameRules();
    testOddBoardRejected();
    for (auto [w, h] : {std::pair{2, 2}, {4, 4}, {6, 5}, {5, 6}, {10, 10}, {16, 12}, {3, 8}})
        testCycleIsHamiltonian(w, h);
    testHamiltonianAlwaysWins(2, 2, 10);
    testHamiltonianAlwaysWins(4, 4, 200);
    testHamiltonianAlwaysWins(6, 5, 200);
    testHamiltonianAlwaysWins(5, 6, 200);
    testHamiltonianAlwaysWins(10, 10, 100);
    testHamiltonianAlwaysWins(16, 12, 20);
    // The safety argument holds for any shortcut policy, including the
    // extremes of never and always taking them.
    testHamiltonianAlwaysWins(6, 6, 100, 0.0);
    testHamiltonianAlwaysWins(6, 6, 100, 1.0);
    testHamiltonianAlwaysWins(10, 10, 50, 1.0);

    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::puts("all tests passed");
    return 0;
}
