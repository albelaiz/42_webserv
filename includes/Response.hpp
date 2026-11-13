#ifndef RESPONSE_HPP
#define RESPONSE_HPP

#include <string>
#include "Request.hpp"
#include "ConfigData.hpp"

class Response {
private:
    int         _statusCode;
    std::string _statusMessage;
    std::string _body;
    std::string _contentType;

    std::string readFile(const std::string& path);
    std::string intToString(int n) const;

public:
    Response();
    ~Response();

    void build(const Request& req, const ServerConfig* config);
    std::string serialize() const;
};

#endif