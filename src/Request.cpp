#include "../includes/Request.hpp"
#include <cctype>
#include <cstdlib>

Request::Request() : _isComplete(false) {}

Request::Request(const Request& other)
    : _method(other._method),
      _uri(other._uri),
      _path(other._path),
      _query(other._query),
      _version(other._version),
      _headers(other._headers),
      _body(other._body),
      _isComplete(other._isComplete) {}

Request& Request::operator=(const Request& other) {
    if (this != &other) {
        _method = other._method;
        _uri = other._uri;
        _path = other._path;
        _query = other._query;
        _version = other._version;
        _headers = other._headers;
        _body = other._body;
        _isComplete = other._isComplete;
    }
    return *this;
}

Request::~Request() {}

std::string Request::toLower(const std::string& s) {
    std::string r = s;
    for (size_t i = 0; i < r.size(); i++)
        r[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(r[i])));
    return r;
}

// "GET /page?x=1 HTTP/1.1"  ->  method, uri, version (+ path / query)
bool Request::parseRequestLine(const std::string& line) {
    std::stringstream ss(line);
    std::string extra;
    if (!(ss >> _method >> _uri >> _version))
        return false;
    if (ss >> extra)                              // more than 3 words -> bad
        return false;
    if (_version.compare(0, 5, "HTTP/") != 0)     // must look like HTTP/1.1
        return false;
    if (_uri[0] != '/')
        return false;

    size_t q = _uri.find('?');
    if (q == std::string::npos) {
        _path = _uri;
        _query = "";
    } else {
        _path = _uri.substr(0, q);
        _query = _uri.substr(q + 1);
    }
    return true;
}

// "Host: localhost:8080" -> _headers["host"] = "localhost:8080"
bool Request::parseHeaderLine(const std::string& line) {
    size_t colon = line.find(':');
    if (colon == std::string::npos || colon == 0)
        return false;

    std::string key = toLower(line.substr(0, colon));   // headers are case-insensitive
    std::string value = line.substr(colon + 1);

    size_t start = value.find_first_not_of(" \t");
    if (start == std::string::npos)
        value = "";
    else
        value = value.substr(start);

    size_t end = value.find_last_not_of(" \t\r");
    if (end == std::string::npos)
        value = "";
    else
        value = value.substr(0, end + 1);

    _headers[key] = value;
    return true;
}

// Transfer-Encoding: chunked  ->  "5\r\nhello\r\n0\r\n\r\n"  ->  "hello"
bool Request::decodeChunked(const std::string& data, size_t pos) {
    _body.clear();
    while (true) {
        size_t eol = data.find("\r\n", pos);
        if (eol == std::string::npos)
            return false;
        std::string sizeStr = data.substr(pos, eol - pos);
        size_t semi = sizeStr.find(';');
        if (semi != std::string::npos)
            sizeStr = sizeStr.substr(0, semi);
        if (sizeStr.empty())
            return false;
        char* end;
        unsigned long size = std::strtoul(sizeStr.c_str(), &end, 16);
        if (*end != '\0')
            return false;
        pos = eol + 2;
        if (size == 0)
            return true;
        if (size > data.size() || data.size() - pos < size + 2)
            return false;                         // also stops a size_t overflow
        if (data.compare(pos + size, 2, "\r\n") != 0)
            return false;                         // chunk must end with CRLF
        _body.append(data, pos, size);
        pos += size + 2;
    }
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
        if (!headerLine.empty() && !parseHeaderLine(headerLine))
            return false;                         // malformed header -> 400
        start = lineEnd + 2;
    }

    size_t bodyStart = headerEnd + 4;

    if (toLower(getHeader("transfer-encoding")) == "chunked") {
        if (!decodeChunked(rawBuffer, bodyStart))
            return false;
    } else {
        std::string cl = getHeader("content-length");
        if (!cl.empty()) {
            if (cl.find_first_not_of("0123456789") != std::string::npos)
                return false;
            unsigned long len = std::strtoul(cl.c_str(), NULL, 10);
            if (rawBuffer.size() - bodyStart >= len)
                _body.assign(rawBuffer, bodyStart, len);
            // else: body too big / not fully read, Response will answer 413
        }
    }

    _isComplete = true;
    return true;
}

const std::string& Request::getMethod() const { return _method; }
const std::string& Request::getUri() const { return _uri; }
const std::string& Request::getPath() const { return _path; }
const std::string& Request::getQuery() const { return _query; }
const std::string& Request::getBody() const { return _body; }
void Request::swapBody(std::string& other) { _body.swap(other); }

const std::map<std::string, std::string>& Request::getHeaders() const
{
    return _headers;
}

bool Request::isComplete() const { return _isComplete; }

std::string Request::getHeader(const std::string& key) const {
    std::map<std::string, std::string>::const_iterator it = _headers.find(toLower(key));
    if (it != _headers.end())
        return it->second;
    return "";
}