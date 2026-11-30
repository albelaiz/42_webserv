
/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   CGI.cpp                                            :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: yaamaich <yaamaich@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/27 21:04:43 by yaamaich          #+#    #+#             */
/*   Updated: 2026/11/29 22:55:24 by imatouil         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../includes/CGI.hpp"
#include <unistd.h>
#include <sys/wait.h>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <signal.h>
#include <sstream>
#include <vector>
#include <cerrno>
#include <poll.h>
#include <limits.h>

namespace
{
    const size_t MAX_OUTPUT_SIZE = 512UL * 1024 * 1024;

    std::string toLower(const std::string& s)
    {
        std::string r(s);
        for (size_t i = 0; i < r.size(); ++i)
        {
            if (r[i] >= 'A' && r[i] <= 'Z')
                r[i] = r[i] - 'A' + 'a';
        }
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

        std::string body =
            "<html><body><h1>" + CGI::intToString(code) +
            " " + reasonPhrase(code) + "</h1></body></html>";

        r.body = body;

        std::ostringstream h;
        h << "HTTP/1.1 " << code << " " << reasonPhrase(code) << "\r\n";
        h << "Content-Type: text/html\r\n";
        h << "Content-Length: " << body.size() << "\r\n";
        h << "Connection: close\r\n\r\n";

        r.headers = h.str();
    }

    void setCloexec(int fd)
    {
        if (fd < 0)
            return;

        int flags = fcntl(fd, F_GETFD);
        if (flags >= 0)
            fcntl(fd, F_SETFD, flags | FD_CLOEXEC);
    }

    void setNonBlock(int fd)
    {
        if (fd < 0)
            return;

        int flags = fcntl(fd, F_GETFL);
        if (flags >= 0)
            fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    }
}

CGI::CGI()
    : _pid(-1),
      _state(STATE_IDLE),
      _bodyWritten(0),
      _startTime(0),
      _childExitStatus(0),
      _outputEOF(false)
{
    _inPipe[0] = -1;
    _inPipe[1] = -1;
    _outPipe[0] = -1;
    _outPipe[1] = -1;
}

CGI::~CGI()
{
    cleanup();
}

bool CGI::start(Config& config)
{
    if (_state != STATE_IDLE)
        return false;

    {
        std::string body;
        body.swap(config.body);
        _config = config;          // small fields only
        _config.body.swap(body);   // body moved, not copied
    }
    _state = STATE_WRITING_BODY;
    _bodyWritten = 0;
    _childExitStatus = 0;
    _outputEOF = false;
    _outputBuffer.clear();
    _startTime = time(NULL);

    // Prevent SIGPIPE from terminating the server.
    signal(SIGPIPE, SIG_IGN);

    // Create pipes.
    if (pipe(_inPipe) < 0)
    {
        _inPipe[0] = -1;
        _inPipe[1] = -1;
        _state = STATE_ERROR;
        return false;
    }

    if (pipe(_outPipe) < 0)
    {
        _outPipe[0] = -1;
        _outPipe[1] = -1;
        closePipes();
        _state = STATE_ERROR;
        return false;
    }

    // Close-on-exec on every pipe end.
    setCloexec(_inPipe[0]);
    setCloexec(_inPipe[1]);
    setCloexec(_outPipe[0]);
    setCloexec(_outPipe[1]);

    // Only parent-side descriptors are non-blocking.
    setNonBlock(_inPipe[1]);
    setNonBlock(_outPipe[0]);

    // The child chdir()s into the script directory before execve(), so
    // relative paths (e.g. "./cgi_tester") must be made absolute first.
    {
        char resolved[PATH_MAX];
        if (realpath(_config.interpreter.c_str(), resolved))
            _config.interpreter = resolved;
        if (realpath(_config.scriptPath.c_str(), resolved))
            _config.scriptPath = resolved;
    }

    // Prepare script path.
    std::string scriptDir;
    std::string scriptFile = _config.scriptPath;

    size_t slash = _config.scriptPath.rfind('/');

    if (slash != std::string::npos)
    {
        scriptDir = (slash == 0)
            ? "/"
            : _config.scriptPath.substr(0, slash);

        scriptFile = _config.scriptPath.substr(slash + 1);
    }

    char* argv[3];
    argv[0] = const_cast<char*>(_config.interpreter.c_str());
    argv[1] = const_cast<char*>(scriptFile.c_str());
    argv[2] = NULL;

    char** envp = buildEnvironment(_config);

    // Fork.
    _pid = fork();

    if (_pid < 0)
    {
        freeEnvironment(envp);
        closePipes();
        _state = STATE_ERROR;
        return false;
    }

    if (_pid == 0)
    {
        // Child process.
        signal(SIGPIPE, SIG_DFL);

        if (dup2(_inPipe[0], STDIN_FILENO) < 0)
            _exit(1);

        if (dup2(_outPipe[1], STDOUT_FILENO) < 0)
            _exit(1);

        close(_inPipe[0]);
        close(_inPipe[1]);
        close(_outPipe[0]);
        close(_outPipe[1]);

        if (!scriptDir.empty() && chdir(scriptDir.c_str()) < 0)
            _exit(1);

        execve(_config.interpreter.c_str(), argv, envp);
        _exit(1);
    }

    // Parent process.
    freeEnvironment(envp);

    close(_inPipe[0]);
    _inPipe[0] = -1;

    close(_outPipe[1]);
    _outPipe[1] = -1;

    // No request body: immediately send EOF to CGI stdin.
    if (_config.body.empty())
    {
        close(_inPipe[1]);
        _inPipe[1] = -1;
        _state = STATE_READING_OUTPUT;
    }

    return true;
}

int CGI::getInputFd() const
{
    if (_state == STATE_WRITING_BODY)
        return _inPipe[1];

    return -1;
}

int CGI::getOutputFd() const
{
    if (_state == STATE_WRITING_BODY ||
        _state == STATE_READING_OUTPUT ||
        _state == STATE_WAITING_CHILD)
        return _outPipe[0];

    return -1;
}

bool CGI::isRunning() const
{
    return (_state == STATE_WRITING_BODY ||
            _state == STATE_READING_OUTPUT ||
            _state == STATE_WAITING_CHILD);
}

bool CGI::isDone() const
{
    return (_state == STATE_DONE || _state == STATE_ERROR);
}

CGI::Result CGI::handleEvents(short inputEvents, short outputEvents)
{
    Result result;

    if (_state == STATE_DONE || _state == STATE_ERROR)
    {
        result.ready = true;
        return result;
    }

    // Check timeout.
    if (time(NULL) - _startTime >= CGI_TIMEOUT_SECONDS)
    {
        killChild();
        closePipes();

        _state = STATE_ERROR;
        setFail(result, "CGI timeout", 504);
        return result;
    }

    // Write request body when stdin is ready.
    if (_state == STATE_WRITING_BODY)
    {
        if (!writeBodyNonBlocking(inputEvents))
        {
            killChild();
            closePipes();

            _state = STATE_ERROR;
            setFail(result, "Failed to write CGI input", 500);
            return result;
        }

        if (_inPipe[1] == -1)
            _state = STATE_READING_OUTPUT;
    }

    // Read CGI output whenever stdout is ready.
    if (!readOutputNonBlocking(outputEvents))
    {
        killChild();
        closePipes();

        _state = STATE_ERROR;
        setFail(result, "Failed to read CGI output", 500);
        return result;
    }

    if (_state == STATE_READING_OUTPUT && _outputEOF)
        _state = STATE_WAITING_CHILD;

    // Check whether the child has exited.
    bool childExited = checkChildExit();

    // We need BOTH child exit and stdout EOF before parsing.
    if (childExited && _outputEOF)
    {
        parseCGIOutput(_outputBuffer, result);
        result.ready = true;

        closePipes();
        _state = STATE_DONE;

        return result;
    }

    return result;
}

void CGI::cleanup()
{
    killChild();
    closePipes();

    _state = STATE_IDLE;
    _pid = -1;
    _bodyWritten = 0;
    _startTime = 0;
    _childExitStatus = 0;
    _outputEOF = false;
    _outputBuffer.clear();
}

char** CGI::buildEnvironment(const Config& config)
{
    std::vector<std::string> env;

    // SCRIPT_NAME must be the URI path of the script.
    std::string scriptName = config.requestUri;

    size_t q = scriptName.find('?');
    if (q != std::string::npos)
        scriptName = scriptName.substr(0, q);

    if (!config.pathInfo.empty() &&
        config.pathInfo != scriptName &&
        scriptName.size() >= config.pathInfo.size() &&
        scriptName.compare(
            scriptName.size() - config.pathInfo.size(),
            config.pathInfo.size(),
            config.pathInfo
        ) == 0)
    {
        scriptName = scriptName.substr(
            0,
            scriptName.size() - config.pathInfo.size()
        );
    }

    if (scriptName.empty())
        scriptName = config.scriptPath;

    // Required CGI/1.1 variables.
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

    // Server identification.
    env.push_back(
        "SERVER_SOFTWARE=" +
        (config.serverSoftware.empty()
            ? std::string("webserv/1.0")
            : config.serverSoftware)
    );

    env.push_back("SERVER_NAME=" + config.serverName);
    env.push_back("SERVER_PORT=" + config.serverPort);

    // Client identification.
    env.push_back("REMOTE_ADDR=" + config.remoteAddr);
    env.push_back("REMOTE_PORT=" + config.remotePort);

    // Request information.
    env.push_back("REQUEST_URI=" + config.requestUri);
    env.push_back("DOCUMENT_ROOT=" + config.documentRoot);

    if (!config.pathInfo.empty())
        env.push_back("PATH_INFO=" + config.pathInfo);

    if (!config.pathTranslated.empty())
        env.push_back("PATH_TRANSLATED=" + config.pathTranslated);

    // HTTP headers -> HTTP_* environment variables.
    for (std::map<std::string, std::string>::const_iterator it =
             config.httpHeaders.begin();
         it != config.httpHeaders.end(); ++it)
    {
        // CONTENT_TYPE and CONTENT_LENGTH have their own CGI variables.
        if (it->first == "content-type" ||
            it->first == "content-length")
            continue;

        std::string key = "HTTP_" + it->first;

        for (size_t i = 0; i < key.size(); ++i)
        {
            if (key[i] == '-')
                key[i] = '_';
            else if (key[i] >= 'a' && key[i] <= 'z')
                key[i] = key[i] - 'a' + 'A';
        }

        env.push_back(key + "=" + it->second);
    }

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

std::string CGI::getEnv(
    const std::map<std::string, std::string>& m,
    const std::string& key,
    const std::string& def)
{
    std::map<std::string, std::string>::const_iterator it = m.find(key);

    if (it != m.end())
        return it->second;

    return def;
}

bool CGI::writeBodyNonBlocking(short revents)
{
    if (_inPipe[1] == -1)
        return true;

    if (revents & POLLNVAL)
        return false;

    // Child closed stdin or no longer wants input.
    if (revents & (POLLERR | POLLHUP))
    {
        close(_inPipe[1]);
        _inPipe[1] = -1;
        _bodyWritten = _config.body.size();
        return true;
    }

    if (!(revents & POLLOUT))
        return true;

    while (_bodyWritten < _config.body.size())
    {
        ssize_t n = write(
            _inPipe[1],
            _config.body.data() + _bodyWritten,
            _config.body.size() - _bodyWritten
        );

        if (n > 0)
        {
            _bodyWritten += static_cast<size_t>(n);
            continue;
        }

        if (n < 0 && errno == EINTR)
            continue;

        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
            return true;

        // EPIPE: the child closed its stdin.
        if (n < 0 && errno == EPIPE)
        {
            close(_inPipe[1]);
            _inPipe[1] = -1;
            _bodyWritten = _config.body.size();
            return true;
        }

        return false;
    }

    // All body bytes were sent. Closing stdin sends EOF to the child.
    close(_inPipe[1]);
    _inPipe[1] = -1;
    std::string().swap(_config.body);

    return true;
}

bool CGI::readOutputNonBlocking(short revents)
{
    if (_outPipe[0] == -1 || _outputEOF)
        return true;

    if (revents & POLLNVAL)
        return false;

    if (!(revents & (POLLIN | POLLHUP | POLLERR)))
        return true;

    char buffer[CGI_BUFFER_SIZE];

    while (true)
    {
        ssize_t n = read(_outPipe[0], buffer, sizeof(buffer));

        if (n > 0)
        {
            if (_outputBuffer.size() + static_cast<size_t>(n) >
                MAX_OUTPUT_SIZE)
                return false;

            _outputBuffer.append(buffer, static_cast<size_t>(n));
            continue;
        }

        if (n == 0)
        {
            _outputEOF = true;
            close(_outPipe[0]);
            _outPipe[0] = -1;
            return true;
        }

        if (errno == EINTR)
            continue;

        if (errno == EAGAIN || errno == EWOULDBLOCK)
            return true;

        return false;
    }
}

bool CGI::checkChildExit()
{
    if (_pid <= 0)
        return true;

    int status = 0;
    pid_t ret;

    do
    {
        ret = waitpid(_pid, &status, WNOHANG);
    }
    while (ret < 0 && errno == EINTR);

    if (ret == 0)
        return false;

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
        _childExitStatus = 1;
    }

    _pid = -1;
    return true;
}

void CGI::parseCGIOutput(std::string& output, Result& result)
{
    result.ready = true;

    // Check child exit status first.
    if (_childExitStatus != 0)
    {
        setFail(
            result,
            "CGI script exited with status " +
                intToString(_childExitStatus),
            500
        );
        return;
    }

    // Find header/body separator.
    size_t crlf = output.find("\r\n\r\n");
    size_t lf = output.find("\n\n");

    size_t headerEnd = std::string::npos;
    size_t sepLen = 0;

    if (crlf != std::string::npos &&
        (lf == std::string::npos || crlf < lf))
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
        setFail(
            result,
            "CGI script did not output valid headers",
            500
        );
        return;
    }

    std::string headerStr = output.substr(0, headerEnd);
    result.body.swap(output);                 // move, don't copy
    result.body.erase(0, headerEnd + sepLen);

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
        else if (lkey == "content-length" ||
                 lkey == "connection" ||
                 lkey == "transfer-encoding")
        {
            // These headers are generated by the server.
        }
        else
        {
            if (lkey == "location")
                hasLocation = true;

            otherHeaders.push_back(key + ": " + value);
        }
    }

    // A script that only sends Location is a redirect.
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

    return;
}

void CGI::closePipes()
{
    if (_inPipe[0] != -1)
    {
        close(_inPipe[0]);
        _inPipe[0] = -1;
    }

    if (_inPipe[1] != -1)
    {
        close(_inPipe[1]);
        _inPipe[1] = -1;
    }

    if (_outPipe[0] != -1)
    {
        close(_outPipe[0]);
        _outPipe[0] = -1;
    }

    if (_outPipe[1] != -1)
    {
        close(_outPipe[1]);
        _outPipe[1] = -1;
    }
}

void CGI::killChild()
{
    if (_pid > 0)
    {
        kill(_pid, SIGKILL);

        int status = 0;

        while (waitpid(_pid, &status, 0) < 0 && errno == EINTR)
        {
        }

        _pid = -1;
    }
}

std::string CGI::intToString(int n)
{
    std::ostringstream ss;
    ss << n;
    return ss.str();
}
