// main.cpp - command-line front end.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

#include "Game.h"
#include "Solver.h"
#include "Terminal.h"

using namespace snake;

namespace {

struct Options {
    std::string solver = "hamiltonian";
    int width = 16;
    int height = 12;
    int delayMs = 40;
    std::uint32_t seed = 0;
    bool seedSet = false;
    int games = 0;          // > 0: benchmark mode, no rendering
    std::string record;     // write every frame to this file
};

void usage() {
    std::puts(
        "usage: snake [options]\n"
        "  --solver NAME   hamiltonian (default), greedy, or human\n"
        "  --size WxH      board size (default 16x12)\n"
        "  --delay MS      milliseconds per tick when drawing (default 40)\n"
        "  --seed N        random seed for apple placement\n"
        "  --games N       play N games without drawing and print statistics\n"
        "  --record FILE   play one game without drawing and save every frame\n"
        "                  (used by tools/make_gif.py)\n"
        "  -h, --help      show this message\n"
        "\n"
        "In human mode, steer with the arrow keys or WASD. q quits.");
}

bool parse(int argc, char** argv, Options& o) {
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto value = [&]() -> std::string {
            if (i + 1 >= argc) throw std::invalid_argument(a + " needs a value");
            return argv[++i];
        };
        if (a == "-h" || a == "--help") { usage(); std::exit(0); }
        else if (a == "--solver") o.solver = value();
        else if (a == "--size") {
            std::string v = value();
            auto x = v.find('x');
            if (x == std::string::npos) throw std::invalid_argument("--size expects WxH");
            o.width = std::stoi(v.substr(0, x));
            o.height = std::stoi(v.substr(x + 1));
        }
        else if (a == "--delay") o.delayMs = std::stoi(value());
        else if (a == "--seed") { o.seed = static_cast<std::uint32_t>(std::stoul(value())); o.seedSet = true; }
        else if (a == "--games") o.games = std::stoi(value());
        else if (a == "--record") o.record = value();
        else throw std::invalid_argument("unknown option " + a);
    }
    return true;
}

const char* statusName(Status s) {
    switch (s) {
        case Status::Running: return "running";
        case Status::Won: return "won";
        case Status::Lost: return "lost";
    }
    return "?";
}

// Plays one game with a solver, without drawing. `onFrame` sees every state.
template <typename F>
Game playHeadless(Solver& solver, int w, int h, std::uint32_t seed, F onFrame) {
    Game game(w, h, seed, solver.startCells(w, h));
    onFrame(game);
    // A game that has not eaten for this long is going in circles.
    const long stallLimit = 8L * game.cells();
    long sinceEat = 0;
    int len = game.length();
    while (game.status() == Status::Running && sinceEat < stallLimit) {
        game.advance(solver.next(game));
        onFrame(game);
        if (game.length() != len) len = game.length(), sinceEat = 0;
        else ++sinceEat;
    }
    return game;
}

int benchmark(const Options& o) {
    auto solver = makeSolver(o.solver, o.width, o.height);
    if (!solver) throw std::invalid_argument("benchmark needs --solver hamiltonian or greedy");
    int wins = 0;
    long totalSteps = 0;
    double totalFill = 0;
    for (int g = 0; g < o.games; ++g) {
        Game game = playHeadless(*solver, o.width, o.height, o.seed + g, [](const Game&) {});
        if (game.status() == Status::Won) ++wins, totalSteps += game.steps();
        totalFill += double(game.length()) / game.cells();
    }
    std::printf("%s on %dx%d, %d games\n", solver->name().c_str(), o.width, o.height, o.games);
    std::printf("  won:              %d/%d (%.1f%%)\n", wins, o.games, 100.0 * wins / o.games);
    std::printf("  avg board filled: %.1f%%\n", 100.0 * totalFill / o.games);
    if (wins) std::printf("  avg ticks to win: %ld\n", totalSteps / wins);
    return 0;
}

int record(const Options& o) {
    auto solver = makeSolver(o.solver, o.width, o.height);
    if (!solver) throw std::invalid_argument("--record needs --solver hamiltonian or greedy");
    std::ofstream out(o.record);
    if (!out) throw std::runtime_error("cannot write " + o.record);
    out << o.width << ' ' << o.height << '\n';
    if (auto* ham = dynamic_cast<HamiltonianSolver*>(solver.get())) {
        out << "cycle";
        for (Point p : ham->cycle()) out << ' ' << p.x << ' ' << p.y;
        out << '\n';
    }
    Game game = playHeadless(*solver, o.width, o.height, o.seed, [&](const Game& g) {
        Point a = g.apple().value_or(Point{-1, -1});
        out << "frame " << a.x << ' ' << a.y;
        for (Point p : g.body()) out << ' ' << p.x << ' ' << p.y;
        out << '\n';
    });
    const char* result = game.status() == Status::Running ? "stalled" : statusName(game.status());
    out << "end " << result << '\n';
    std::printf("%s: %s after %ld ticks, length %d/%d\n", o.record.c_str(), result,
                game.steps(), game.length(), game.cells());
    return game.status() == Status::Won ? 0 : 1;
}

int interactive(const Options& o) {
    std::unique_ptr<Solver> solver;
    if (o.solver != "human") {
        solver = makeSolver(o.solver, o.width, o.height);
        if (!solver) throw std::invalid_argument("unknown solver " + o.solver);
    }
    Game game(o.width, o.height, o.seed, solver ? solver->startCells(o.width, o.height) : std::vector<Point>{});
    Terminal term;
    Dir dir = Dir::Right;
    auto label = [&] {
        return (solver ? solver->name() : std::string("human")) + "  length " + std::to_string(game.length()) +
               "/" + std::to_string(game.cells()) + "  ticks " + std::to_string(game.steps()) + "  " +
               statusName(game.status());
    };
    term.draw(game, label());
    while (game.status() == Status::Running) {
        std::this_thread::sleep_for(std::chrono::milliseconds(o.delayMs));
        Key k = term.poll();
        if (k == Key::Quit) break;
        if (solver) {
            dir = solver->next(game);
        } else {
            Dir want = dir;
            if (k == Key::Up) want = Dir::Up;
            if (k == Key::Down) want = Dir::Down;
            if (k == Key::Left) want = Dir::Left;
            if (k == Key::Right) want = Dir::Right;
            if (want != opposite(dir)) dir = want;  // can't reverse into the neck
        }
        game.advance(dir);
        term.draw(game, label());
    }
    return game.status() == Status::Won ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    Options o;
    try {
        parse(argc, argv, o);
        if (!o.seedSet) o.seed = static_cast<std::uint32_t>(std::random_device{}());
        if (o.games > 0) return benchmark(o);
        if (!o.record.empty()) return record(o);
        return interactive(o);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "snake: %s\n", e.what());
        return 2;
    }
}
