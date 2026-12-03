#include "../../includes/CGI.hpp"
#include <sstream>
#include <sys/wait.h>

CGI::CGI() : _pid(-1), _inFd(-1), _outFd(-1), _bodySent(0), _startTime(0), _exitOk(false) {}

CGI::~CGI()
{
    if (_pid > 0)
    {
        killProcessTree(_pid);
        waitpid(_pid, NULL, 0);
    }
    closeFd(_inFd);
    closeFd(_outFd);
}

int CGI::getInputFd() const  { return _inFd; }
int CGI::getOutputFd() const { return _outFd; }

std::string CGI::intToString(int n)
{
    std::ostringstream ss;
    ss << n;
    return ss.str();
}
