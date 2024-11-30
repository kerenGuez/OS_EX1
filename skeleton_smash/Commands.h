#ifndef COMMANDS_H_
#define COMMANDS_H_

#include <vector>
#include <string>
#include <unistd.h>

#define COMMAND_ARGS_MAX_LENGTH (200)
#define COMMAND_MAX_ARGS (20)

class Command {
protected:
    const std::string cmd_line;

public:
    Command(const char *cmd_line);
    virtual ~Command() {}
    virtual void execute() = 0;

    const std::string &getCmdLine() const { return cmd_line; } // Public getter for cmd_line
};

class BuiltInCommand : public Command {
public:
    BuiltInCommand(const char *cmd_line);
    virtual ~BuiltInCommand() {}
};

class ExternalCommand : public Command {
public:
    ExternalCommand(const char *cmd_line);
    virtual ~ExternalCommand() {}
    void execute() override;
};

class ChangeDirCommand : public BuiltInCommand {
    char **plastPwd;

public:
    ChangeDirCommand(const char *cmd_line, char **plastPwd);
    virtual ~ChangeDirCommand() {}
    void execute() override;
};

class GetCurrDirCommand : public BuiltInCommand {
public:
    GetCurrDirCommand(const char *cmd_line);
    virtual ~GetCurrDirCommand() {}
    void execute() override;
};

class ShowPidCommand : public BuiltInCommand {
public:
    ShowPidCommand(const char *cmd_line);
    virtual ~ShowPidCommand() {}
    void execute() override;
};

class ChpromptCommand : public BuiltInCommand {
public:
    ChpromptCommand(const char *cmd_line);
    virtual ~ChpromptCommand() {}
    void execute() override;
};

class JobsList {
public:
    class JobEntry {
    public:
        Command *command;
        pid_t pid;
        bool isStopped;

        JobEntry(Command *command, pid_t pid, bool isStopped) :
                command(command), pid(pid), isStopped(isStopped) {}
    };

private:
    std::vector<JobEntry> jobs;

public:
    JobsList();
    void addJob(Command *cmd, pid_t pid, bool isStopped);
    void removeFinishedJobs();
    void printJobsList();
    std::vector<JobEntry> &getJobs() { return jobs; }
};

class JobsCommand : public BuiltInCommand {
    JobsList *jobs;

public:
    JobsCommand(const char *cmd_line, JobsList *jobs);
    virtual ~JobsCommand() {}
    void execute() override;
};

class KillCommand : public BuiltInCommand {
    JobsList *jobs;

public:
    KillCommand(const char *cmd_line, JobsList *jobs);
    virtual ~KillCommand() {}
    void execute() override;
};

class QuitCommand : public BuiltInCommand {
    JobsList *jobs;

public:
    QuitCommand(const char *cmd_line, JobsList *jobs);
    virtual ~QuitCommand() {}
    void execute() override;
};

class SmallShell {
private:
    std::string prompt;
    char *lastPwd;
    pid_t currentRunningPid;
    JobsList jobsList;

    SmallShell();

public:
    static SmallShell &getInstance() {
        static SmallShell instance;
        return instance;
    }

    ~SmallShell();
    void executeCommand(const char *cmd_line);
    void setPrompt(const std::string &new_prompt) { prompt = new_prompt; }
    std::string getPrompt() const { return prompt; } // Added getPrompt() method
    JobsList &getJobsList() { return jobsList; }
    void setCurrentRunningPid(pid_t pid) { currentRunningPid = pid; }
    pid_t getCurrentRunningPid() const { return currentRunningPid; }
};

#endif
