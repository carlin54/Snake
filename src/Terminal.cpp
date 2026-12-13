// Terminal.cpp
#include "Terminal.h"

#include <termios.h>
#include <unistd.h>

#include <cstdio>
#include <string>

namespace snake {

namespace {
termios gSaved;
bool gRaw = false;
}  // namespace

Terminal::Terminal() {
    if (isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &gSaved) == 0) {
        termios raw = gSaved;
        raw.c_lflag &= ~(ICANON | ECHO);
        raw.c_cc[VMIN] = 0;
        raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &raw);
        gRaw = true;
    }
    std::fputs("\x1b[?25l\x1b[2J", stdout);  // hide cursor, clear screen
    std::fflush(stdout);
}

Terminal::~Terminal() {
    if (gRaw) tcsetattr(STDIN_FILENO, TCSANOW, &gSaved);
    std::fputs("\x1b[?25h\n", stdout);  // show cursor
    std::fflush(stdout);
}

Key Terminal::poll() {
    Key last = Key::None;
    unsigned char buf[64];
    ssize_t n;
    while ((n = read(STDIN_FILENO, buf, sizeof buf)) > 0) {
        for (ssize_t i = 0; i < n; ++i) {
            unsigned char c = buf[i];
            if (c == 27 && i + 2 < n && buf[i + 1] == '[') {
                switch (buf[i + 2]) {
                    case 'A': last = Key::Up; break;
                    case 'B': last = Key::Down; break;
                    case 'C': last = Key::Right; break;
                    case 'D': last = Key::Left; break;
                }
                i += 2;
            } else if (c == 'q' || c == 27) {
                return Key::Quit;
            } else if (c == 'w') last = Key::Up;
            else if (c == 's') last = Key::Down;
            else if (c == 'a') last = Key::Left;
            else if (c == 'd') last = Key::Right;
        }
    }
    return last;
}

void Terminal::draw(const Game& game, const std::string& status) {
    // Each cell is two characters wide so the board looks square.
    std::string out = "\x1b[H";
    const char* wall = "\x1b[90m";
    const char* reset = "\x1b[0m";
    std::string border = std::string(wall) + "+";
    for (int x = 0; x < game.width(); ++x) border += "--";
    border += std::string("+") + reset + "\n";

    std::vector<int> cell(game.cells(), 0);  // 0 empty, 1 body, 2 head, 3 apple
    for (Point p : game.body()) cell[game.index(p)] = 1;
    cell[game.index(game.head())] = 2;
    if (game.apple()) cell[game.index(*game.apple())] = 3;

    out += border;
    for (int y = 0; y < game.height(); ++y) {
        out += std::string(wall) + "|" + reset;
        for (int x = 0; x < game.width(); ++x) {
            switch (cell[y * game.width() + x]) {
                case 0: out += "  "; break;
                case 1: out += "\x1b[42m  \x1b[0m"; break;
                case 2: out += "\x1b[102m  \x1b[0m"; break;
                case 3: out += "\x1b[41m  \x1b[0m"; break;
            }
        }
        out += std::string(wall) + "|" + reset + "\n";
    }
    out += border;
    out += status + "\x1b[K\n";
    std::fputs(out.c_str(), stdout);
    std::fflush(stdout);
}

}  // namespace snake
