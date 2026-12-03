#include "../../includes/CGI.hpp"
#include <sstream>

void CGI::parseOutput(Result& r)
{
    size_t end = _output.find("\r\n\r\n");
    size_t sepLen = 4;
    size_t lf = _output.find("\n\n");
    if (lf < end)
    {
        end = lf;
        sepLen = 2;
    }
    if (!_exitOk || end == std::string::npos)
        return setFail(r, 500);

    std::istringstream lines(_output.substr(0, end));
    _output.erase(0, end + sepLen);
    r.body.swap(_output);

    int status = 200;
    std::string reason;
    std::string type = "text/html";
    std::string extra;
    bool hasStatus = false;
    std::string line;
    while (std::getline(lines, line))
    {
        size_t colon = line.find(':');
        if (colon == std::string::npos)
            return setFail(r, 500);
        std::string name = trim(line.substr(0, colon));
        std::string key = toLower(name);
        std::string value = trim(line.substr(colon + 1));

        if (key == "status")
        {
            std::istringstream ss(value);
            ss >> status;
            std::getline(ss, reason);
            reason = trim(reason);
            if (status < 100 || status > 599)
                return setFail(r, 500);
            hasStatus = true;
        }
        else if (key == "content-type")
            type = value;
        else if (key != "content-length" && key != "connection"
                 && key != "transfer-encoding")
        {
            if (key == "location" && !hasStatus)
                status = 302;
            extra += name + ": " + value + "\r\n";
        }
    }
    if (reason.empty())
        reason = reasonPhrase(status);

    std::ostringstream h;
    h << "HTTP/1.1 " << status << " " << reason << "\r\n"
      << "Content-Type: " << type << "\r\n"
      << "Content-Length: " << r.body.size() << "\r\n"
      << "Connection: close\r\n" << extra << "\r\n";
    r.statusCode = status;
    r.headers = h.str();
    r.ready = true;
}
