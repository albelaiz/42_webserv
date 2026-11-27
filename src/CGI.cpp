/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   CGI.cpp                                            :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: yaamaich <yaamaich@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/27 21:04:43 by yaamaich          #+#    #+#             */
/*   Updated: 2026/11/27 21:04:55 by yaamaich         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../includes/CGI.hpp"
#include <unistd.h>
#include <sys/wait.h>
#include <poll.h>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <signal.h>
#include <sstream>
#include <vector>

namespace
{
    // Max CGI output we accept (32 MB) to avoid unbounded memory growth
    const size_t MAX_OUTPUT_SIZE = 32 * 1024 * 1024;

    std::string toLower(const std::string& s)
    {
        std::string r(s);
        for (size_t i = 0; i < r.size(); ++i)
            if (r[i] >= 'A' && r[i] <= 'Z')
                r[i] = r[i] - 'A' + 'a';
        return r;
    }

    std::string trim(const std::string& s)
    {
        size_t b = s.find_first_not_of(" \t\r\n");
        if (b == std::string::npos)
            return "";
        size_t e = s.find_last_not_of(" \t\r\n");
        return s.substr(b, e - b + 1);
    }

    const char* reasonPhrase(int code)
    {
        switch (code)
        {
            case 200: return "OK";
            case 201: return "Created";
            case 202: return "Accepted";
            case 204: return "No Content";
            case 301: return "Moved Permanently";
            case 302: return "Found";
            case 303: return "See Other";
            case 304: return "Not Modified";
            case 307: return "Temporary Redirect";
            case 308: return "Permanent Redirect";
            case 400: return "Bad Request";
            case 401: return "Unauthorized";
            case 403: return "Forbidden";
            case 404: return "Not Found";
            case 405: return "Method Not Allowed";
            case 408: return "Request Timeout";
            case 411: return "Length Required";
            case 413: return "Payload Too Large";
            case 500: return "Internal Server Error";
            case 501: return "Not Implemented";
            case 502: return "Bad Gateway";
            case 503: return "Service Unavailable";
            case 504: return "Gateway Timeout";
            default:  return "Unknown";
        }
    }

    void setFail(CGI::Result& r, const std::string& msg, int code)
    {
        r.ready = true;
        r.error = true;
        r.errorMsg = msg;
        r.statusCode = code;
    }

    void setCloexec(int fd)
    {
        if (fd < 0)
            return;
        int flags = fcntl(fd, F_GETFD);
        fcntl(fd, F_SETFD, flags | FD_CLOEXEC);
    }

    void setNonBlock(int fd)
    {
        if (fd < 0)
            return;
        int flags = fcntl(fd, F_GETFL);
        fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    }
}

CGI::CGI()
    : _pid(-1), _state(STATE_IDLE), _bodyWritten(0), _startTime(0), _pollEvents(0), _childExitStatus(0)
{
    _inPipe[0] = _inPipe[1] = -1;
    _outPipe[0] = _outPipe[1] = -1;
}

CGI::~CGI()
{
    cleanup();
}

bool CGI::start(const Config& config)
{
    if (_state != STATE_IDLE)
        return false;

    _config = config;
    _state = STATE_WRITING_BODY;
    _bodyWritten = 0;
    _childExitStatus = 0;
    _outputBuffer.clear();
    _startTime = time(NULL);
    _pollEvents = POLLOUT; // Start by writing body to stdin pipe

    // Writing to a pipe whose reader is gone must not kill the server
    signal(SIGPIPE, SIG_IGN);

    // Create pipes
    if (pipe(_inPipe) < 0)
    {
        _inPipe[0] = _inPipe[1] = -1;
        _state = STATE_ERROR;
        return false;
    }
    if (pipe(_outPipe) < 0)
    {
        _outPipe[0] = _outPipe[1] = -1;
        _state = STATE_ERROR;
        closePipes();
        return false;
    }

    // Close-on-exec on every pipe end, so a CGI child never inherits the
    // pipes of another CGI (dup2 clears the flag on the new stdin/stdout).
    setCloexec(_inPipe[0]);
    setCloexec(_inPipe[1]);
    setCloexec(_outPipe[0]);
    setCloexec(_outPipe[1]);

    // Non-blocking on the parent's ends
    setNonBlock(_inPipe[1]);   // Writing to child stdin
    setNonBlock(_outPipe[0]);  // Reading from child stdout

    // Prepare everything the child needs BEFORE fork (no allocation in child)
    std::string scriptDir;
    std::string scriptFile = _config.scriptPath;
    size_t slash = _config.scriptPath.rfind('/');
    if (slash != std::string::npos)
    {
        scriptDir = (slash == 0) ? "/" : _config.scriptPath.substr(0, slash);
        scriptFile = _config.scriptPath.substr(slash + 1);
    }

    char* argv[3];
    argv[0] = const_cast<char*>(_config.interpreter.c_str());
    argv[1] = const_cast<char*>(scriptFile.c_str());
    argv[2] = NULL;

    char** envp = buildEnvironment(_config);

    // Fork
    _pid = fork();
    if (_pid == -1)
    {
        freeEnvironment(envp);
        _state = STATE_ERROR;
        closePipes();
        return false;
    }

    if (_pid == 0)
    {
        // Child process
        signal(SIGPIPE, SIG_DFL); // SIG_IGN would be inherited through exec

        if (dup2(_inPipe[0], STDIN_FILENO) < 0)
            _exit(1);
        if (dup2(_outPipe[1], STDOUT_FILENO) < 0)
            _exit(1);

        // Close original pipe fds (they are also CLOEXEC)
        close(_inPipe[0]);
        close(_inPipe[1]);
        close(_outPipe[0]);
        close(_outPipe[1]);

        // Run the script from its own directory (relative paths work)
        if (!scriptDir.empty() && chdir(scriptDir.c_str()) < 0)
            _exit(1);

        execve(_config.interpreter.c_str(), argv, envp);
        // If execve returns, it failed
        _exit(1);
    }

    // Parent process
    freeEnvironment(envp);

    // Close unused pipe ends (and forget them so closePipes() won't
    // close a reused fd number later)
    close(_inPipe[0]);
    _inPipe[0] = -1;
    close(_outPipe[1]);
    _outPipe[1] = -1;

    return true;
}

CGI::Result CGI::poll()
{
    Result result;

    if (_state == STATE_DONE)
    {
        // Already done, return cached result (should not happen if caller cleans up)
        result.ready = true;
        result.error = true;
        result.errorMsg = "CGI already completed";
        return result;
    }

    if (_state == STATE_ERROR)
    {
        result.ready = true;
        result.error = true;
        result.errorMsg = "CGI in error state";
        return result;
    }

    // Check timeout
    if (time(NULL) - _startTime > CGI_TIMEOUT_SECONDS)
    {
        killChild();
        closePipes();
        _state = STATE_ERROR;
        setFail(result, "CGI timeout", 504); // Gateway Timeout
        return result;
    }

    // Phase 1: push the request body. We also read output while writing,
    // otherwise a script that echoes a big body can deadlock us.
    if (_state == STATE_WRITING_BODY)
    {
        if (!writeBodyNonBlocking() || !readOutputNonBlocking())
        {
            _state = STATE_ERROR;
            closePipes();
            killChild();
            setFail(result, "Failed to communicate with CGI", 500);
            return result;
        }
        if (_bodyWritten >= _config.body.size())
        {
            if (_inPipe[1] != -1)
            {
                close(_inPipe[1]); // EOF for the script's stdin
                _inPipe[1] = -1;
            }
            _state = STATE_READING_OUTPUT;
            _pollEvents = POLLIN;
        }
    }

    // Phase 2: collect output until the child exits
    if (_state == STATE_READING_OUTPUT || _state == STATE_WAITING_CHILD)
    {
        if (!readOutputNonBlocking())
        {
            _state = STATE_ERROR;
            closePipes();
            killChild();
            setFail(result, "Failed to read CGI output", 500);
            return result;
        }

        if (checkChildExit())
        {
            // The child may have written its last bytes after our previous
            // read: drain once more before parsing.
            readOutputNonBlocking();
            Result parsed = parseCGIOutput(_outputBuffer);
            closePipes();
            _state = STATE_DONE;
            return parsed;
        }
    }

    result.ready = false;
    return result;
}

void CGI::cleanup()
{
    // Both calls are safe to repeat
    killChild();
    closePipes();
    _state = STATE_IDLE;
    _pid = -1;
    _pollEvents = 0;
}

int CGI::getPollFd() const
{
    if (_state == STATE_WRITING_BODY && _inPipe[1] != -1)
        return _inPipe[1];
    if (_state == STATE_READING_OUTPUT && _outPipe[0] != -1)
        return _outPipe[0];
    return -1;
}

short CGI::getPollEvents() const
{
    return _pollEvents;
}

void CGI::setPollEvents(short events)
{
    _pollEvents = events;
}

char** CGI::buildEnvironment(const Config& config)
{
    std::vector<std::string> env;

    // SCRIPT_NAME must be the URI path of the script, not a filesystem path
    std::string scriptName = config.requestUri;
    size_t q = scriptName.find('?');
    if (q != std::string::npos)
        scriptName = scriptName.substr(0, q);
    if (!config.pathInfo.empty() && scriptName.size() >= config.pathInfo.size()
        && scriptName.compare(scriptName.size() - config.pathInfo.size(),
                              config.pathInfo.size(), config.pathInfo) == 0)
        scriptName = scriptName.substr(0, scriptName.size() - config.pathInfo.size());
    if (scriptName.empty())
        scriptName = config.scriptPath;

    // Required CGI/1.1 variables
    env.push_back("REQUEST_METHOD=" + config.method);
    env.push_back("QUERY_STRING=" + config.queryString);
    env.push_back("SCRIPT_FILENAME=" + config.scriptPath);
    env.push_back("SCRIPT_NAME=" + scriptName);
    env.push_back("CONTENT_TYPE=" + config.contentType);
    {
        std::ostringstream cl;
        cl << config.body.size();
        env.push_back("CONTENT_LENGTH=" + cl.str());
    }
    env.push_back("GATEWAY_INTERFACE=CGI/1.1");
    env.push_back("SERVER_PROTOCOL=HTTP/1.1");
    env.push_back("REDIRECT_STATUS=200");

    // Server identification (fixed, NOT taken from client headers)
    env.push_back("SERVER_SOFTWARE=" + (config.serverSoftware.empty()
        ? std::string("webserv/1.0") : config.serverSoftware));
    env.push_back("SERVER_NAME=" + config.serverName);
    env.push_back("SERVER_PORT=" + config.serverPort);

    // Client identification
    env.push_back("REMOTE_ADDR=" + config.remoteAddr);
    env.push_back("REMOTE_PORT=" + config.remotePort);

    // Request info
    env.push_back("REQUEST_URI=" + config.requestUri);
    env.push_back("DOCUMENT_ROOT=" + config.documentRoot);

    // Path info (for PATH_INFO support)
    if (!config.pathInfo.empty())
        env.push_back("PATH_INFO=" + config.pathInfo);
    if (!config.pathTranslated.empty())
        env.push_back("PATH_TRANSLATED=" + config.pathTranslated);

    // HTTP headers -> HTTP_* environment variables
    for (std::map<std::string, std::string>::const_iterator it = config.httpHeaders.begin();
         it != config.httpHeaders.end(); ++it)
    {
        std::string key = "HTTP_" + it->first;
        // Convert to uppercase, replace - with _
        for (size_t i = 0; i < key.size(); ++i)
        {
            if (key[i] == '-')
                key[i] = '_';
            else if (key[i] >= 'a' && key[i] <= 'z')
                key[i] = key[i] - 'a' + 'A';
        }
        env.push_back(key + "=" + it->second);
    }

    // Allocate char** array
    char** envp = new char*[env.size() + 1];
    for (size_t i = 0; i < env.size(); ++i)
    {
        envp[i] = new char[env[i].size() + 1];
        std::strcpy(envp[i], env[i].c_str());
    }
    envp[env.size()] = NULL;
    return envp;
}

void CGI::freeEnvironment(char** envp)
{
    if (!envp)
        return;
    for (size_t i = 0; envp[i] != NULL; ++i)
        delete [] envp[i];
    delete [] envp;
}

std::string CGI::getEnv(const std::map<std::string, std::string>& m, const std::string& key, const std::string& def)
{
    std::map<std::string, std::string>::const_iterator it = m.find(key);
    if (it != m.end())
        return it->second;
    return def;
}

// Writes as much of the body as the pipe accepts right now.
// Readiness is checked with poll() (no errno inspection). If the child closed
// its stdin (it does not want the body), the rest of the body is abandoned
// and we simply move on to reading its output.
bool CGI::writeBodyNonBlocking()
{
    if (_config.body.empty() || _inPipe[1] == -1)
        return true;

    while (_bodyWritten < _config.body.size())
    {
        struct pollfd pfd;
        pfd.fd = _inPipe[1];
        pfd.events = POLLOUT;
        pfd.revents = 0;

        int r = ::poll(&pfd, 1, 0);
        if (r <= 0)
            return true; // not writable right now, try on next call

        if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL))
        {
            // Reader is gone: stop sending the body, keep collecting output
            _bodyWritten = _config.body.size();
            return true;
        }

        if (pfd.revents & POLLOUT)
        {
            const char* data = _config.body.c_str() + _bodyWritten;
            size_t remaining = _config.body.size() - _bodyWritten;
            ssize_t n = write(_inPipe[1], data, remaining);
            if (n > 0)
                _bodyWritten += static_cast<size_t>(n);
            else
                return true; // nothing written; poll will tell us more next time
        }
        else
            return true;
    }
    return true;
}

// Reads everything currently available. Only called data is read when poll()
// says the pipe is readable, so no errno checks are needed.
bool CGI::readOutputNonBlocking()
{
    if (_outPipe[0] == -1)
        return true;

    char buffer[CGI_BUFFER_SIZE];
    while (true)
    {
        struct pollfd pfd;
        pfd.fd = _outPipe[0];
        pfd.events = POLLIN;
        pfd.revents = 0;

        int r = ::poll(&pfd, 1, 0);
        if (r <= 0)
            return true; // nothing to read now

        if (pfd.revents & POLLIN)
        {
            ssize_t n = read(_outPipe[0], buffer, sizeof(buffer));
            if (n > 0)
            {
                _outputBuffer.append(buffer, static_cast<size_t>(n));
                if (_outputBuffer.size() > MAX_OUTPUT_SIZE)
                    return false; // runaway script
            }
            else
                return true; // EOF (or nothing more)
        }
        else
            return true; // POLLHUP / POLLERR without data: EOF
    }
    return true;
}

bool CGI::checkChildExit()
{
    if (_pid <= 0)
        return true; // already reaped: never call waitpid(-1)

    int status = 0;
    pid_t ret = waitpid(_pid, &status, WNOHANG);
    if (ret == 0)
        return false; // still running

    if (ret == _pid)
    {
        if (WIFEXITED(status))
            _childExitStatus = WEXITSTATUS(status);
        else if (WIFSIGNALED(status))
            _childExitStatus = 128 + WTERMSIG(status);
        else
            _childExitStatus = 1;
    }
    else
    {
        // waitpid error: treat the child as failed
        _childExitStatus = 1;
    }
    _pid = -1;
    return true;
}

CGI::Result CGI::parseCGIOutput(const std::string& output)
{
    Result result;
    result.ready = true;

    // Check child exit status first
    if (_childExitStatus != 0)
    {
        result.error = true;
        result.errorMsg = "CGI script exited with status " + intToString(_childExitStatus);
        result.statusCode = 500;
        result.body = "<html><body><h1>500 Internal Server Error</h1><p>CGI script failed</p></body></html>";
        result.headers = "Content-Type: text/html\r\nContent-Length: " + intToString(result.body.size()) + "\r\nConnection: close\r\n\r\n";
        return result;
    }

    // Find header/body separator: accept both \r\n\r\n and \n\n
    size_t crlf = output.find("\r\n\r\n");
    size_t lf = output.find("\n\n");
    size_t headerEnd = std::string::npos;
    size_t sepLen = 0;
    if (crlf != std::string::npos && (lf == std::string::npos || crlf < lf))
    {
        headerEnd = crlf;
        sepLen = 4;
    }
    else if (lf != std::string::npos)
    {
        headerEnd = lf;
        sepLen = 2;
    }

    if (headerEnd == std::string::npos)
    {
        // No proper CGI headers
        result.error = true;
        result.errorMsg = "CGI script did not output valid headers";
        result.statusCode = 500;
        result.body = output;
        result.headers = "Content-Type: text/html\r\nContent-Length: " + intToString(result.body.size()) + "\r\nConnection: close\r\n\r\n";
        return result;
    }

    std::string headerStr = output.substr(0, headerEnd);
    result.body = output.substr(headerEnd + sepLen);

    // Parse headers
    int statusCode = 200;
    std::string reason;
    bool hasStatus = false;
    bool hasLocation = false;
    std::string contentType = "text/html";
    std::vector<std::string> otherHeaders;

    std::istringstream headerStream(headerStr);
    std::string line;
    while (std::getline(headerStream, line))
    {
        if (!line.empty() && line[line.size() - 1] == '\r')
            line.erase(line.size() - 1);

        if (line.empty())
            continue;

        size_t colon = line.find(':');
        if (colon == std::string::npos)
            continue;

        std::string key = trim(line.substr(0, colon));
        std::string value = trim(line.substr(colon + 1));
        std::string lkey = toLower(key);

        if (lkey == "status")
        {
            hasStatus = true;
            std::istringstream codeStream(value);
            int code = 0;
            codeStream >> code;
            if (code >= 100 && code <= 599)
                statusCode = code;
            else
                statusCode = 500;
            std::string rest;
            std::getline(codeStream, rest);
            reason = trim(rest);
        }
        else if (lkey == "content-type")
        {
            contentType = value;
        }
        else if (lkey == "content-length" || lkey == "connection"
                 || lkey == "transfer-encoding")
        {
            // We set these ourselves
        }
        else
        {
            if (lkey == "location")
                hasLocation = true;
            otherHeaders.push_back(key + ": " + value);
        }
    }

    // A script that only sends Location is a redirect
    if (!hasStatus && hasLocation)
        statusCode = 302;

    if (reason.empty())
        reason = reasonPhrase(statusCode);

    result.statusCode = statusCode;

    std::ostringstream h;
    h << "HTTP/1.1 " << statusCode << " " << reason << "\r\n";
    h << "Content-Type: " << contentType << "\r\n";
    h << "Content-Length: " << result.body.size() << "\r\n";
    h << "Connection: close\r\n";
    for (size_t i = 0; i < otherHeaders.size(); ++i)
        h << otherHeaders[i] << "\r\n";
    h << "\r\n";

    result.headers = h.str();
    return result;
}

void CGI::closePipes()
{
    if (_inPipe[0] != -1) { close(_inPipe[0]); _inPipe[0] = -1; }
    if (_inPipe[1] != -1) { close(_inPipe[1]); _inPipe[1] = -1; }
    if (_outPipe[0] != -1) { close(_outPipe[0]); _outPipe[0] = -1; }
    if (_outPipe[1] != -1) { close(_outPipe[1]); _outPipe[1] = -1; }
}

void CGI::killChild()
{
    if (_pid > 0)
    {
        kill(_pid, SIGKILL);
        // After SIGKILL the child dies immediately: a blocking wait is safe
        // and guarantees no zombie is left behind.
        int status = 0;
        waitpid(_pid, &status, 0);
        _pid = -1;
    }
}

std::string CGI::intToString(int n)
{
    std::ostringstream ss;
    ss << n;
    return ss.str();
}