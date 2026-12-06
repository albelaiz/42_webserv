
/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   CGI.hpp                                            :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: imatouil <yaamaich@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/27 21:06:06 by yaamaich          #+#    #+#             */
/*   Updated: 2026/11/29 22:55:24 by imatouil         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef CGI_HPP
#define CGI_HPP

#include <string>
#include <map>
#include <vector>
#include <ctime>
#include <sys/types.h>

class CGI
{
public:
    struct Result
    {
        bool        ready;
        int         statusCode;
        std::string headers;
        std::string body;

        Result() : ready(false), statusCode(0) {}
    };

    struct Config
    {
        std::string scriptPath;
        std::string interpreter;
        std::string method;
        std::string queryString;
        std::string body;
        std::string contentType;
        std::string remoteAddr;
        std::string remotePort;
        std::string serverName;
        std::string serverPort;
        std::string serverSoftware;
        std::string requestUri;
        std::string documentRoot;
        std::string pathInfo;
        std::string pathTranslated;
        std::map<std::string, std::string> httpHeaders;
    };

    static const int    CGI_TIMEOUT_SECONDS = 30;
    static const int    CGI_BUFFER_SIZE = 65536;
    static const size_t CGI_MAX_OUTPUT_SIZE = 512UL * 1024 * 1024;

    CGI();
    ~CGI();

    bool   start(Config& config);
    int    getInputFd() const;
    int    getOutputFd() const;
    Result handleEvents(short inEvents, short outEvents);

    static std::string intToString(int n);

private:
    pid_t       _pid;
    int         _inFd;
    int         _outFd;
    Config      _config;
    size_t      _bodySent;
    std::string _output;
    time_t      _startTime;
    bool        _exitOk;

    CGI(const CGI&);
    CGI& operator=(const CGI&);


    static std::vector<std::string> buildEnvironment(const Config& config);
    void        writeBody(short revents);
    bool        readOutput(short revents);
    void        parseOutput(Result& result);
    bool        childExited();
    static void killProcessTree(pid_t pid);

    static std::string toLower(const std::string& s);
    static std::string trim(const std::string& s);
    static const char* reasonPhrase(int code);
    static void        setFail(Result& r, int code);
    static void        closeInheritedFds();
    static void        setNonBlock(int fd);
    static void        closeFd(int& fd);
};

#endif
