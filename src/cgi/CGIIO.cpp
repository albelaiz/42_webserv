/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   CGIIO.cpp                                          :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: yaamaich <yaamaich@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/30 17:56:03 by yaamaich          #+#    #+#             */
/*   Updated: 2026/11/30 17:56:06 by yaamaich         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../../includes/CGI.hpp"
#include <unistd.h>
#include <poll.h>

// Subject rules: one read()/write() per poll() event, and errno is never
// checked after it. Only the return value is used: > 0, 0 (EOF) or -1.

void CGI::writeBody(short revents)
{
    if (_inFd == -1 || !(revents & (POLLOUT | POLLERR | POLLHUP)))
        return;

    ssize_t n = -1;
    if (revents & POLLOUT)              // a partial write is fine: the rest
        n = write(_inFd, _config.body.data() + _bodySent,   // goes next time
                  _config.body.size() - _bodySent);
    if (n > 0)
        _bodySent += n;

    // Body fully sent, or the child closed its stdin (POLLERR / -1):
    // close our end, which gives the child EOF.
    if (n <= 0 || _bodySent == _config.body.size())
    {
        closeFd(_inFd);
        std::string().swap(_config.body);   // free the memory now
    }
}

bool CGI::readOutput(short revents)
{
    // POLLHUP may come with data still in the pipe: keep reading until 0.
    if (_outFd == -1 || !(revents & (POLLIN | POLLHUP | POLLERR)))
        return true;

    char buffer[CGI_BUFFER_SIZE];
    ssize_t n = read(_outFd, buffer, sizeof(buffer));
    if (n > 0 && _output.size() + n <= CGI_MAX_OUTPUT_SIZE)
    {
        _output.append(buffer, n);
        return true;
    }
    closeFd(_outFd);        // n == 0: EOF (normal end), otherwise an error
    return n == 0;
}
