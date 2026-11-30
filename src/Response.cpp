#include "../includes/Response.hpp"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

/* ------------------------- OCF ------------------------- */

Response::Response() : _statusCode(200), _statusMessage("OK"), _contentType("text/html") {}

Response::Response(const Response& other)
    : _statusCode(other._statusCode),
      _statusMessage(other._statusMessage),
      _body(other._body),
      _contentType(other._contentType),
      _extraHeaders(other._extraHeaders) {}

Response& Response::operator=(const Response& other) {
    if (this != &other) {
        _statusCode = other._statusCode;
        _statusMessage = other._statusMessage;
        _body = other._body;
        _contentType = other._contentType;
        _extraHeaders = other._extraHeaders;
    }
    return *this;
}

Response::~Response() {}

/* ------------------------ helpers ------------------------ */

std::string Response::intToString(unsigned long n) {
    std::stringstream ss;
    ss << n;
    return ss.str();
}

std::string Response::statusText(int code) {
    switch (code) {
        case 200: return "OK";
        case 201: return "Created";
        case 204: return "No Content";
        case 301: return "Moved Permanently";
        case 400: return "Bad Request";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 413: return "Payload Too Large";
        case 500: return "Internal Server Error";
        default:  return "Unknown";
    }
}

std::string Response::getMimeType(const std::string& path) {
    size_t dot = path.rfind('.');
    if (dot == std::string::npos)
        return "application/octet-stream";
    std::string ext = path.substr(dot + 1);
    for (size_t i = 0; i < ext.size(); i++)
        ext[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(ext[i])));

    if (ext == "html" || ext == "htm") return "text/html";
    if (ext == "css")  return "text/css";
    if (ext == "js")   return "application/javascript";
    if (ext == "json") return "application/json";
    if (ext == "txt")  return "text/plain";
    if (ext == "xml")  return "application/xml";
    if (ext == "png")  return "image/png";
    if (ext == "jpg" || ext == "jpeg") return "image/jpeg";
    if (ext == "gif")  return "image/gif";
    if (ext == "ico")  return "image/x-icon";
    if (ext == "svg")  return "image/svg+xml";
    if (ext == "pdf")  return "application/pdf";
    return "application/octet-stream";
}

// read a whole file (binary). false if it cannot be opened.
bool Response::readFile(const std::string& path, std::string& out) {
    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file.is_open())
        return false;
    std::stringstream buffer;
    buffer << file.rdbuf();
    out = buffer.str();
    return true;
}

// longest matching location (so "/upload" beats "/")
const LocationConfig* Response::findLocation(const ServerConfig& cfg, const std::string& path) {
    const LocationConfig* best = NULL;
    size_t bestLen = 0;
    for (size_t i = 0; i < cfg._locatios.size(); i++) {
        const std::string& lp = cfg._locatios[i]._path;
        bool match = false;
        if (lp == "/")
            match = true;
        else if (path.compare(0, lp.size(), lp) == 0) {
            // must stop on a '/' boundary: "/up" must not match "/upload"
            if (path.size() == lp.size() || lp[lp.size() - 1] == '/' || path[lp.size()] == '/')
                match = true;
        }
        if (match && (best == NULL || lp.size() > bestLen)) {
            best = &cfg._locatios[i];
            bestLen = lp.size();
        }
    }
    return best;
}

size_t Response::bodyLimit(const ServerConfig& cfg, const std::string& path) {
    const LocationConfig* loc = findLocation(cfg, path);
    if (loc && loc->_hasClientMaxBodySize)
        return loc->_clientMaxBodySize;
    return cfg._clientMaxBodySize;
}

bool Response::isMethodAllowed(const LocationConfig& loc, const std::string& method) {
    return std::find(loc._allowedMethods.begin(), loc._allowedMethods.end(), method)
           != loc._allowedMethods.end();
}

void Response::setStatus(int code) {
    _statusCode = code;
    _statusMessage = statusText(code);
}

// error page from config (error_page 404 /errors/404.html) or a built-in one
void Response::setError(int code, const ServerConfig& cfg, const std::string& root) {
    setStatus(code);
    _contentType = "text/html";
    std::map<int, std::string>::const_iterator it = cfg._errorPages.find(code);
    if (it != cfg._errorPages.end() && !it->second.empty()) {
        std::string full = root;
        if (it->second[0] != '/')
            full += "/";
        full += it->second;
        if (readFile(full, _body))
            return;
    }
    _body = "<html><body><h1>" + intToString(code) + " " + _statusMessage + "</h1></body></html>";
}

void Response::setRedirect(const std::string& url) {
    setStatus(301);
    _contentType = "text/html";
    _extraHeaders += "Location: " + url + "\r\n";
    _body = "<html><body><h1>301 Moved Permanently</h1></body></html>";
}

/* ------------------------- GET ------------------------- */

void Response::serveFile(const std::string& fsPath, const LocationConfig& loc, const ServerConfig& cfg) {
    if (access(fsPath.c_str(), R_OK) != 0 || !readFile(fsPath, _body)) {
        setError(403, cfg, loc._root);
        return;
    }
    setStatus(200);
    _contentType = getMimeType(fsPath);
}

void Response::buildAutoindex(const std::string& fsPath, const std::string& path,
                              const LocationConfig& loc, const ServerConfig& cfg) {
    DIR* dir = opendir(fsPath.c_str());
    if (!dir) {
        setError(403, cfg, loc._root);
        return;
    }
    std::string html = "<html><body><h1>Index of " + path + "</h1><ul>";
    struct dirent* entry;
    while ((entry = readdir(dir)) != NULL) {
        std::string name = entry->d_name;
        if (name == ".")
            continue;
        html += "<li><a href=\"" + path + name + "\">" + name + "</a></li>";
    }
    closedir(dir);
    html += "</ul></body></html>";
    setStatus(200);
    _contentType = "text/html";
    _body = html;
}

void Response::handleGet(const std::string& fsPath, const std::string& path,
                         const LocationConfig& loc, const ServerConfig& cfg) {
    struct stat st;

    if (stat(fsPath.c_str(), &st) != 0) {
        setError(404, cfg, loc._root);
        return;
    }

    if (S_ISDIR(st.st_mode)) {
        // Search for the configured index file first
        if (!loc._index.empty()) {
            std::string idx = fsPath;

            if (!idx.empty() && idx[idx.size() - 1] != '/')
                idx += "/";

            idx += loc._index;

            struct stat st2;
            if (stat(idx.c_str(), &st2) == 0 && S_ISREG(st2.st_mode)) {
                if (path.empty() || path[path.size() - 1] != '/') {
                    setRedirect(path + "/");
                    return;
                }

                serveFile(idx, loc, cfg);
                return;
            }
        }

        // No index file found
        if (loc._autoindex) {
            buildAutoindex(fsPath, path, loc, cfg);
            return;
        }

        setError(404, cfg, loc._root);
        return;
    }

    if (S_ISREG(st.st_mode)) {
        serveFile(fsPath, loc, cfg);
        return;
    }

    setError(404, cfg, loc._root);
}

/* ------------------------- POST ------------------------ */

void Response::handlePost(const Request& req, const std::string& path,
                          const LocationConfig& loc, const ServerConfig& cfg) {
    if (loc._uploadStor.empty()) {                   // no upload_path: just acknowledge
        setStatus(200);
        _contentType = "text/html";
        _body = "<html><body><h1>POST received</h1><p>"
                + intToString(req.getBody().size()) + " bytes</p></body></html>";
        return;
    }

    std::string name = path.substr(path.rfind('/') + 1);
    if (name.empty() || path == loc._path) {         // POST /upload -> generate a name
        static unsigned long counter = 0;
        counter++;
        name = "upload_" + intToString(static_cast<unsigned long>(std::time(NULL)))
               + "_" + intToString(counter);
    }

    std::string target = loc._uploadStor + "/" + name;
    std::ofstream out(target.c_str(), std::ios::binary);
    if (!out.is_open()) {
        setError(500, cfg, loc._root);
        return;
    }
    out.write(req.getBody().data(), req.getBody().size());
    out.close();

    setStatus(201);
    _contentType = "text/html";
    _body = "<html><body><h1>201 Created</h1><p>" + name + "</p></body></html>";
}

/* ------------------------ DELETE ----------------------- */

void Response::handleDelete(const std::string& fsPath, const LocationConfig& loc, const ServerConfig& cfg) {
    struct stat st;
    if (stat(fsPath.c_str(), &st) != 0) {
        setError(404, cfg, loc._root);
        return;
    }
    if (S_ISDIR(st.st_mode) || std::remove(fsPath.c_str()) != 0) {
        setError(403, cfg, loc._root);
        return;
    }
    setStatus(204);
    _body = "";
}



int Response::prepareCGIConfig(
    const Request& req,
    const ServerConfig* config,
    CGI::Config& cgiConfig,
    const std::string& remoteAddr,
    const std::string& remotePort)
{
    if (!config) {
        setStatus(500);
        _body = "Internal Server Error";
        return -1;
    }

    const std::string& path = req.getPath();
    const LocationConfig* loc = findLocation(*config, path);

    if (!loc)
        return 0;

    if (!loc->_redirect.empty())
        return 0;

    if (path.find("..") != std::string::npos) {
        setError(403, *config, loc->_root);
        return -1;
    }

    if (!isMethodAllowed(*loc, req.getMethod())) {
        setError(405, *config, loc->_root);
        return -1;
    }

    unsigned long declared = std::strtoul(
        req.getHeader("content-length").c_str(), NULL, 10);

    size_t maxBody = config->_clientMaxBodySize;

    if (loc->_hasClientMaxBodySize)
        maxBody = loc->_clientMaxBodySize;

    if (declared > maxBody || req.getBody().size() > maxBody) {
        setError(413, *config, loc->_root);
        return -1;
    }

    std::string fsPath = loc->_root
        + path.substr(loc->_path.size());

    if (fsPath.empty())
        fsPath = loc->_root;

    size_t dot = fsPath.rfind('.');
    if (dot == std::string::npos)
        return 0;

    std::string extension = fsPath.substr(dot);

    std::map<std::string, std::string>::const_iterator it =
        loc->_cgi.find(extension);

    if (it == loc->_cgi.end())
        return 0;

    struct stat st;
    if (stat(fsPath.c_str(), &st) != 0) {
        // A POST to a not-yet-existing script (e.g. /directory/youpla.bla) is
        // still handed to the CGI as long as its directory exists: the
        // interpreter (cgi_tester) works from PATH_INFO and the body.
        struct stat dst;
        std::string dir = fsPath.substr(0, fsPath.rfind('/'));
        if (req.getMethod() != "POST" || dir.empty()
            || stat(dir.c_str(), &dst) != 0 || !S_ISDIR(dst.st_mode)) {
            setError(404, *config, loc->_root);
            return -1;
        }
    } else if (!S_ISREG(st.st_mode) || access(fsPath.c_str(), R_OK) != 0) {
        setError(403, *config, loc->_root);
        return -1;
    }

    if (access(it->second.c_str(), X_OK) != 0) {
        setStatus(500);
        _body = "CGI interpreter is not executable";
        return -1;
    }

    cgiConfig.scriptPath = fsPath;
    cgiConfig.interpreter = it->second;
    cgiConfig.method = req.getMethod();
    // body is moved in by the caller (Request::swapBody): no 100MB copy
    cgiConfig.contentType = req.getHeader("content-type");
    cgiConfig.remoteAddr = remoteAddr;
    cgiConfig.remotePort = remotePort;
    cgiConfig.serverPort = intToString(config->_port);
    cgiConfig.serverSoftware = "Webserv";
    cgiConfig.documentRoot = loc->_root;
    cgiConfig.requestUri = path;
    cgiConfig.pathInfo = path;      // cgi_tester requires PATH_INFO
    cgiConfig.pathTranslated = fsPath;

    // Host header
    cgiConfig.serverName = req.getHeader("host");

    // Query string is extracted from the request URI.
    std::string uri = req.getUri();
    size_t queryPos = uri.find('?');

    if (queryPos != std::string::npos)
        cgiConfig.queryString = uri.substr(queryPos + 1);
    else
        cgiConfig.queryString.clear();

    cgiConfig.httpHeaders = req.getHeaders();

    return 1;
}




/* ------------------------- build ----------------------- */

void Response::build(const Request& req, const ServerConfig* config) {
    if (!config) {                                   // should not happen after the init() fix
        setStatus(500);
        _body = "<html><body><h1>500 Internal Server Error</h1></body></html>";
        return;
    }

    const std::string& path = req.getPath();

    // 1. which location?
    const LocationConfig* loc = findLocation(*config, path);
    if (!loc) {
        setError(404, *config, "./www");
        return;
    }
    const std::string& root = loc->_root;

    // 2. redirect (return ...;)
    if (!loc->_redirect.empty()) {
        setRedirect(loc->_redirect);
        return;
    }

    // 3. path traversal
    if (path.find("..") != std::string::npos) {
        setError(403, *config, root);
        return;
    }

    // 4. method allowed in this location?
    if (!isMethodAllowed(*loc, req.getMethod())) {
        setError(405, *config, root);
        std::string allow;
        for (size_t i = 0; i < loc->_allowedMethods.size(); i++) {
            if (i > 0)
                allow += ", ";
            allow += loc->_allowedMethods[i];
        }
        _extraHeaders += "Allow: " + allow + "\r\n";
        return;
    }

    // 5. body too big?
    unsigned long declared = std::strtoul(req.getHeader("content-length").c_str(), NULL, 10);
    size_t maxBody = bodyLimit(*config, path);
    if (declared > maxBody || req.getBody().size() > maxBody) {
        setError(413, *config, root);
        return;
    }

   std::string fsPath;

    if (path.compare(0, loc->_path.size(), loc->_path) == 0) {
        fsPath = root + path.substr(loc->_path.size());

        if (fsPath.empty())
            fsPath = root;
    } else {
        fsPath = root + path;
    }

    // 6. (CGI hook goes HERE, Yahya: if path ends with an extension in loc->_cgi -> run CGI and return)

    // 7. dispatch by method
    if (req.getMethod() == "GET")
        handleGet(fsPath, path, *loc, *config);
    else if (req.getMethod() == "POST")
        handlePost(req, path, *loc, *config);
    else if (req.getMethod() == "DELETE")
        handleDelete(fsPath, *loc, *config);
    else
        setError(405, *config, root);
}

std::string Response::serialize() const {
    std::string r = "HTTP/1.1 " + intToString(_statusCode) + " " + _statusMessage + "\r\n";
    r += "Content-Type: " + _contentType + "\r\n";
    r += "Content-Length: " + intToString(_body.size()) + "\r\n";
    r += _extraHeaders;
    r += "Connection: close\r\n";
    r += "\r\n";
    r += _body;
    return r;
}