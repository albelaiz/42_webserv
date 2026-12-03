#include "../../includes/CGI.hpp"
#include <csignal>
#include <fstream>
#include <sys/wait.h>

bool CGI::childExited()
{
    int status = 0;
    if (_pid > 0)
    {
        pid_t ret = waitpid(_pid, &status, WNOHANG);
        if (ret == 0)
            return false;
        _exitOk = (ret == _pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
        _pid = -1;
    }
    return true;
}

void CGI::killProcessTree(pid_t pid)
{
    kill(pid, SIGSTOP);

    std::string id = intToString(pid);
    std::ifstream children(("/proc/" + id + "/task/" + id + "/children").c_str());
    pid_t child;
    while (children >> child)
        killProcessTree(child);

    kill(pid, SIGKILL);
}
