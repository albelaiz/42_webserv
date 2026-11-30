/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   CGIEvents.cpp                                      :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: yaamaich <yaamaich@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/30 17:55:54 by yaamaich          #+#    #+#             */
/*   Updated: 2026/11/30 17:55:57 by yaamaich         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../../includes/CGI.hpp"
#include <ctime>
#include <new>
#include <poll.h>

// Called by the Server after every poll(). Returns a ready Result when the
// response is complete (success or error); the Server then deletes the CGI.
CGI::Result CGI::handleEvents(short inEvents, short outEvents)
{
    Result result;
    try
    {
        if (std::time(NULL) - _startTime >= CGI_TIMEOUT_SECONDS)
            setFail(result, 504);           // the destructor kills the child
        else if ((inEvents | outEvents) & POLLNVAL)
            setFail(result, 500);
        else
        {
            writeBody(inEvents);
            if (!readOutput(outEvents))
                setFail(result, 500);
            else if (_outFd == -1 && childExited())    // EOF + child done
                parseOutput(result);
        }
    }
    catch (const std::bad_alloc&)
    {
        setFail(result, 500);               // out of memory -> 500, no crash
    }
    return result;
}
