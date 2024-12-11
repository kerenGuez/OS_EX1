#include <unistd.h>
#include <fcntl.h>
#include <cstring>
#include <iostream>
#include <vector>
#include <sstream>
#include <sys/wait.h>
#include "Commands.h"
#include <algorithm>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <net/if.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <cstring>
#include <cerrno>
using namespace std;

const std::string WHITESPACE = " \n\r\t\f\v";

#if 0
#define FUNC_ENTRY()  \
  cout << __PRETTY_FUNCTION__ << " --> " << endl;

#define FUNC_EXIT()  \
  cout << __PRETTY_FUNCTION__ << " <-- " << endl;
#else
#define FUNC_ENTRY()
#define FUNC_EXIT()
#endif

/**
formatting functions given by course instructors
*/
void cleanupArgs(char* args[], int args_count) {
    for (int i = 0; i < args_count; ++i) {
        free(args[i]);
    }
}

string _ltrim(const std::string &s) {
    size_t start = s.find_first_not_of(WHITESPACE);
    return (start == std::string::npos) ? "" : s.substr(start);
}

string _rtrim(const std::string &s) {
    size_t end = s.find_last_not_of(WHITESPACE);
    return (end == std::string::npos) ? "" : s.substr(0, end + 1);
}

string _trim(const std::string &s) {
    return _rtrim(_ltrim(s));
}

int _parseCommandLine(const char *cmd_line, char **args) {
    FUNC_ENTRY()
    int i = 0;
    std::istringstream iss(_trim(string(cmd_line)).c_str());
    for (std::string s; iss >> s;) {
        args[i] = (char *) malloc(s.length() + 1);
        memset(args[i], 0, s.length() + 1);
        strcpy(args[i], s.c_str());
        args[++i] = NULL;
    }
    return i;

    FUNC_EXIT()
}

bool _isBackgroundComamnd(const char *cmd_line) {
    const string str(cmd_line);
    return str[str.find_last_not_of(WHITESPACE)] == '&';
}

void _removeBackgroundSign(char *cmd_line) {
    const string str(cmd_line);
    // find last character other than spaces
    unsigned int idx = str.find_last_not_of(WHITESPACE);
    // if all characters are spaces then return
    if (idx == string::npos) {
        return;
    }
    // if the command line does not end with & then return
    if (cmd_line[idx] != '&') {
        return;
    }
    // replace the & (background sign) with space and then remove all tailing spaces.
    cmd_line[idx] = ' ';
    // truncate the command line string up to the last non-space character
    cmd_line[str.find_last_not_of(WHITESPACE, idx) + 1] = 0;
}

// TODO: Add your implementation for classes in Commands.h 

/**
 * Small Shell (Smash) implementation
 */
SmallShell::SmallShell() : plastPwd(nullptr), prompt("smash"), fg_pid(-1) {}

SmallShell::~SmallShell() {
    if (plastPwd) {
        free(plastPwd);
    }
}

//Creates and returns a pointer to Command class which matches the given command line (cmd_line)
Command *SmallShell::CreateCommand(const char *cmd_line) {
    string cmd_s = _trim(string(cmd_line));
    if (cmd_s.empty()) {
        return nullptr; // Return nullptr for empty commands
    }
    std::string original_cmd_line(cmd_line);
    bool is_background = _isBackgroundComamnd(cmd_line);
    if (is_background) {
        _removeBackgroundSign(const_cast<char*>(cmd_line));
        _removeBackgroundSign(const_cast<char*>(cmd_s.c_str()));
    }
    string firstWord = cmd_s.substr(0, cmd_s.find_first_of(" \n"));
    firstWord = _trim(firstWord);

    // Check if the command matches an alias
    SmallShell& smash = SmallShell::getInstance();
    auto& aliases = smash.getAliases();
    auto aliasIter = aliases.find(firstWord);
    if (aliasIter != aliases.end()) {
        // Expand the alias
        std::cout << "found alias " << firstWord << std::endl;
        std::string expanded_cmd = aliasIter->second + cmd_s.substr(firstWord.size());;
        cmd_s = _trim(expanded_cmd);
        std::cout << "cmd_s " << cmd_s << std::endl;
        firstWord = cmd_s.substr(0, cmd_s.find_first_of(" \n")); // Update firstWord
        cmd_line = cmd_s.c_str(); // Update cmd_line
        std::cout << "new first word " << firstWord << std::endl;
        std::cout << "new command line " << cmd_line << std::endl;
    }

    // // Check for pipe commands
    // size_t pipe_pos = cmd_s.find("|&");
    // if (pipe_pos == string::npos) {
    //     pipe_pos = cmd_s.find('|');
    // }
    // if (pipe_pos != string::npos) {
    //     // Detected a pipe command
    //     std::cout << "pipe command line " << cmd_line << std::endl;
    //     std::cout << "pipe command line string " << cmd_s << std::endl;
    //     return new PipeCommand(cmd_line);
    // }

    // Check for pipe commands
    size_t pipe_pos = cmd_s.find("|&");
    bool redirect_stderr = false;
    if (pipe_pos == string::npos) {
        // we didn't find "|&"
        pipe_pos = cmd_s.find('|');
    } else {
        redirect_stderr = true;
    }

    if (pipe_pos != string::npos) {
        // Detected a pipe command
        std::cout << "pipe command line: " << cmd_line << std::endl;
        std::cout << "pipe command line string: " << cmd_s << std::endl;
        
        // Split the command into two parts
        std::string command1 = _trim(cmd_s.substr(0, pipe_pos));
        std::string command2 = _trim(cmd_s.substr(pipe_pos + (redirect_stderr ? 2 : 1)));
        
        std::cout << "command1: [" << command1 << "]" << std::endl;
        std::cout << "command2: [" << command2 << "]" << std::endl;
        
        return new PipeCommand(cmd_line, command1, command2, redirect_stderr);
    }

    // Check for redirection
    size_t redir_pos = cmd_s.find('>');
    if (redir_pos != string::npos) {
        bool append = (cmd_s[redir_pos + 1] == '>');
        auto command = _trim(cmd_s.substr(0, redir_pos));
        string output_file = _trim(cmd_s.substr(redir_pos + (append ? 2 : 1)));
        return new RedirectionCommand(cmd_line, command, output_file, append);
    }

    if (firstWord == "jobs") {
        return new JobsCommand(cmd_line, &jobsList);
    }
    else if (firstWord == "fg") {
        return new ForegroundCommand(cmd_line, &jobsList);
    }
    else if (firstWord == "quit") {
        return new QuitCommand(cmd_line, &jobsList);
    }
    else if (firstWord == "kill") {
        return new KillCommand(cmd_line, &jobsList);
    }
    else if (firstWord == "chprompt") {
        return new ChpromptCommand(cmd_line);
    }
    else if (firstWord == "showpid") {
        return new ShowPidCommand(cmd_line);
    }
    else if (firstWord == "pwd") {
        return new GetCurrDirCommand(cmd_line);
    }
    else if (firstWord == "listdir") {
        return new ListDirCommand(cmd_line);
    }
    else if (firstWord == "cd") {
        return new ChangeDirCommand(cmd_line, &plastPwd);
    }
    else if (firstWord == "alias") {
        return new aliasCommand(cmd_line);
    }
    else if (firstWord == "unalias") {
        return new unaliasCommand(cmd_line);
    }
    else if (firstWord == "whoami") {
        return new WhoAmICommand(cmd_line);
    }
     else if (firstWord == "netinfo") {
        return new NetInfo(cmd_line);
    }
    // If not a built-in command, treat it as an external command
    return new ExternalCommand(cmd_line, is_background, original_cmd_line);
}

void SmallShell::executeCommand(const char *cmd_line) {
    // TODO: Add your implementation here
    Command *cmd = CreateCommand(cmd_line);
    if (cmd) {
        cmd->execute();
        delete cmd;
    }
    // Please note that you must fork smash process for some commands (e.g., external commands....)
}

map<string, string>& SmallShell::getAliases() {
    return aliases;
}

bool SmallShell::isReservedCommand(const string &command) const {
    return reservedCommands.find(command) != reservedCommands.end();
}

/**
 * command class implementation
 */
Command::~Command() = default;
Command::Command(const char *cmd_line) : cmd_line(cmd_line){}

/**
 * built in commands
 */
BuiltInCommand::BuiltInCommand(const char *cmd_line) : Command(cmd_line){}
JobsCommand::JobsCommand(const char *cmd_line, JobsList *jobs) : BuiltInCommand(cmd_line), jobs(jobs){}
ForegroundCommand::ForegroundCommand(const char *cmd_line, JobsList *jobs) : BuiltInCommand(cmd_line), jobs(jobs) {}
QuitCommand::QuitCommand(const char *cmd_line, JobsList *jobs) : BuiltInCommand(cmd_line), jobs(jobs) {}
KillCommand::KillCommand(const char *cmd_line, JobsList *jobs) : BuiltInCommand(cmd_line), jobs(jobs) {}
ChpromptCommand::ChpromptCommand(const char *cmd_line) : BuiltInCommand(cmd_line) {}
ShowPidCommand::ShowPidCommand(const char *cmd_line) : BuiltInCommand(cmd_line) {}
GetCurrDirCommand::GetCurrDirCommand(const char *cmd_line) : BuiltInCommand(cmd_line) {}
ChangeDirCommand::ChangeDirCommand(const char *cmd_line, char **plastPwd)
    : BuiltInCommand(cmd_line), plastPwd(plastPwd) {}
aliasCommand::aliasCommand(const char *cmd_line) : BuiltInCommand(cmd_line) {}
unaliasCommand::unaliasCommand(const char *cmd_line) : BuiltInCommand(cmd_line) {}

// chprompt command (built in command)
void ChpromptCommand::execute() {
    char* args[COMMAND_MAX_ARGS];
    int args_count = _parseCommandLine(cmd_line, args);

    SmallShell& smash = SmallShell::getInstance();
    if (args_count == 1) {
        smash.prompt = "smash";
    } else {
        smash.prompt = args[1];
    }

    cleanupArgs(args, args_count);
}

// show pid command (built in command)
void ShowPidCommand::execute() {
    SmallShell::getInstance();
    std::cout << "smash pid is " << getpid() << std::endl;
}

// pwd command (built in command)
void GetCurrDirCommand::execute() {
    char cwd[COMMAND_MAX_LENGTH];
    auto pwd_result = getcwd(cwd, sizeof(cwd));
    if (pwd_result != nullptr) {
        std::cout << pwd_result << std::endl;
    } else {
        perror("smash error: getcwd failed");
    }
}

// cd command (built in command)
void ChangeDirCommand::execute() {
    char* args[COMMAND_MAX_ARGS];
    int args_count = _parseCommandLine(cmd_line, args);

    if (args_count == 1) {
        // No argument provided; no impact
        cleanupArgs(args, args_count);
        return;
    }

    if (args_count > 2) {
        // Too many arguments error
        std::cerr << "smash error: cd: too many arguments" << std::endl;
        cleanupArgs(args, args_count);
        return;
    }

    std::string path(args[1]);

    if (path == "-") {
        if (*plastPwd == nullptr) {
            // OLDPWD not set error
            std::cerr << "smash error: cd: OLDPWD not set" << std::endl;
            cleanupArgs(args, args_count);
            return;
        }
        path = *plastPwd;
    }

    // Store the current working directory
    char current_directory[COMMAND_MAX_LENGTH];
    if (!getcwd(current_directory, sizeof(current_directory))) {
        perror("smash error: getcwd failed");
        cleanupArgs(args, args_count);
        return;
    }

    // Attempt to change the directory
    if (chdir(path.c_str()) == -1) {
        perror("smash error: chdir failed");
        cleanupArgs(args, args_count);
        return;
    }

    // Update the last working directory
    if (*plastPwd) {
        free(*plastPwd);
    }
    *plastPwd = strdup(current_directory);

    cleanupArgs(args, args_count);
}

// jobs command (built in command)
void JobsCommand::execute()
{
    this->jobs->printJobsList();
}

// fg command (built in command)
void ForegroundCommand::execute() {
    jobs->removeFinishedJobs();
    char* args[COMMAND_MAX_ARGS];
    int args_count = _parseCommandLine(cmd_line, args);

    if (args_count > 2) {
        std::cerr << "smash error: fg: invalid arguments" << std::endl;
        cleanupArgs(args, args_count);
        return;
    }

    JobsList::JobEntry* job = nullptr;
    int job_id = 0;

    if (args_count == 1) {
        job = jobs->getLastJob(&job_id);
        if (!job) {
            std::cerr << "smash error: fg: jobs list is empty" << std::endl;
            cleanupArgs(args, args_count);
            return;
        }
    } else {
        std::string jobIdStr(args[1]);
        if (!std::all_of(jobIdStr.begin(), jobIdStr.end(), ::isdigit)) {
            std::cerr << "smash error: fg: invalid arguments" << std::endl;
            cleanupArgs(args, args_count);
            return;
        }
        job_id = std::stoi(jobIdStr);
        job = jobs->getJobById(job_id);
        if (!job) {
            std::cerr << "smash error: fg: job-id " << job_id << " does not exist" << std::endl;
            cleanupArgs(args, args_count);
            return;
        }
    }

    if (job->isStopped) {
        if (kill(job->pid, SIGCONT) == -1) {
            perror("smash error: SIGCONT failed");
            cleanupArgs(args, args_count);
            return;
        }
        job->isStopped = false;
    }

    SmallShell& smash = SmallShell::getInstance();
    smash.fg_pid = job->pid;

    std::cout << job->command << " " << job->pid << std::endl;
    int status;
    if (waitpid(job->pid, &status, WUNTRACED) == -1) {
        perror("smash error: waitpid failed");
    }

    if (WIFEXITED(status) || WIFSIGNALED(status)) {
        jobs->removeJobById(job_id);
    } else if (WIFSTOPPED(status)) {
        job->isStopped = true;
    }

    smash.fg_pid = -1;
    cleanupArgs(args, args_count);
}

// quit command (built in command)
void QuitCommand::execute() {
    char* args[COMMAND_MAX_ARGS];
    int args_count = _parseCommandLine(cmd_line, args);

    if (args_count > 1 && strcmp(args[1], "kill") == 0) {
        jobs->killAllJobs();
    }

    cleanupArgs(args, args_count);
    exit(0);
}

// kill command (built in command)
void KillCommand::execute() {
    jobs->removeFinishedJobs();
    SmallShell& smash = SmallShell::getInstance();
    auto smash_pid = smash.fg_pid;
    char* args[COMMAND_MAX_ARGS];
    int args_count = _parseCommandLine(cmd_line, args);

    if (args_count != 3 || args[1][0] != '-') {
        std::cerr << "smash error: kill: invalid arguments" << std::endl;
        cleanupArgs(args, args_count);
        return;
    }

    int signum;
    try {
        signum = std::stoi(args[1] + 1); // Skip the '-' character
    } catch (const std::invalid_argument& e) {
        std::cerr << "smash error: kill: invalid arguments" << std::endl;
        cleanupArgs(args, args_count);
        return;
    }

    string job_id_str(args[2]);
    if (!std::all_of(job_id_str.begin(), job_id_str.end(), ::isdigit)) {
        std::cerr << "smash error: kill: invalid arguments" << std::endl;
        cleanupArgs(args, args_count);
        return;
    }
    int job_id = std::stoi(job_id_str);

    JobsList::JobEntry* job = jobs->getJobById(job_id);
    if (!job) {
        std::cerr << "smash error: kill: job-id " << job_id << " does not exist" << std::endl;
        cleanupArgs(args, args_count);
        return;
    }

    if (kill(job->pid, signum) == -1) {
        perror("smash error: kill failed");
        cleanupArgs(args, args_count);
        return;
    }

    if (job->pid == smash_pid) {
        smash.fg_pid = -1;
    }
    std::cout << "signal number " << signum << " was sent to pid " << job->pid << std::endl;
    cleanupArgs(args, args_count);
}

// alias command (built in command)
void aliasCommand::execute() {
    SmallShell& smash = SmallShell::getInstance();
    auto& aliases = smash.getAliases();

    // Regex to validate the alias format
    std::regex alias_regex("^alias ([a-zA-Z0-9_]+)='([^']*)'$");
    std::smatch match;

    char* args[COMMAND_MAX_ARGS];
    int args_count = _parseCommandLine(cmd_line, args);

    if (args_count == 1) {
        // No arguments provided; list all aliases
        for (const auto& entry : aliases) {
            std::cout << entry.first << "='" << entry.second << "'" << std::endl;
        }
        cleanupArgs(args, args_count);
        return;
    }

    string input = string(cmd_line);
    if (std::regex_match(input, match, alias_regex)) {
        string name = match[1];    // Extract the alias name
        string command = match[2]; // Extract the aliased command

        // Check if name is a reserved keyword or existing alias
        if (aliases.find(name) != aliases.end() || smash.isReservedCommand(name)) {
            std::cerr << "smash error: alias: " << name << " already exists or is a reserved command" << std::endl;
            cleanupArgs(args, args_count);
            return;
        }

        // Add the alias
        aliases[name] = command;
    } else {
        // Invalid syntax
        std::cerr << "smash error: alias: invalid alias format" << std::endl;
    }

    cleanupArgs(args, args_count);
}

// unalias command (built in command)
void unaliasCommand::execute() {
    SmallShell& smash = SmallShell::getInstance();
    auto& aliases = smash.getAliases();

    char *args[COMMAND_MAX_ARGS];
    int args_count = _parseCommandLine(cmd_line, args);

    // Error handling: no arguments provided
    if (args_count == 1) {
        std::cerr << "smash error: unalias: not enough arguments" << std::endl;
        cleanupArgs(args, args_count);
        return;
    }

    // Iterate through the provided alias names
    for (int i = 1; i < args_count; i++) {
        string alias_name(args[i]);

        // Check if the alias exists
        if (aliases.find(alias_name) == aliases.end()) {
            std::cerr << "smash error: unalias: " << alias_name << " alias does not exist" << std::endl;
            cleanupArgs(args, args_count);
            return;
        }

        // Remove the alias
        aliases.erase(alias_name);
    }

    cleanupArgs(args, args_count);
}

/**
 * External commands implementation
 */
ExternalCommand::ExternalCommand(const char *cmd_line, bool is_background, string &original) : Command(cmd_line), is_background(is_background), original_cmd(original) {}

void ExternalCommand::execute() {
    char *args[COMMAND_MAX_ARGS];
    int arg_count = _parseCommandLine(cmd_line, args);

    pid_t pid = fork();
    if (pid == -1) {
        perror("smash error: fork failed");
        cleanupArgs(args, arg_count);
    }

    if (pid == 0) {
        // Child process
        setpgrp();
        if (strchr(cmd_line, '*') || strchr(cmd_line, '?')) {
            // Complex command
            char *bash_args[] = {(char *)"/bin/bash", (char *)"-c", (char *)cmd_line, nullptr};
            execv("/bin/bash", bash_args);
        } else {
            // Simple command
            execvp(args[0], args);
        }
        perror("smash error: exec failed");
        exit(1);
    } else {
        // Parent process
        if (!is_background) {
            SmallShell& smash = SmallShell::getInstance();
            smash.fg_pid = pid;
            waitpid(pid, nullptr, 0);
            smash.fg_pid = -1;
        } else {
            SmallShell::getInstance().jobsList.addJob(pid, original_cmd, false);
        }
    }
}

/**
 * special commands implementation
 */
RedirectionCommand::RedirectionCommand(const std::string &cmd_line, const std::string &command, const std::string &output_file, bool append)
        : Command(cmd_line.c_str()), output_file(output_file), command(command), append(append) {}
ListDirCommand::ListDirCommand(const char* cmd_line) : Command(cmd_line) {}
WhoAmICommand::WhoAmICommand(const char *cmd_line) : Command(cmd_line) {}
PipeCommand::PipeCommand(const std::string& cmd_line, const std::string& cmd1, const std::string& cmd2, bool redirect_stderr) : Command(cmd_line.c_str()), command1(cmd1), command2(cmd2), redirect_stderr(redirect_stderr) {}
NetInfo::NetInfo(const char *cmd_line) : Command(cmd_line) {}

void WhoAmICommand::execute() {
    uid_t uid = geteuid(); // Get the effective user ID
    std::string username, homeDir;

    // Get username and home directory using syscalls
    getUserInfo(uid, username, homeDir);

    // Print the result
    std::cout << username << " " << homeDir << std::endl;
}

void WhoAmICommand::getUserInfo(uid_t uid, std::string &username, std::string &homeDir) {
    int fd = open("/etc/passwd", O_RDONLY);
    if (fd == -1) {
        perror("smash error: open failed");
        return;
    }
    char buffer[4096];
    ssize_t bytesRead = 0;
    string leftover;

    while ((bytesRead = read(fd, buffer, sizeof(buffer))) > 0) {
        string chunk(buffer, bytesRead);
        leftover += chunk;

        size_t lineEnd = 0;
        while ((lineEnd = leftover.find('\n')) != std::string::npos) {
            std::string line = leftover.substr(0, lineEnd);
            leftover = leftover.substr(lineEnd + 1);

            std::string user, uidStr, home;
            size_t field = 0, start = 0;
            uid_t entryUid = -1;

            for (size_t i = 0; i <= line.size(); ++i) {
                if (i == line.size() || line[i] == ':') {
                    std::string fieldValue = line.substr(start, i - start);
                    start = i + 1;

                    switch (field++) {
                        case 0:
                            user = fieldValue; // Username
                            break;
                        case 2:
                            uidStr = fieldValue; // UID
                            entryUid = std::stoi(uidStr);
                            break;
                        case 5:
                            home = fieldValue; // Home directory
                            break;
                    }
                }
            }

            if (entryUid == uid) {
                username = user;
                homeDir = home;
                if (close(fd) == -1) {
                    perror("smash error: close failed");
                }
                fd = -1; // Prevent double close
                return;
            }
        }
    }

    if (bytesRead == -1) {
        perror("smash error: read failed");
    }

    if (fd != -1) { // Only close if not already closed
        if (close(fd) == -1) {
            perror("smash error: close failed");
        }
        fd = -1;
    }
}

// void PipeCommand::execute() {
//     // Determine the type of pipe and split the command
//     std::cout << "before command line in PipeCommand: " << cmd_line << std::endl;

//     string cmd = string(cmd_line);

//     std::cout << "Full command line in PipeCommand: " << cmd << std::endl;

//     size_t pipe_pos = cmd.find("|&");
//     bool redirect_stderr = false;

//     if (pipe_pos == string::npos) {
//         pipe_pos = cmd.find('|');
//     } else {
//         redirect_stderr = true;
//     }

//     string command1 = _trim(cmd.substr(0, pipe_pos));
//     string command2 = _trim(cmd.substr(pipe_pos + (redirect_stderr ? 2 : 1)));

//     std::cout << "command1 " << command1 << std::endl;
//     std::cout << "command2 " << command2 << std::endl;

//     // Create a pipe
//     int pipe_fd[2];
//     if (pipe(pipe_fd) == -1) {
//         perror("smash error: pipe failed");
//         return;
//     }
//     SmallShell& smash = SmallShell::getInstance();

//     pid_t pid1 = fork();
//     if (pid1 == -1) {
//         perror("smash error: fork failed");
//         return;
//     }

//     if (pid1 == 0) {
//         // Child process 1 (command1)
//         setpgrp();
//         if (close(pipe_fd[0]) == -1) { // Close unused read end
//             perror("smash error: close failed");
//             exit(1); // Exit child process
//         }
//         if (dup2(pipe_fd[1], redirect_stderr ? STDERR_FILENO : STDOUT_FILENO) == -1) {
//             perror("smash error: dup2 failed");
//             exit(1); // Exit child process
//         }

//         if (close(pipe_fd[1]) == -1) { // Close write end after redirecting
//             perror("smash error: close failed");
//             exit(1); // Exit child process
//         }

//         // Execute command1 using CreateCommand
//         Command* cmd1 = smash.CreateCommand(command1.c_str());
//         if (cmd1) {
//             cmd1->execute();
//             delete cmd1;
//             exit(0); // Exit child process
//         }
//         exit(1);
//     }

//     pid_t pid2 = fork();
//     if (pid2 == -1) {
//         perror("smash error: fork failed");
//         return;
//     }

//     if (pid2 == 0) {
//         // Child process 2 (command2)
//         setpgrp();
//         if (close(pipe_fd[1]) == -1) { // Close unused write end
//             perror("smash error: close failed");
//             exit(1); // Exit child process
//         }
//         if (dup2(pipe_fd[0], STDIN_FILENO) == -1) { // Redirect stdin to pipe
//             perror("smash error: dup2 failed");
//             exit(1); // Exit child process
//         }

//         if (close(pipe_fd[0]) == -1) { // Close read end after redirecting
//             perror("smash error: close failed");
//             exit(1); // Exit child process
//         }

//           // Execute command1 using CreateCommand
//         Command* cmd2 = smash.CreateCommand(command2.c_str());
//         if (cmd2) {
//             cmd2->execute();
//             delete cmd2;
//             exit(1); // Exit child process
//         }
//         exit(0); // Exit child process 
//     }

//     // Parent process
//     if (close(pipe_fd[0]) == -1) { // Close read end
//         perror("smash error: close failed");
//     }

//     if (close(pipe_fd[1]) == -1) { // Close write end
//         perror("smash error: close failed");
//     }

//     waitpid(pid1, nullptr, 0); // Wait for command1
//     waitpid(pid2, nullptr, 0); // Wait for command2

// }

void PipeCommand::execute() {
    // Determine the type of pipe and split the command
    std::cout << "Executing PipeCommand: [" << command1 << "] | [" << command2 << "]" << std::endl;

    // Create a pipe
    int pipe_fd[2];
    if (pipe(pipe_fd) == -1) {
        perror("smash error: pipe failed");
        return;
    }
    SmallShell& smash = SmallShell::getInstance();

    pid_t pid1 = fork();
    if (pid1 == -1) {
        perror("smash error: fork failed");
        return;
    }

    if (pid1 == 0) {
        // Child process 1 (command1)
        setpgrp();
        if (close(pipe_fd[0]) == -1) { // Close unused read end
            perror("smash error: close failed");
            exit(1); // Exit child process
        }
        if (dup2(pipe_fd[1], redirect_stderr ? STDERR_FILENO : STDOUT_FILENO) == -1) {
            perror("smash error: dup2 failed");
            exit(1); // Exit child process
        }

        if (close(pipe_fd[1]) == -1) { // Close write end after redirecting
            perror("smash error: close failed");
            exit(1); // Exit child process
        }

        // Execute command1 using CreateCommand
        Command* cmd1 = smash.CreateCommand(command1.c_str());
        if (cmd1) {
            cmd1->execute();
            delete cmd1;
            exit(0); // Exit child process
        }
        exit(1);
    }

    pid_t pid2 = fork();
    if (pid2 == -1) {
        perror("smash error: fork failed");
        return;
    }

    if (pid2 == 0) {
        // Child process 2 (command2)
        setpgrp();
        if (close(pipe_fd[1]) == -1) { // Close unused write end
            perror("smash error: close failed");
            exit(1); // Exit child process
        }
        if (dup2(pipe_fd[0], STDIN_FILENO) == -1) { // Redirect stdin to pipe
            perror("smash error: dup2 failed");
            exit(1); // Exit child process
        }

        if (close(pipe_fd[0]) == -1) { // Close read end after redirecting
            perror("smash error: close failed");
            exit(1); // Exit child process
        }

          // Execute command1 using CreateCommand
        Command* cmd2 = smash.CreateCommand(command2.c_str());
        if (cmd2) {
            cmd2->execute();
            delete cmd2;
            exit(1); // Exit child process
        }
        exit(0); // Exit child process 
    }

    // Parent process
    if (close(pipe_fd[0]) == -1) { // Close read end
        perror("smash error: close failed");
    }

    if (close(pipe_fd[1]) == -1) { // Close write end
        perror("smash error: close failed");
    }

    waitpid(pid1, nullptr, 0); // Wait for command1
    waitpid(pid2, nullptr, 0); // Wait for command2

}

void ListDirCommand::execute() {
    char* args[COMMAND_MAX_ARGS];
    int args_count = _parseCommandLine(cmd_line, args);
    if (args_count > 2) {
        std::cerr << "smash error: listdir: too many arguments" << std::endl;
        cleanupArgs(args, args_count);
        return;
    }
    std::string path = (args_count == 1) ? "." : args[1];
    listDirectory(path, 0);
    cleanupArgs(args, args_count);
}

void ListDirCommand::listDirectory(const string &path, int indent) {
    std::vector<FileEntry> entries;
    if (!readEntries(path, entries)) return;

    std::sort(entries.begin(), entries.end(), [](const FileEntry &a, const FileEntry &b) {
        if (a.isDir != b.isDir) return a.isDir > b.isDir;
        return a.name < b.name;
    });

    for (auto &e : entries) {
        for (int i = 0; i < indent; i++) std::cout << "\t";
        std::cout << e.name << "\n";
        if (e.isDir) listDirectory(path + "/" + e.name, indent + 1);
    }
}

bool ListDirCommand::readEntries(const std::string &path, std::vector<FileEntry> &entries) {
    int fd = open(path.c_str(), O_RDONLY | O_DIRECTORY);
    if (fd < 0) {
        perror("smash error: open failed");
        return false;
    }

    char buf[4096];
    for (;;) {
        long nread = syscall(SYS_getdents, fd, buf, sizeof(buf));
        if (nread < 0) {
            perror("smash error: getdents failed");
            close(fd);
            return false;
        }
        if (nread == 0) break;

        for (long bpos = 0; bpos < nread;) {
            struct linux_dirent {
                unsigned long  d_ino;
                unsigned long  d_off;
                unsigned short d_reclen;
                char           d_name[];
            };
            auto* d = (linux_dirent*)(buf + bpos);
            std::string name(d->d_name);
            if (name != "." && name != "..") {
                struct stat st;
                if (stat((path + "/" + name).c_str(), &st) != 0) {
                    perror("smash error: stat failed");
                } else {
                    entries.push_back({name, S_ISDIR(st.st_mode)});
                }
            }
            bpos += d->d_reclen;
        }
    }

    if (close(fd) != 0) {
        perror("smash error: close failed");
        return false;
    }
    return true;
}

void RedirectionCommand::execute() {
    string run_command = string(this->command);
    string out_file = string(this->output_file);
    int stdout_fd = dup(STDOUT_FILENO);
    if (stdout_fd == -1) {
        perror("smash error: dup failed");
        return;
    }

    int flags = O_WRONLY | O_CREAT | (append ? O_APPEND : O_TRUNC);
    int fd = open(out_file.c_str(), flags, 0644);
    if (fd == -1) {
        perror("smash error: open failed");
        return;
    }

    if (dup2(fd, STDOUT_FILENO) == -1) {
        perror("smash error: dup2 failed");
        close(fd);
        return;
    }

    close(fd);

    // Execute the run_command
    SmallShell& smash = SmallShell::getInstance();
    smash.executeCommand(run_command.c_str());

    // Restore stdout
    if (dup2(stdout_fd, STDOUT_FILENO) == -1) {
        perror("smash error: dup2 failed");
    }
    close(stdout_fd);
}

static ssize_t readLine(int fd, char* buffer, size_t max_len) {
    size_t i = 0;
    char c;
    while (i < max_len - 1) {
        ssize_t n = read(fd, &c, 1);
        if (n < 0) {
            perror("smash error: read failed");
            return -1;
        }
        if (n == 0) { // EOF
            break;
        }
        if (c == '\n') {
            buffer[i++] = c;
            break;
        }
        buffer[i++] = c;
    }
    buffer[i] = '\0';
    return (ssize_t)i;
}

void NetInfo::execute() {
    char* args[COMMAND_MAX_ARGS];
    int args_count = _parseCommandLine(cmd_line, args);

    if (args_count < 2) {
        std::cerr << "smash error: netinfo: interface not specified" << std::endl;
        cleanupArgs(args, args_count);
        return;
    }

    std::string ifname = args[1];
    cleanupArgs(args, args_count);

    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        perror("smash error: socket failed");
        return;
    }

    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, ifname.c_str(), IFNAMSIZ-1);

    // Get IP Address
    if (ioctl(sock, SIOCGIFADDR, &ifr) < 0) {
        std::cerr << "smash error: netinfo: interface " << ifname << " does not exist" << std::endl;
        close(sock);
        return;
    }
    struct sockaddr_in* ip_addr = (struct sockaddr_in*)&ifr.ifr_addr;
    char ip_str[INET_ADDRSTRLEN];
    if (!inet_ntop(AF_INET, &ip_addr->sin_addr, ip_str, sizeof(ip_str))) {
        perror("smash error: inet_ntop failed");
        close(sock);
        return;
    }

    // Get Netmask
    if (ioctl(sock, SIOCGIFNETMASK, &ifr) < 0) {
        perror("smash error: ioctl failed");
        close(sock);
        return;
    }
    struct sockaddr_in* nm_addr = (struct sockaddr_in*)&ifr.ifr_netmask;
    char mask_str[INET_ADDRSTRLEN];
    if (!inet_ntop(AF_INET, &nm_addr->sin_addr, mask_str, sizeof(mask_str))) {
        perror("smash error: inet_ntop failed");
        close(sock);
        return;
    }

    close(sock);

    // Get Default Gateway from /proc/net/route
    std::string gateway_str;
    {
        int fd = open("/proc/net/route", O_RDONLY);
        if (fd < 0) {
            perror("smash error: open failed");
            // Not having route info isn't fatal to the rest; we just won't print gateway.
        } else {
            char line[BUF_SIZE];
            // Skip the header line
            if (readLine(fd, line, sizeof(line)) < 0) {
                // readLine already printed perror, just close and continue
                close(fd);
            } else {
                while (true) {
                    ssize_t rd = readLine(fd, line, sizeof(line));
                    if (rd < 0) {
                        // readLine printed error
                        break;
                    }
                    if (rd == 0) { 
                        // EOF
                        break;
                    }

                    // Parse the line
                    char iface[IFNAMSIZ];
                    char dest[32], gate[32];
                    if (sscanf(line, "%s %s %s", iface, dest, gate) == 3) {
                        if (ifname == iface && strcmp(dest, "00000000") == 0) {
                            unsigned long g;
                            if (sscanf(gate, "%lx", &g) == 1) {
                                struct in_addr ga;
                                ga.s_addr = g;
                                char g_ip[INET_ADDRSTRLEN];
                                if (!inet_ntop(AF_INET, &ga, g_ip, sizeof(g_ip))) {
                                    perror("smash error: inet_ntop failed");
                                    break;
                                }
                                gateway_str = g_ip;
                                break;
                            }
                        }
                    }
                }
                close(fd);
            }
        }
    }

    // Get DNS servers from /etc/resolv.conf
    std::string dns_list;
    {
        int fd = open("/etc/resolv.conf", O_RDONLY);
        if (fd < 0) {
            // If resolv.conf can't be opened, no DNS info
            perror("smash error: open failed");
        } else {
            char line[BUF_SIZE];
            while (true) {
                ssize_t n = readLine(fd, line, sizeof(line));
                if (n < 0) {
                    // readLine printed error
                    break;
                }
                if (n == 0) {
                    // EOF
                    break;
                }
                char* p = line;
                while (*p == ' ' || *p == '\t') p++;
                if (strncmp(p, "nameserver", 10) == 0) {
                    p += 10;
                    while (*p == ' ' || *p == '\t') p++;
                    if (*p != '\0' && *p != '\n') {
                        std::string dns_ip(p);
                        // Remove trailing newline
                        dns_ip.erase(dns_ip.find_last_not_of("\r\n")+1);
                        if (!dns_list.empty()) dns_list += ", ";
                        dns_list += dns_ip;
                    }
                }
            }
            close(fd);
        }
    }

    // Print results
    std::cout << "IP Address: " << ip_str << std::endl;
    std::cout << "Subnet Mask: " << mask_str << std::endl;
    if (!gateway_str.empty()) {
        std::cout << "Default Gateway: " << gateway_str << std::endl;
    }
    if (!dns_list.empty()) {
        std::cout << "DNS Servers: " << dns_list << std::endl;
    }
}

/**
 * Job List class implementations
 */
JobsList::JobsList() : next_job_id(1) {}

// TODO: Changed arguments of addJob, check if it's ok
void JobsList::addJob(pid_t pid, const std::string &command, bool isStopped) {
    removeFinishedJobs();
    int assigned_job_id = next_job_id++;
    jobs.emplace(assigned_job_id, JobEntry(assigned_job_id, pid, command, isStopped));
}

void JobsList::printJobsList() {
    removeFinishedJobs(); // Ensure finished jobs are not printed
    for (const auto &pair: jobs) {
        const JobEntry &job = pair.second;
        std::cout << "[" << job.job_id << "] " << job.command << std::endl;
    }
}

void JobsList::killAllJobs() {
    removeFinishedJobs();
    cout << "smash: sending SIGKILL signal to " << jobs.size() << " jobs:" << endl;
    for (const auto &pair: jobs) {
        const JobEntry &job = pair.second;
        cout << job.pid << ": " << job.command << endl;
        int kill_result = kill(job.pid, SIGKILL);
        //TODO: Is this needed?
        if (kill_result == -1) {
            perror("smash error: kill failed");
            return;
        }
    }
    jobs.clear();
}

void JobsList::removeFinishedJobs() {
    int status;
    pid_t curr_job_id;
    SmallShell& smash = SmallShell::getInstance();
    for (auto it = jobs.begin(); it != jobs.end();) {
        curr_job_id = waitpid(it->second.pid, &status, WNOHANG);
        if (curr_job_id == -1 || (!it->second.isStopped && curr_job_id > 0)) {
            if (it->second.pid == smash.fg_pid) {
                smash.fg_pid = -1;
            }
            it = jobs.erase(it);
        } else {
            ++it;
        }
    }
    if (!jobs.empty()) {
        next_job_id = (--jobs.end())->first + 1;
    } else {
        next_job_id = 1;
    }
}

JobsList::JobEntry *JobsList::getJobById(int jobId) {
    removeFinishedJobs();
    auto it = jobs.find(jobId);
    if (it != jobs.end()) {
        return &(it->second);
    }
    return nullptr;
}

void JobsList::removeJobById(int jobId) {
    jobs.erase(jobId);
    if (!jobs.empty()) {
        next_job_id = (--jobs.end())->first + 1;
    } else {
        next_job_id = 1;
    }
}

JobsList::JobEntry *JobsList::getLastJob(int *lastJobId) {
    removeFinishedJobs();
    if (jobs.empty()) {
        return nullptr;
    }
    auto it = --jobs.end();
    if (lastJobId) {
        *lastJobId = it->first;
    }
    return &(it->second);
}

JobsList::JobEntry *JobsList::getLastStoppedJob(int *jobId) {
    removeFinishedJobs();
    int maxStoppedId = -1;
    for (const auto &job: jobs) {
        if (job.second.isStopped && job.first > maxStoppedId) {
            maxStoppedId = job.first;
        }
    }
    if (maxStoppedId == -1) {
        return nullptr;
    }
    if (jobId) {
        *jobId = maxStoppedId;
    }
    return &(jobs.find(maxStoppedId)->second);
}
