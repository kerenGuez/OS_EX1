#include <iostream>
#include <signal.h>
#include "signals.h"
#include "Commands.h"

using namespace std;

void ctrlCHandler(int sig_num) {
    SmallShell &smash = SmallShell::getInstance();
    if (smash.getCurrentRunningPid() != -1) {
        if (kill(smash.getCurrentRunningPid(), SIGINT) == -1) {
            perror("smash error: kill failed");
        } else {
            cout << "smash: process " << smash.getCurrentRunningPid() << " was killed" << endl;
        }
    }
}

void ctrlZHandler(int sig_num) {
    SmallShell &smash = SmallShell::getInstance();
    if (smash.getCurrentRunningPid() != -1) {
        if (kill(smash.getCurrentRunningPid(), SIGTSTP) == -1) {
            perror("smash error: kill failed");
        } else {
            cout << "smash: process " << smash.getCurrentRunningPid() << " was stopped" << endl;
            smash.getJobsList().addJob(nullptr, smash.getCurrentRunningPid(), true);
            smash.setCurrentRunningPid(-1);
        }
    }
}
