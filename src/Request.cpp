#include "../includes/Request.hpp"

Request::Request() : _isComplete(false) {}
Request::~Request() {}

bool Request::parseRequestLine(const std::string& line) {
    std::stringstream ss(line);
    if (!(ss >> _method >> _uri >> _version))
        return false;
    if (!_version.empty() && _version[_version.size() - 1] == '\r')
        _version.erase(_version.size() - 1);
    return true;
}

bool Request::parseHeaderLine(const std::string& line) {
    size_t colon = line.find(':');
    if (colon == std::string::npos)
        return false;

    std::string key = line.substr(0, colon);
    std::string value = line.substr(colon + 1);

    size_t start = value.find_first_not_of(" \t");
    if (start != std::string::npos)
        value = value.substr(start);

    if (!value.empty() && value[value.size() - 1] == '\r')
        value.erase(value.size() - 1);

    _headers[key] = value;
    return true;
}

bool Request::parse(const std::string& rawBuffer) {
    size_t headerEnd = rawBuffer.find("\r\n\r\n");
    if (headerEnd == std::string::npos)
        return false;

    size_t start = 0;
    size_t lineEnd = rawBuffer.find("\r\n", start);
    if (lineEnd == std::string::npos || lineEnd > headerEnd)
        return false;

    if (!parseRequestLine(rawBuffer.substr(0, lineEnd)))
        return false;

    start = lineEnd + 2;

    while (start < headerEnd) {
        lineEnd = rawBuffer.find("\r\n", start);
        if (lineEnd == std::string::npos || lineEnd > headerEnd)
            break;

        std::string headerLine = rawBuffer.substr(start, lineEnd - start);
        if (!headerLine.empty())
            parseHeaderLine(headerLine);

        start = lineEnd + 2;
    }

    std::map<std::string, std::string>::const_iterator it = _headers.find("Content-Length");
    if (it != _headers.end()) {
        std::stringstream ss(it->second);
        size_t contentLength = 0;
        ss >> contentLength;

        size_t bodyStart = headerEnd + 4;
        if (rawBuffer.size() >= bodyStart + contentLength) {
            _body = rawBuffer.substr(bodyStart, contentLength);
        }
    }

    _isComplete = true;
    return true;
}

const std::string& Request::getMethod() const { return _method; }
const std::string& Request::getUri() const { return _uri; }
const std::string& Request::getBody() const { return _body; }
bool Request::isComplete() const { return _isComplete; }

std::string Request::getHeader(const std::string& key) const {
    std::map<std::string, std::string>::const_iterator it = _headers.find(key);
    if (it != _headers.end())
        return it->second;
    return "";
}