#include "../../includes/CGI.hpp"
#include <unistd.h>
#include <poll.h>

void CGI::writeBody(short revents)
{
    if (_inFd == -1 || !(revents & (POLLOUT | POLLERR | POLLHUP)))
        return;

    ssize_t n = -1;
    if (revents & POLLOUT)
        n = write(_inFd, _config.body.data() + _bodySent,
                  _config.body.size() - _bodySent);
    if (n > 0)
        _bodySent += n;

    if (n <= 0 || _bodySent == _config.body.size())
    {
        closeFd(_inFd);
        std::string().swap(_config.body);
    }
}

bool CGI::readOutput(short revents)
{

    if (_outFd == -1 || !(revents & (POLLIN | POLLHUP | POLLERR)))
        return true;

    char buffer[CGI_BUFFER_SIZE];
    ssize_t n = read(_outFd, buffer, sizeof(buffer));
    if (n > 0 && _output.size() + n <= CGI_MAX_OUTPUT_SIZE)
    {
        _output.append(buffer, n);
        return true;
    }
    closeFd(_outFd);
    return n == 0;
}
