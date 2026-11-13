#include "../includes/Response.hpp"
#include <fstream>
#include <sstream>

Response::Response() : _statusCode(200), _statusMessage("OK"), _contentType("text/html") {}
Response::~Response() {}

std::string Response::intToString(int n) const {
    std::stringstream ss;
    ss << n;
    return ss.str();
}

std::string Response::readFile(const std::string& path) {
    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file.is_open()) {
        _statusCode = 404;
        _statusMessage = "Not Found";
        return "<html><body><h1>404 Not Found</h1></body></html>";
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

void Response::build(const Request& req, const ServerConfig* config) {
    std::string uri = req.getUri();
    std::string root = "./www";

    // Match against config locations if available
    if (config) {
        for (size_t i = 0; i < config->_locatios.size(); i++) {
            if (uri.find(config->_locatios[i]._path) == 0) {
                root = config->_locatios[i]._root;
                break;
            }
        }
    }

    if (uri == "/")
        uri = "/index.html";

    std::string filePath = root + (uri[0] == '/' ? uri : "/" + uri);
    _body = readFile(filePath);
}

std::string Response::serialize() const {
    std::stringstream ss;
    ss << "HTTP/1.1 " << _statusCode << " " << _statusMessage << "\r\n";
    ss << "Content-Type: " << _contentType << "\r\n";
    ss << "Content-Length: " << intToString(_body.size()) << "\r\n";
    ss << "Connection: close\r\n";
    ss << "\r\n";
    ss << _body;
    return ss.str();
}