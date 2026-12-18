#include "game/Game.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <atomic>

namespace {

std::atomic<bool> gRunning{true};

BOOL WINAPI consoleCtrlHandler(DWORD signal) {
    if (signal == CTRL_C_EVENT || signal == CTRL_BREAK_EVENT || signal == CTRL_CLOSE_EVENT) {
        gRunning.store(false);
        return TRUE;
    }
    return FALSE;
}

} // namespace

int main() {
    SetConsoleCtrlHandler(consoleCtrlHandler, TRUE);

    bombastic::Game game;
    if (!game.init()) {
        return 1;
    }

    game.run(gRunning);
    game.shutdown();
    return 0;
}