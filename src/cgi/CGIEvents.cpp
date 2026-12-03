#include "../../includes/CGI.hpp"
#include <ctime>
#include <new>
#include <poll.h>

CGI::Result CGI::handleEvents(short inEvents, short outEvents)
{
    Result result;
    try
    {
        if (std::time(NULL) - _startTime >= CGI_TIMEOUT_SECONDS)
            setFail(result, 504);
        else if ((inEvents | outEvents) & POLLNVAL)
            setFail(result, 500);
        else
        {
            writeBody(inEvents);
            if (!readOutput(outEvents))
                setFail(result, 500);
            else if (_outFd == -1 && childExited())
                parseOutput(result);
        }
    }
    catch (const std::bad_alloc&)
    {
        setFail(result, 500);
    }
    return result;
}
