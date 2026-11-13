#ifndef REQUEST_HPP
#define REQUEST_HPP

#include <string>
#include <map>
#include <sstream>

class Request {
private:
    std::string                         _method;
    std::string                         _uri;
    std::string                         _version;
    std::map<std::string, std::string>  _headers;
    std::string                         _body;
    bool                                _isComplete;

    bool parseRequestLine(const std::string& line);
    bool parseHeaderLine(const std::string& line);

public:
    Request();
    ~Request();

    bool parse(const std::string& rawBuffer);

    // Getters
    const std::string& getMethod() const;
    const std::string& getUri() const;
    const std::string& getBody() const;
    std::string        getHeader(const std::string& key) const;
    bool               isComplete() const;
};

#endif