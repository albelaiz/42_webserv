/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   CGI.hpp                                            :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: yaamaich <yaamaich@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/27 21:06:06 by yaamaich          #+#    #+#             */
/*   Updated: 2026/11/27 21:06:17 by yaamaich         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef CGI_HPP
#define CGI_HPP

#include <string>
#include <ctime>
#include <sys/types.h>
#include <map>
#include <vector>

class CGI
{
    public:
        struct Result
        {
            bool        ready;
            int         statusCode;
            std::string headers;
            std::string body;
            bool        error;
            std::string errorMsg;

            Result() : ready(false), statusCode(0), error(false) {}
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

            Config() {}
        };

        static const int CGI_TIMEOUT_SECONDS = 30;
        static const int CGI_BUFFER_SIZE = 8192;

        static std::string intToString(int n);

        CGI();
        ~CGI();

        // Non-blocking CGI execution - returns immediately
        // Call poll() repeatedly until ready
        bool start(const Config& config);
        Result poll();  // Check if CGI is done, returns result when ready

        // Cleanup - call when done or on error
        void cleanup();

        // Getters for pollfd integration
        int getPollFd() const;
        short getPollEvents() const;
        void setPollEvents(short events);

    private:
        enum State
        {
            STATE_IDLE,
            STATE_WRITING_BODY,
            STATE_READING_OUTPUT,
            STATE_WAITING_CHILD,
            STATE_DONE,
            STATE_ERROR
        };

        pid_t       _pid;
        int         _inPipe[2];   // [0] = read, [1] = write (stdin of child)
        int         _outPipe[2];  // [0] = read (stdout of child), [1] = write
        State       _state;
        Config      _config;
        std::string _outputBuffer;
        size_t      _bodyWritten;
        time_t      _startTime;
        short       _pollEvents;
        int         _childExitStatus;

        // Helper functions
        static char** buildEnvironment(const Config& config);
        static void freeEnvironment(char** envp);
        static std::string getEnv(const std::map<std::string, std::string>& m, const std::string& key, const std::string& def = "");
        bool writeBodyNonBlocking();
        bool readOutputNonBlocking();
        bool checkChildExit();
        Result parseCGIOutput(const std::string& output);
        void closePipes();
        void killChild();
};

#endif