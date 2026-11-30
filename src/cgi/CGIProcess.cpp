/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   CGIProcess.cpp                                     :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: yaamaich <yaamaich@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/30 17:56:14 by yaamaich          #+#    #+#             */
/*   Updated: 2026/11/30 17:56:16 by yaamaich         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../../includes/CGI.hpp"
#include <csignal>
#include <fstream>
#include <sys/wait.h>

// Non-blocking check: has the child exited? Remembers if it succeeded.
bool CGI::childExited()
{
    int status = 0;
    if (_pid > 0)
    {
        pid_t ret = waitpid(_pid, &status, WNOHANG);
        if (ret == 0)
            return false;                   // still running
        _exitOk = (ret == _pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
        _pid = -1;
    }
    return true;
}

// Kill a process AND every process it started (e.g. bash -> sleep), so no
// orphan is left. setpgid()/setsid() are not allowed by the subject, so the
// children are read from Linux's /proc/<pid>/task/<pid>/children.
// Without that file (e.g. macOS) only `pid` itself is killed.
void CGI::killProcessTree(pid_t pid)
{
    kill(pid, SIGSTOP);         // freeze it: it can't start new processes now

    std::string id = intToString(pid);
    std::ifstream children(("/proc/" + id + "/task/" + id + "/children").c_str());
    pid_t child;
    while (children >> child)
        killProcessTree(child);

    kill(pid, SIGKILL);
}
