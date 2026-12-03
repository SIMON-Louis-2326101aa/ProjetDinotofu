#ifndef TERMINALHANDOFF_HPP
#define TERMINALHANDOFF_HPP

#include <string>

namespace TerminalHandoff
{
    inline constexpr int kSwitchToTerminalExitCode = 42;

    bool isLaunchedByLauncher();
    std::string findTerminalExecutable();
    void requestSwitchToTerminal();
    int performStandaloneHandoff(int argc, char* argv[]);
}

#endif
