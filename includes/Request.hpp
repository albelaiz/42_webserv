#ifndef REQUEST_HPP
#define REQUEST_HPP

#include <string>
#include <map>
#include <sstream>

class Request {
private:
    std::string                         _method;
    std::string                         _uri;      // full: /page?x=1
    std::string                         _path;     // /page
    std::string                         _query;    // x=1
    std::string                         _version;
    std::map<std::string, std::string>  _headers;  // keys are lowercase
    std::string                         _body;
    bool                                _isComplete;

    bool                parseRequestLine(const std::string& line);
    bool                parseHeaderLine(const std::string& line);
    bool                decodeChunked(const std::string& data, size_t pos);
    static std::string  toLower(const std::string& s);

public:
    Request();
    Request(const Request& other);
    Request& operator=(const Request& other);
    ~Request();

    bool parse(const std::string& rawBuffer);

    // Getters
    const std::string& getMethod() const;
    const std::string& getUri() const;
    const std::string& getPath() const;
    const std::string& getQuery() const;
    const std::string& getBody() const;
    void               swapBody(std::string& other); // steal the body, no copy
    std::string        getHeader(const std::string& key) const;
    const std::map<std::string, std::string>& getHeaders() const;
    bool               isComplete() const;
};

#endif