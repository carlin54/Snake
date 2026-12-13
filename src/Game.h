// Game.h - pure Snake rules, no rendering or input.
#pragma once

#include <cstdint>
#include <deque>
#include <optional>
#include <random>
#include <vector>

namespace snake {

struct Point {
    int x = 0;
    int y = 0;
    friend bool operator==(Point a, Point b) { return a.x == b.x && a.y == b.y; }
    friend bool operator!=(Point a, Point b) { return !(a == b); }
};

enum class Dir { Up, Down, Left, Right };

Point step(Point p, Dir d);
Dir opposite(Dir d);
constexpr Dir kAllDirs[4] = {Dir::Up, Dir::Down, Dir::Left, Dir::Right};

enum class Status { Running, Won, Lost };

// A Snake game on a width x height grid with no interior walls. The snake
// dies by leaving the grid or running into its own body. It wins once its
// body covers every cell.
class Game {
public:
    // The snake starts with `startLength` cells laid out along `startCells`
    // (tail first, head last). If `startCells` is empty, it starts in the
    // top-left corner pointing right.
    Game(int width, int height, std::uint32_t seed, std::vector<Point> startCells = {});

    int width() const { return width_; }
    int height() const { return height_; }
    int cells() const { return width_ * height_; }

    // Body, head first.
    const std::deque<Point>& body() const { return body_; }
    Point head() const { return body_.front(); }
    Point tail() const { return body_.back(); }
    int length() const { return static_cast<int>(body_.size()); }

    std::optional<Point> apple() const { return apple_; }
    Status status() const { return status_; }
    long steps() const { return steps_; }

    bool inBounds(Point p) const;
    bool occupied(Point p) const { return occ_[index(p)]; }
    int index(Point p) const { return p.y * width_ + p.x; }

    // Advances one tick in direction `d`. Returns the new status.
    Status advance(Dir d);

private:
    void placeApple();

    int width_;
    int height_;
    std::deque<Point> body_;
    std::vector<bool> occ_;
    std::optional<Point> apple_;
    Status status_ = Status::Running;
    long steps_ = 0;
    std::mt19937 rng_;
};

}  // namespace snake
