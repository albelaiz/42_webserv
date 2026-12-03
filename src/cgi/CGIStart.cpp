#include "../../includes/CGI.hpp"
#include <unistd.h>
#include <csignal>
#include <cstdlib>
#include <ctime>
#include <new>

bool CGI::start(Config& config)
{
    try
    {
        std::string body;
        body.swap(config.body);
        _config = config;
        _config.body.swap(body);

        const char* pwd = std::getenv("PWD");
        if (pwd != NULL && pwd[0] == '/')
        {
            if (!_config.interpreter.empty() && _config.interpreter[0] != '/')
                _config.interpreter = std::string(pwd) + "/" + _config.interpreter;
            if (!_config.scriptPath.empty() && _config.scriptPath[0] != '/')
                _config.scriptPath = std::string(pwd) + "/" + _config.scriptPath;
            if (!_config.pathTranslated.empty() && _config.pathTranslated[0] != '/')
                _config.pathTranslated = std::string(pwd) + "/" + _config.pathTranslated;
            if (!_config.documentRoot.empty() && _config.documentRoot[0] != '/')
                _config.documentRoot = std::string(pwd) + "/" + _config.documentRoot;
        }

        size_t slash = _config.scriptPath.rfind('/');
        std::string dir = _config.scriptPath.substr(0, slash + 1);
        std::string file = _config.scriptPath.substr(slash + 1);

        std::vector<std::string> env = buildEnvironment(_config);
        std::vector<char*> envp;
        for (size_t i = 0; i < env.size(); ++i)
            envp.push_back(const_cast<char*>(env[i].c_str()));
        envp.push_back(NULL);

        char* argv[3];
        argv[0] = const_cast<char*>(_config.interpreter.c_str());
        argv[1] = const_cast<char*>(file.c_str());
        argv[2] = NULL;

        int in[2];
        int out[2];
        if (pipe(in) < 0)
            return false;
        if (pipe(out) < 0)
        {
            close(in[0]);
            close(in[1]);
            return false;
        }

        std::signal(SIGPIPE, SIG_IGN);
        _pid = fork();
        if (_pid == 0)
        {
            std::signal(SIGPIPE, SIG_DFL);
            if (dup2(in[0], STDIN_FILENO) < 0 || dup2(out[1], STDOUT_FILENO) < 0)
                _exit(1);
            close(in[0]);
            close(in[1]);
            close(out[0]);
            close(out[1]);
            if (!dir.empty() && chdir(dir.c_str()) < 0)
                _exit(1);
            execve(argv[0], argv, &envp[0]);
            _exit(1);
        }


        close(in[0]);
        close(out[1]);
        _inFd = in[1];
        _outFd = out[0];
        if (_pid < 0)
            return false;


        setNonBlock(_inFd);
        setNonBlock(_outFd);
        setCloexec(_inFd);
        setCloexec(_outFd);

        if (_config.body.empty())
            closeFd(_inFd);
        _startTime = std::time(NULL);
        return true;
    }
    catch (const std::bad_alloc&)
    {
        return false;
    }
}