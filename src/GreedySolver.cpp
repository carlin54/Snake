// GreedySolver.cpp
//
// 1. Find the shortest path to the apple (BFS).
// 2. Simulate following it. If, after eating, the head can still reach the
//    tail, the snake can always escape by following its own tail, so take
//    the first step of that path.
// 3. Otherwise chase the tail, taking the step that keeps the tail reachable
//    and stays furthest from the apple, to buy time for space to open up.
// 4. Otherwise take the step that leaves the most room.
//
// This is the idea most people try first. It fails because "can reach the
// tail" is checked against a frozen snapshot, and when the board is nearly
// full the snake can still box itself into a pocket it can never leave.
#include <algorithm>
#include <deque>
#include <limits>
#include <optional>
#include <queue>

#include "Solver.h"

namespace snake {

namespace {

struct Grid {
    int w, h;
    std::vector<bool> blocked;
    bool in(Point p) const { return p.x >= 0 && p.y >= 0 && p.x < w && p.y < h; }
    int idx(Point p) const { return p.y * w + p.x; }
};

Grid gridFor(int w, int h, const std::deque<Point>& body) {
    Grid g{w, h, std::vector<bool>(w * h, false)};
    for (Point p : body) g.blocked[g.idx(p)] = true;
    return g;
}

// BFS distances from `from` over unblocked cells. -1 where unreachable.
std::vector<int> bfs(const Grid& g, Point from, Point target = {-1, -1}) {
    std::vector<int> dist(g.w * g.h, -1);
    std::queue<Point> q;
    dist[g.idx(from)] = 0;
    q.push(from);
    while (!q.empty()) {
        Point p = q.front();
        q.pop();
        for (Dir d : kAllDirs) {
            Point n = step(p, d);
            if (!g.in(n) || dist[g.idx(n)] != -1) continue;
            if (g.blocked[g.idx(n)] && n != target) continue;
            dist[g.idx(n)] = dist[g.idx(p)] + 1;
            q.push(n);
        }
    }
    return dist;
}

// Shortest path from head to target, excluding the head. Empty if none.
std::vector<Point> shortestPath(const Grid& g, Point head, Point target) {
    std::vector<int> dist = bfs(g, target, head);  // search backwards
    if (dist[g.idx(head)] == -1) return {};
    std::vector<Point> path;
    Point p = head;
    while (p != target) {
        for (Dir d : kAllDirs) {
            Point n = step(p, d);
            if (g.in(n) && dist[g.idx(n)] == dist[g.idx(p)] - 1) {
                p = n;
                break;
            }
        }
        path.push_back(p);
    }
    return path;
}

// Shortest path, stretched by repeatedly replacing a step a->b with a
// detour a->a'->b'->b through two free cells beside it. The standard
// approximation: exact longest paths are NP-hard.
std::vector<Point> longestPathApprox(const Grid& g, Point head, Point target, std::optional<Point> avoid) {
    std::vector<Point> path = shortestPath(g, head, target);
    if (path.empty()) return path;
    path.insert(path.begin(), head);
    std::vector<bool> used(g.w * g.h, false);
    for (Point p : path) used[g.idx(p)] = true;
    auto free = [&](Point p) {
        return g.in(p) && !g.blocked[g.idx(p)] && !used[g.idx(p)] && !(avoid && *avoid == p);
    };
    bool grew = true;
    while (grew) {
        grew = false;
        for (std::size_t i = 0; i + 1 < path.size(); ++i) {
            Point a = path[i], b = path[i + 1];
            bool horizontal = a.y == b.y;
            for (int side : {-1, 1}) {
                Point off = horizontal ? Point{0, side} : Point{side, 0};
                Point a2{a.x + off.x, a.y + off.y}, b2{b.x + off.x, b.y + off.y};
                if (free(a2) && free(b2)) {
                    path.insert(path.begin() + i + 1, {a2, b2});
                    used[g.idx(a2)] = used[g.idx(b2)] = true;
                    grew = true;
                    break;
                }
            }
        }
    }
    path.erase(path.begin());
    return path;
}

bool canReachTail(int w, int h, const std::deque<Point>& body) {
    if (body.size() < 2) return true;
    Grid g = gridFor(w, h, body);
    return bfs(g, body.front(), body.back())[g.idx(body.back())] != -1;
}

std::deque<Point> moved(std::deque<Point> body, Point to, bool eat) {
    body.push_front(to);
    if (!eat) body.pop_back();
    return body;
}

}  // namespace

Dir GreedySolver::next(const Game& game) {
    const int w = game.width(), h = game.height();
    const auto& body = game.body();
    const Point head = game.head();

    // Grid where the tail is passable, since it moves away this tick.
    std::deque<Point> withoutTail(body.begin(), body.end() - 1);
    Grid now = gridFor(w, h, withoutTail);

    auto dirTo = [&](Point p) {
        for (Dir d : kAllDirs)
            if (step(head, d) == p) return d;
        return Dir::Up;
    };

    // 1-2: shortest path to the apple, if it leaves an escape route.
    if (game.apple()) {
        std::vector<Point> path = shortestPath(now, head, *game.apple());
        if (!path.empty()) {
            std::deque<Point> sim = body;
            for (std::size_t i = 0; i < path.size(); ++i)
                sim = moved(sim, path[i], i + 1 == path.size());
            if (canReachTail(w, h, sim)) return dirTo(path.front());
        }
    }

    // 3a (safepath): follow the longest path to the tail we can find, to
    // stall while the body moves out of the way.
    if (longestTail_ && body.size() >= 2) {
        std::vector<Point> path = longestPathApprox(now, head, game.tail(), game.apple());
        if (!path.empty()) return dirTo(path.front());
    }

    // 3: chase the tail, staying away from the apple.
    std::vector<int> fromApple;
    if (game.apple()) fromApple = bfs(now, *game.apple());
    Dir best = Dir::Up;
    int bestScore = std::numeric_limits<int>::min();
    bool found = false;
    for (Dir d : kAllDirs) {
        Point p = step(head, d);
        if (!now.in(p) || now.blocked[now.idx(p)]) continue;
        bool eat = game.apple() && *game.apple() == p;
        if (!canReachTail(w, h, moved(body, p, eat))) continue;
        int score = fromApple.empty() ? 0 : fromApple[now.idx(p)];
        if (!found || score > bestScore) {
            best = d, bestScore = score, found = true;
        }
    }
    if (found) return best;

    // 4: no move keeps the tail reachable. Take the one with the most room.
    for (Dir d : kAllDirs) {
        Point p = step(head, d);
        if (!now.in(p) || now.blocked[now.idx(p)]) continue;
        std::deque<Point> sim = moved(body, p, game.apple() && *game.apple() == p);
        Grid g = gridFor(w, h, std::deque<Point>(sim.begin() + 1, sim.end()));
        std::vector<int> reach = bfs(g, p);
        int room = static_cast<int>(std::count_if(reach.begin(), reach.end(), [](int v) { return v >= 0; }));
        if (!found || room > bestScore) {
            best = d, bestScore = room, found = true;
        }
    }
    return best;
}

Dir OneStepSolver::next(const Game& game) {
    const int w = game.width(), h = game.height();
    const auto& body = game.body();
    const Point head = game.head();
    std::deque<Point> withoutTail(body.begin(), body.end() - 1);
    Grid now = gridFor(w, h, withoutTail);

    Dir best = Dir::Up, fallback = Dir::Up;
    int bestDist = std::numeric_limits<int>::max(), bestRoom = -1;
    bool found = false;
    for (Dir d : kAllDirs) {
        Point p = step(head, d);
        // 1. Safe: on the board and not the body (the tail is leaving).
        if (!now.in(p) || now.blocked[now.idx(p)]) continue;
        bool eat = game.apple() && *game.apple() == p;
        std::deque<Point> after = moved(body, p, eat);

        // Room left after the move, for the fallback.
        Grid g = gridFor(w, h, std::deque<Point>(after.begin() + 1, after.end()));
        std::vector<int> reach = bfs(g, p);
        int room = static_cast<int>(std::count_if(reach.begin(), reach.end(), [](int v) { return v >= 0; }));
        if (room > bestRoom) bestRoom = room, fallback = d;

        // 2. Can the head still reach the tail? In this game a snake grows on
        // the tick it eats: the tail stays put for that one tick, and
        // `after` already leaves it in place. From then on the tail moves
        // every tick, so no growth is pending and any path to it is long
        // enough. (With delayed growth, where k apples are still being
        // digested, the path would need to be longer than k.)
        if (!canReachTail(w, h, after)) continue;

        // 3. Shortest path from here to the apple.
        int dist = std::numeric_limits<int>::max() - 1;
        if (eat) {
            dist = 0;
        } else if (game.apple()) {
            Grid a = gridFor(w, h, std::deque<Point>(after.begin(), after.end() - 1));
            int d2 = bfs(a, *game.apple(), p)[a.idx(p)];
            if (d2 >= 0) dist = d2;
        }
        if (dist < bestDist) bestDist = dist, best = d, found = true;
    }
    return found ? best : fallback;
}

std::unique_ptr<Solver> makeSolver(const std::string& name, int width, int height) {
    if (name == "hamiltonian") return std::make_unique<HamiltonianSolver>(width, height);
    if (name == "greedy") return std::make_unique<GreedySolver>();
    if (name == "safepath") return std::make_unique<GreedySolver>(true);
    if (name == "onestep") return std::make_unique<OneStepSolver>();
    return nullptr;
}

}  // namespace snake
