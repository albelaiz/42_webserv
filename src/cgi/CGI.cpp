/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   CGI.cpp                                            :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: albelaiz <albelaiz@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/30 17:55:41 by yaamaich          #+#    #+#             */
/*   Updated: 2026/12/03 18:31:36 by albelaiz         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../../includes/CGI.hpp"
#include <sstream>
#include <sys/wait.h>

CGI::CGI() : _pid(-1), _inFd(-1), _outFd(-1), _bodySent(0), _startTime(0), _exitOk(false) {}

// The Server deletes the CGI when it is finished or when the client is gone:
// stop the child (and anything it started), reap it, close our pipe ends.
CGI::~CGI()
{
    if (_pid > 0)
    {
        killProcessTree(_pid);
        waitpid(_pid, NULL, 0);     // no zombie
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
