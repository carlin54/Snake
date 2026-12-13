// Terminal.h - ANSI rendering and raw keyboard input (POSIX terminals).
#pragma once

#include <optional>
#include <string>

#include "Game.h"

namespace snake {

enum class Key { None, Up, Down, Left, Right, Quit };

// Puts the terminal in raw, non-blocking mode for its lifetime and restores
// it on destruction.
class Terminal {
public:
    Terminal();
    ~Terminal();
    Terminal(const Terminal&) = delete;
    Terminal& operator=(const Terminal&) = delete;

    // Returns the most recent key pressed since the last call.
    Key poll();
    void draw(const Game& game, const std::string& status);
};

}  // namespace snake
