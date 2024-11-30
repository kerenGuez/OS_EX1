#include <iostream>
#include <signal.h>
#include "Commands.h"
#include "signals.h"

using namespace std;

int main(int argc, char *argv[]) {
    struct sigaction sa;
    sa.sa_handler = ctrlCHandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    if (sigaction(SIGINT, &sa, nullptr) == -1) {
        perror("smash error: sigaction failed");
    }

    sa.sa_handler = ctrlZHandler;
    if (sigaction(SIGTSTP, &sa, nullptr) == -1) {
        perror("smash error: sigaction failed");
    }

    SmallShell &smash = SmallShell::getInstance();

    while (true) {
        std::cout << smash.getPrompt() << "> ";
        std::string cmd_line;
        std::getline(std::cin, cmd_line);
        smash.executeCommand(cmd_line.c_str());
    }

    return 0;
}
