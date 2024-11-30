#include <unistd.h>
#include <string.h>
#include <iostream>
#include <vector>
#include <sstream>
#include <sys/wait.h>
#include <iterator>
#include <fcntl.h>
#include <algorithm>
#include <sys/stat.h>
#include "Commands.h"

using namespace std;

const std::string WHITESPACE = " \n\r\t\f\v";

string _trim(const string &s) {
    size_t start = s.find_first_not_of(WHITESPACE);
    size_t end = s.find_last_not_of(WHITESPACE);
    return (start == string::npos) ? "" : s.substr(start, end - start + 1);
}

Command::Command(const char *cmd_line) : cmd_line(cmd_line) {}

BuiltInCommand::BuiltInCommand(const char *cmd_line) : Command(cmd_line) {}

ExternalCommand::ExternalCommand(const char *cmd_line) : Command(cmd_line) {}

void ExternalCommand::execute() {
    string cmd_str = _trim(cmd_line);
    bool background = cmd_str.back() == '&';
    if (background) {
        cmd_str.pop_back();
        cmd_str = _trim(cmd_str);
    }

    pid_t pid = fork();
    if (pid == -1) {
        perror("smash error: fork failed");
        return;
    }
    if (pid == 0) {
        setpgrp();
        char *const args[] = {(char *) "/bin/bash", (char *) "-c", (char *) cmd_str.c_str(), nullptr};
        if (execv("/bin/bash", args) == -1) {
            perror("smash error: execv failed");
            exit(1);
        }
    } else {
        SmallShell &smash = SmallShell::getInstance();
        if (background) {
            smash.getJobsList().addJob(this, pid, false);
        } else {
            smash.setCurrentRunningPid(pid);
            int status;
            waitpid(pid, &status, WUNTRACED);
            smash.setCurrentRunningPid(-1);
        }
    }
}

ChangeDirCommand::ChangeDirCommand(const char *cmd_line, char **plastPwd) : BuiltInCommand(cmd_line), plastPwd(plastPwd) {}

void ChangeDirCommand::execute() {
    char cwd[4096];
    getcwd(cwd, sizeof(cwd));

    istringstream iss(cmd_line);
    vector<string> args((istream_iterator<string>(iss)), istream_iterator<string>());

    if (args.size() != 2) {
        cerr << "smash error: cd: too many or too few arguments" << endl;
        return;
    }

    if (args[1] == "-") {
        if (*plastPwd == nullptr) {
            cerr << "smash error: cd: OLDPWD not set" << endl;
            return;
        }
        if (chdir(*plastPwd) == -1) {
            perror("smash error: chdir failed");
            return;
        }
    } else {
        if (chdir(args[1].c_str()) == -1) {
            perror("smash error: chdir failed");
            return;
        }
    }
    free(*plastPwd);
    *plastPwd = strdup(cwd);
}

GetCurrDirCommand::GetCurrDirCommand(const char *cmd_line) : BuiltInCommand(cmd_line) {}

void GetCurrDirCommand::execute() {
    char cwd[4096];
    if (getcwd(cwd, sizeof(cwd)) == nullptr) {
        perror("smash error: getcwd failed");
    } else {
        cout << cwd << endl;
    }
}

ShowPidCommand::ShowPidCommand(const char *cmd_line) : BuiltInCommand(cmd_line) {}

void ShowPidCommand::execute() {
    cout << "smash pid is " << getpid() << endl;
}

ChpromptCommand::ChpromptCommand(const char *cmd_line) : BuiltInCommand(cmd_line) {}

void ChpromptCommand::execute() {
    istringstream iss(cmd_line);
    vector<string> args((istream_iterator<string>(iss)), istream_iterator<string>());
    if (args.size() > 1) {
        SmallShell::getInstance().setPrompt(args[1]);
    } else {
        SmallShell::getInstance().setPrompt("smash");
    }
}

JobsList::JobsList() {}

void JobsList::addJob(Command *cmd, pid_t pid, bool isStopped) {
    removeFinishedJobs();
    jobs.push_back(JobEntry(cmd, pid, isStopped));
}

void JobsList::removeFinishedJobs() {
    jobs.erase(remove_if(jobs.begin(), jobs.end(), [](const JobEntry &job) {
        int status;
        pid_t result = waitpid(job.pid, &status, WNOHANG);
        return result > 0;
    }), jobs.end());
}

void JobsList::printJobsList() {
    removeFinishedJobs();
    for (size_t i = 0; i < jobs.size(); ++i) {
        cout << "[" << i + 1 << "] " << jobs[i].command->getCmdLine() << " : " << jobs[i].pid << endl;
    }
}

JobsCommand::JobsCommand(const char *cmd_line, JobsList *jobs) : BuiltInCommand(cmd_line), jobs(jobs) {}

void JobsCommand::execute() {
    jobs->printJobsList();
}

KillCommand::KillCommand(const char *cmd_line, JobsList *jobs) : BuiltInCommand(cmd_line), jobs(jobs) {}

void KillCommand::execute() {
    istringstream iss(cmd_line);
    vector<string> args((istream_iterator<string>(iss)), istream_iterator<string>());
    if (args.size() != 3 || args[1][0] != '-') {
        cerr << "smash error: kill: invalid arguments" << endl;
        return;
    }
    int sig = stoi(args[1].substr(1));
    int jobId = stoi(args[2]);

    if (jobId < 1 || static_cast<size_t>(jobId) > jobs->getJobs().size()) {
        cerr << "smash error: kill: job-id " << jobId << " does not exist" << endl;
        return;
    }

    pid_t pid = jobs->getJobs()[jobId - 1].pid;
    if (kill(pid, sig) == -1) {
        perror("smash error: kill failed");
    } else {
        cout << "signal number " << sig << " was sent to pid " << pid << endl;
    }
}

QuitCommand::QuitCommand(const char *cmd_line, JobsList *jobs) : BuiltInCommand(cmd_line), jobs(jobs) {}

void QuitCommand::execute() {
    istringstream iss(cmd_line);
    vector<string> args((istream_iterator<string>(iss)), istream_iterator<string>());
    if (args.size() > 1 && args[1] == "kill") {
        jobs->removeFinishedJobs();
        for (const auto &job: jobs->getJobs()) {
            cout << job.pid << ": " << job.command->getCmdLine() << endl;
            kill(job.pid, SIGKILL);
        }
    }
    exit(0);
}

// *********** SmallShell Class Implementation *********** //
SmallShell::SmallShell() : prompt("smash"), lastPwd(nullptr), currentRunningPid(-1) {}

SmallShell::~SmallShell() {
    if (lastPwd) {
        free(lastPwd);
    }
}

void SmallShell::executeCommand(const char *cmd_line) {
    string cmd_s = _trim(string(cmd_line));
    if (cmd_s.empty()) {
        return;
    }

    Command *cmd;
    string firstWord = cmd_s.substr(0, cmd_s.find_first_of(" \n"));

    if (firstWord == "chprompt") {
        cmd = new ChpromptCommand(cmd_line);
    } else if (firstWord == "showpid") {
        cmd = new ShowPidCommand(cmd_line);
    } else if (firstWord == "pwd") {
        cmd = new GetCurrDirCommand(cmd_line);
    } else if (firstWord == "cd") {
        cmd = new ChangeDirCommand(cmd_line, &lastPwd);
    } else if (firstWord == "jobs") {
        cmd = new JobsCommand(cmd_line, &jobsList);
    } else if (firstWord == "kill") {
        cmd = new KillCommand(cmd_line, &jobsList);
    } else if (firstWord == "quit") {
        cmd = new QuitCommand(cmd_line, &jobsList);
    } else {
        cmd = new ExternalCommand(cmd_line);
    }

    cmd->execute();
    delete cmd;
}
