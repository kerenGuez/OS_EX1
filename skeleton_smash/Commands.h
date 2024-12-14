#ifndef SMASH_COMMAND_H_
#define SMASH_COMMAND_H_

#include <vector>
#include <string>
#include <list>
#include <set>
#include <map> 
#include <regex>
#include <unordered_map>

using std::string;
using std::list;
using std::set;
using std::map;
using std::unordered_map;

#define COMMAND_MAX_LENGTH (200)
#define COMMAND_MAX_ARGS (20)
#define BUF_SIZE (4096)

class Command {
    // TODO: Add your data members
public:
    const char *cmd_line;
    Command(const char *cmd_line);
    virtual ~Command();
    virtual void execute() = 0;
    //virtual void prepare();
    //virtual void cleanup();
    // TODO: Add your extra methods if needed
};

class BuiltInCommand : public Command {
public:
    BuiltInCommand(const char *cmd_line);
    virtual ~BuiltInCommand() {}
};

class ExternalCommand : public Command {
public:
    string command;
    bool is_background = false;
    string original_cmd;
    ExternalCommand(const char *cmd_line, string &command, bool is_background, string &original_cmd);
    virtual ~ExternalCommand() {}
    void execute() override;
};

// class PipeCommand : public Command {
//     // TODO: Add your data members
// public:
//     PipeCommand(const char *cmd_line);
//     virtual ~PipeCommand() {}
//     void execute() override;
// };

class PipeCommand : public Command {
public:
    string command1;
    string command2;
    bool redirect_stderr;
    PipeCommand(const std::string& cmd_line, const std::string& cmd1, const std::string& cmd2, bool redirect_stderr);
    virtual ~PipeCommand() {}
    void execute() override;
};

class RedirectionCommand : public Command {
    // TODO: Add your data members
public:
    string output_file;
    string command;
    bool append;
    RedirectionCommand(const std::string &cmd_line, const std::string &command, const std::string &output_file, bool append);
    virtual ~RedirectionCommand() {}
    void execute() override;
};

class ChangeDirCommand : public BuiltInCommand {
    char **plastPwd; // the pointer to the last working directory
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

class ChpromptCommand : public BuiltInCommand {
public:
    ChpromptCommand(const char *cmd_line);
    virtual ~ChpromptCommand() {}
    void execute() override;
};

class ShowPidCommand : public BuiltInCommand {
public:
    ShowPidCommand(const char *cmd_line);
    virtual ~ShowPidCommand() {}
    void execute() override;
};

class JobsList;

class QuitCommand : public BuiltInCommand {
    // TODO: Add your data members public:
public:
    JobsList *jobs;
    QuitCommand(const char *cmd_line, JobsList *jobs);
    virtual ~QuitCommand() {}
    void execute() override;
};


class JobsList {
public:
    class JobEntry {
    public:
        int job_id;
        pid_t pid;
        string command;
        bool isStopped;
        JobEntry(int jobId, pid_t pid,const string &cmd, bool isStopped) : job_id(jobId), pid(pid), command(cmd),
                                                                              isStopped(isStopped) {}
    };

    std::map<int, JobEntry> jobs;
private:
    int next_job_id;

    // TODO: Add your data members
public:
    JobsList();
    ~JobsList() = default;

    // TODO: Changed arguments of addJob, check if it's ok
    void addJob(pid_t pid, const std::string &command, bool isStopped);
    void printJobsList();
    void killAllJobs();
    void removeFinishedJobs();
    JobEntry *getJobById(int jobId);
    void removeJobById(int jobId);
    JobEntry *getLastJob(int *lastJobId);
    JobEntry *getLastStoppedJob(int *jobId);

    // TODO: Add extra methods or modify exisitng ones as needed
};

class JobsCommand : public BuiltInCommand {
    // TODO: Add your data members
    JobsList *jobs; // Add this member variable
public:
    JobsCommand(const char *cmd_line, JobsList *jobs);
    virtual ~JobsCommand() {}
    void execute() override;
};

class KillCommand : public BuiltInCommand {
    // TODO: Add your data members
public:
    JobsList *jobs;
    KillCommand(const char *cmd_line, JobsList *jobs);
    virtual ~KillCommand() {}
    void execute() override;
};

class ForegroundCommand : public BuiltInCommand {
    // TODO: Add your data members
public:
    JobsList *jobs;
    ForegroundCommand(const char *cmd_line, JobsList *jobs);
    virtual ~ForegroundCommand() {}
    void execute() override;
};

class ListDirCommand : public Command {
public:
    ListDirCommand(const char *cmd_line);
    virtual ~ListDirCommand() {}
    void execute() override;
private:
    struct FileEntry {
        std::string name;
        bool isDir;
    };

    void listDirectory(const std::string &path, int indent);
    static bool readEntries(const std::string &path, std::vector<FileEntry> &entries);
};

class WhoAmICommand : public Command {
public:
    WhoAmICommand(const char *cmd_line);
    virtual ~WhoAmICommand() {}
    void execute() override;
    void getUserInfo(uid_t uid, string& username, string& homeDir);
};

class NetInfo : public Command {
    // TODO: Add your data members
public:
    NetInfo(const char *cmd_line);
    virtual ~NetInfo() {
    }

    void execute() override;
};

class aliasCommand : public BuiltInCommand {
public:
    string command;
    aliasCommand(const char *cmd_line, string &command);

    virtual ~aliasCommand() {
    }

    void execute() override;
};

class unaliasCommand : public BuiltInCommand {
public:
    unaliasCommand(const char *cmd_line);

    virtual ~unaliasCommand() {
    }

    void execute() override;
};


class SmallShell {
private:
    // TODO: Add your data members
    SmallShell();
    char *plastPwd;
    unordered_map<string, string> aliases;
    std::list<std::pair<std::string, std::string>> alias_list;

public:
    string prompt;
    pid_t fg_pid;
    JobsList jobsList;
    set<string> reservedCommands = {"quit", "chprompt", "showpid", "pwd", "cd", "jobs", "fg", "alias", "unalias", "kill", "listdir", "whoami", "netinfo", }; 
    Command *CreateCommand(const char *cmd_line);

    SmallShell(SmallShell const &) = delete; // disable copy ctor
    void operator=(SmallShell const &) = delete; // disable = operator
    static SmallShell &getInstance() // make SmallShell singleton
    {
        static SmallShell instance; // Guaranteed to be destroyed.
        // Instantiated on first use.
        return instance;
    }

    ~SmallShell();

    void executeCommand(const char *cmd_line);

    // TODO: add extra methods as needed
    list<std::pair<std::string, std::string>>& getAliases();
    unordered_map<string, string>& getAliasesMap();

    bool isReservedCommand(const string &command) const;
};

#endif //SMASH_COMMAND_H_
