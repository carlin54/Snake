// Game.cpp
#include "Game.h"

#include <stdexcept>

namespace snake {

Point step(Point p, Dir d) {
    switch (d) {
        case Dir::Up:    return {p.x, p.y - 1};
        case Dir::Down:  return {p.x, p.y + 1};
        case Dir::Left:  return {p.x - 1, p.y};
        case Dir::Right: return {p.x + 1, p.y};
    }
    return p;
}

Dir opposite(Dir d) {
    switch (d) {
        case Dir::Up:    return Dir::Down;
        case Dir::Down:  return Dir::Up;
        case Dir::Left:  return Dir::Right;
        case Dir::Right: return Dir::Left;
    }
    return d;
}

Game::Game(int width, int height, std::uint32_t seed, std::vector<Point> startCells)
    : width_(width), height_(height), occ_(width * height, false), rng_(seed) {
    if (width < 2 || height < 2) throw std::invalid_argument("board must be at least 2x2");
    if (startCells.empty()) startCells = {{0, 0}, {1, 0}, {2, 0}};
    for (Point p : startCells) {
        if (!inBounds(p) || occ_[index(p)]) throw std::invalid_argument("bad start position");
        body_.push_front(p);  // tail first in, head ends up at the front
        occ_[index(p)] = true;
    }
    placeApple();
}

bool Game::inBounds(Point p) const {
    return p.x >= 0 && p.y >= 0 && p.x < width_ && p.y < height_;
}

Status Game::advance(Dir d) {
    if (status_ != Status::Running) return status_;
    ++steps_;

    Point next = step(head(), d);
    if (!inBounds(next)) return status_ = Status::Lost;

    bool eating = apple_ && *apple_ == next;
    if (!eating) {
        // The tail moves out of the way this tick, so the head may enter it.
        occ_[index(tail())] = false;
        body_.pop_back();
    }
    if (occ_[index(next)]) return status_ = Status::Lost;

    body_.push_front(next);
    occ_[index(next)] = true;

    if (eating) {
        if (length() == cells()) {
            apple_.reset();
            return status_ = Status::Won;
        }
        placeApple();
    }
    return status_;
}

void Game::placeApple() {
    std::vector<Point> free;
    free.reserve(cells() - length());
    for (int y = 0; y < height_; ++y)
        for (int x = 0; x < width_; ++x)
            if (!occ_[y * width_ + x]) free.push_back({x, y});
    if (free.empty()) {
        apple_.reset();
        return;
    }
    std::uniform_int_distribution<std::size_t> pick(0, free.size() - 1);
    apple_ = free[pick(rng_)];
}

}  // namespace snake
