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

Response::Response()
    : _statusCode(200), _statusMessage("OK"), _contentType("text/html") {}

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

/* ------------------------ HELPERS ------------------------ */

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
        case 302: return "Found";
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

    for (size_t i = 0; i < ext.size(); i++) {
        ext[i] = static_cast<char>(
            std::tolower(static_cast<unsigned char>(ext[i])));
    }

    if (ext == "html" || ext == "htm") return "text/html";
    if (ext == "css") return "text/css";
    if (ext == "js") return "application/javascript";
    if (ext == "json") return "application/json";
    if (ext == "txt") return "text/plain";
    if (ext == "xml") return "application/xml";
    if (ext == "png") return "image/png";
    if (ext == "jpg" || ext == "jpeg") return "image/jpeg";
    if (ext == "gif") return "image/gif";
    if (ext == "ico") return "image/x-icon";
    if (ext == "svg") return "image/svg+xml";
    if (ext == "pdf") return "application/pdf";

    return "application/octet-stream";
}

bool Response::readFile(const std::string& path, std::string& out) {
    std::ifstream file(path.c_str(), std::ios::binary);

    if (!file.is_open())
        return false;

    std::stringstream buffer;
    buffer << file.rdbuf();

    if (file.bad())
        return false;

    out = buffer.str();
    return true;
}

static std::string buildFilesystemPath(
    const std::string& root,
    const std::string& location,
    const std::string& requestPath)
{
    std::string relativePath = requestPath;

    if (location != "/" &&
        requestPath.compare(0, location.size(), location) == 0) {
        relativePath = requestPath.substr(location.size());
    }

    while (!relativePath.empty() && relativePath[0] == '/')
        relativePath.erase(0, 1);

    std::string result = root;

    if (!result.empty() && result[result.size() - 1] != '/')
        result += "/";

    result += relativePath;

    return result;
}

const LocationConfig* Response::findLocation(
    const ServerConfig& cfg,
    const std::string& path)
{
    const LocationConfig* best = NULL;
    size_t bestLen = 0;

    for (size_t i = 0; i < cfg._locatios.size(); i++) {
        const std::string& lp = cfg._locatios[i]._path;
        bool match = false;

        if (lp == "/") {
            match = true;
        }
        else if (path.compare(0, lp.size(), lp) == 0) {
            if (path.size() == lp.size() ||
                lp[lp.size() - 1] == '/' ||
                path[lp.size()] == '/') {
                match = true;
            }
        }

        if (match && (best == NULL || lp.size() > bestLen)) {
            best = &cfg._locatios[i];
            bestLen = lp.size();
        }
    }

    return best;
}

size_t Response::bodyLimit(
    const ServerConfig& cfg,
    const std::string& path)
{
    const LocationConfig* loc = findLocation(cfg, path);

    if (loc && loc->_hasClientMaxBodySize)
        return loc->_clientMaxBodySize;

    return cfg._clientMaxBodySize;
}
// Does the requested target exist on disk? (used to answer 404 before 405)
static bool targetExists(const std::string& root, const std::string& locPath,
                         const std::string& path)
{
    struct stat st;
    return stat(buildFilesystemPath(root, locPath, path).c_str(), &st) == 0;
}

void Response::setAllowHeader(const LocationConfig& loc)
{
    std::string allow;
    for (size_t i = 0; i < loc._allowedMethods.size(); i++) {
        if (i > 0)
            allow += ", ";
        allow += loc._allowedMethods[i];
    }
    _extraHeaders += "Allow: " + allow + "\r\n";
}

bool Response::isMethodAllowed(
    const LocationConfig& loc,
    const std::string& method)
{
    return std::find(
        loc._allowedMethods.begin(),
        loc._allowedMethods.end(),
        method
    ) != loc._allowedMethods.end();
}

void Response::setStatus(int code) {
    _statusCode = code;
    _statusMessage = statusText(code);
}

/* ------------------------ ERROR HANDLING ------------------------ */

void Response::setError(
    int code,
    const ServerConfig& cfg,
    const std::string& root)
{
    setStatus(code);
    _contentType = "text/html";

    std::map<int, std::string>::const_iterator it =
        cfg._errorPages.find(code);

    if (it != cfg._errorPages.end() && !it->second.empty()) {
        std::string full;

        if (it->second[0] == '/') {
            full = buildFilesystemPath(root, "/", it->second);
        }
        else {
            full = root;

            if (!full.empty() && full[full.size() - 1] != '/')
                full += "/";

            full += it->second;
        }

        if (readFile(full, _body))
            return;
    }

    _body = "<html><body><h1>" +
            intToString(code) + " " +
            _statusMessage +
            "</h1></body></html>";
}

void Response::setRedirect(const std::string& url) {
    setStatus(301);
    _contentType = "text/html";
    _extraHeaders += "Location: " + url + "\r\n";
    _body = "<html><body><h1>301 Moved Permanently</h1></body></html>";
}

/* ------------------------- GET ------------------------- */

void Response::serveFile(
    const std::string& fsPath,
    const LocationConfig& loc,
    const ServerConfig& cfg)
{
    if (access(fsPath.c_str(), R_OK) != 0) {
        setError(403, cfg, loc._root);
        return;
    }

    if (!readFile(fsPath, _body)) {
        setError(403, cfg, loc._root);
        return;
    }

    setStatus(200);
    _contentType = getMimeType(fsPath);
}

void Response::buildAutoindex(
    const std::string& fsPath,
    const std::string& path,
    const LocationConfig& loc,
    const ServerConfig& cfg)
{
    DIR* dir = opendir(fsPath.c_str());

    if (!dir) {
        setError(403, cfg, loc._root);
        return;
    }

    std::string base = path;

    if (base.empty() || base[base.size() - 1] != '/')
        base += "/";

    std::string html =
        "<html><body><h1>Index of " + path + "</h1><ul>";

    struct dirent* entry;

    while ((entry = readdir(dir)) != NULL) {
        std::string name = entry->d_name;

        if (name == "." || name == "..")
            continue;

        html += "<li><a href=\"" + base + name + "\">" + name + "</a></li>";
    }

    closedir(dir);

    html += "</ul></body></html>";

    setStatus(200);
    _contentType = "text/html";
    _body = html;
}

void Response::handleGet(
    const std::string& fsPath,
    const std::string& path,
    const LocationConfig& loc,
    const ServerConfig& cfg)
{
    struct stat st;

    if (stat(fsPath.c_str(), &st) != 0) {
        setError(404, cfg, loc._root);
        return;
    }

    if (S_ISDIR(st.st_mode)) {
        if (!loc._index.empty()) {
            std::string idx = fsPath;

            if (!idx.empty() && idx[idx.size() - 1] != '/')
                idx += "/";

            idx += loc._index;

            struct stat st2;

            if (stat(idx.c_str(), &st2) == 0 &&
                S_ISREG(st2.st_mode)) {

                if (path.empty() || path[path.size() - 1] != '/') {
                    setRedirect(path + "/");
                    return;
                }

                serveFile(idx, loc, cfg);
                return;
            }
        }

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

/* ------------------------- POST ------------------------- */

static std::string lowerCopy(const std::string& s)
{
    std::string r = s;
    for (size_t i = 0; i < r.size(); i++)
        r[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(r[i])));
    return r;
}

// Content-Type: multipart/form-data; boundary=----abc  ->  boundary = "----abc"
static bool getBoundary(const std::string& contentType, std::string& boundary)
{
    std::string low = lowerCopy(contentType);
    if (low.compare(0, 19, "multipart/form-data") != 0)
        return false;
    size_t p = low.find("boundary=");
    if (p == std::string::npos)
        return false;
    std::string b = contentType.substr(p + 9);          // keep original case
    if (!b.empty() && b[0] == '"') {
        size_t e = b.find('"', 1);
        if (e == std::string::npos)
            return false;
        b = b.substr(1, e - 1);
    } else {
        size_t e = b.find(';');
        if (e != std::string::npos)
            b = b.substr(0, e);
        size_t last = b.find_last_not_of(" \t");
        b = (last == std::string::npos) ? "" : b.substr(0, last + 1);
    }
    if (b.empty() || b.size() > 200)
        return false;
    boundary = b;
    return true;
}

// Content-Disposition: form-data; name="f"; filename="a b.png"  ->  a b.png
static std::string getFilename(const std::string& partHeaders)
{
    std::string low = lowerCopy(partHeaders);
    size_t p = low.find("filename=");
    if (p == std::string::npos)
        return "";
    std::string v = partHeaders.substr(p + 9);
    if (!v.empty() && v[0] == '"') {
        size_t e = v.find('"', 1);
        return (e == std::string::npos) ? "" : v.substr(1, e - 1);
    }
    size_t e = v.find_first_of("; \t\r\n");
    return (e == std::string::npos) ? v : v.substr(0, e);
}

// never trust a client file name: keep only the last path part, safe characters
static std::string sanitizeFilename(const std::string& raw)
{
    size_t slash = raw.find_last_of("/\\");
    std::string n = (slash == std::string::npos) ? raw : raw.substr(slash + 1);
    std::string out;
    for (size_t i = 0; i < n.size(); i++) {
        unsigned char c = static_cast<unsigned char>(n[i]);
        if (std::isalnum(c) || c == '.' || c == '-' || c == '_')
            out += static_cast<char>(c);
        else
            out += '_';
    }
    if (out.empty() || out == "." || out == "..")
        return "";
    if (out[0] == '.')
        out = "_" + out;
    if (out.size() > 100)
        out = out.substr(out.size() - 100);
    return out;
}

// Splits the multipart body and writes every part that has a filename.
// returns 0 = ok, -1 = malformed body (400), -2 = cannot write (500)
static int saveMultipartFiles(const std::string& body, const std::string& boundary,
                              const std::string& dir, std::vector<std::string>& saved)
{
    const std::string delim = "--" + boundary;
    size_t pos = body.find(delim);
    if (pos == std::string::npos)
        return -1;
    while (true) {
        pos += delim.size();
        if (body.compare(pos, 2, "--") == 0)              // closing delimiter
            break;
        if (body.compare(pos, 2, "\r\n") != 0)
            return -1;
        pos += 2;
        size_t hEnd = body.find("\r\n\r\n", pos);         // end of the part headers
        if (hEnd == std::string::npos)
            return -1;
        std::string headers = body.substr(pos, hEnd - pos);
        size_t dataStart = hEnd + 4;
        size_t next = body.find("\r\n" + delim, dataStart);
        if (next == std::string::npos)
            return -1;

        std::string fname = sanitizeFilename(getFilename(headers));
        if (!fname.empty()) {                              // a file (not a plain text field)
            std::ofstream out((dir + fname).c_str(), std::ios::binary);
            if (!out.is_open())
                return -2;
            out.write(body.data() + dataStart, next - dataStart);
            if (!out.good())
                return -2;
            out.close();
            saved.push_back(fname);
        }
        pos = next + 2;                                    // now on the next delimiter
    }
    return 0;
}

void Response::handlePost(
    const Request& req,
    const std::string& path,
    const LocationConfig& loc,
    const ServerConfig& cfg)
{
    if (loc._uploadStor.empty()) {
        setStatus(200);
        _contentType = "text/html";
        _body = "<html><body><h1>POST received</h1><p>" +
                intToString(req.getBody().size()) +
                " bytes</p></body></html>";
        return;
    }

    std::string dir = loc._uploadStor;
    if (dir[dir.size() - 1] != '/')
        dir += "/";

    // 1) browser form upload: multipart/form-data, extract the real file bytes
    std::string boundary;
    if (getBoundary(req.getHeader("content-type"), boundary)) {
        std::vector<std::string> saved;
        int rc = saveMultipartFiles(req.getBody(), boundary, dir, saved);
        if (rc == -2) {
            setError(500, cfg, loc._root);
            return;
        }
        if (rc == -1 || saved.empty()) {
            setError(400, cfg, loc._root);
            return;
        }
        setStatus(201);
        _contentType = "text/html";
        _body = "<html><body><h1>201 Created</h1><ul>";
        for (size_t i = 0; i < saved.size(); i++)
            _body += "<li>" + saved[i] + "</li>";
        _body += "</ul></body></html>";
        return;
    }

    // 2) raw upload (curl --data-binary): the whole body is the file
    std::string name = path.substr(path.rfind('/') + 1);
    if (name.empty() || path == loc._path) {
        static unsigned long counter = 0;
        counter++;
        name = "upload_" +
               intToString(static_cast<unsigned long>(std::time(NULL))) +
               "_" + intToString(counter);
    }

    std::ofstream out((dir + name).c_str(), std::ios::binary);
    if (!out.is_open()) {
        setError(500, cfg, loc._root);
        return;
    }
    out.write(req.getBody().data(), req.getBody().size());
    if (!out.good()) {
        out.close();
        setError(500, cfg, loc._root);
        return;
    }
    out.close();

    setStatus(201);
    _contentType = "text/html";
    _body = "<html><body><h1>201 Created</h1><p>" + name + "</p></body></html>";
}

/* ------------------------ DELETE ------------------------ */

void Response::handleDelete(
    const std::string& fsPath,
    const LocationConfig& loc,
    const ServerConfig& cfg)
{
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
    _body.clear();
}

/* ------------------------- CGI ------------------------- */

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
        if (!targetExists(loc->_root, loc->_path, path)) {
            setError(404, *config, loc->_root);
            return -1;
        }
        setError(405, *config, loc->_root);
        setAllowHeader(*loc);
        return -1;
    }

    unsigned long declared = std::strtoul(
        req.getHeader("content-length").c_str(),
        NULL,
        10
    );

    size_t maxBody = config->_clientMaxBodySize;

    if (loc->_hasClientMaxBodySize)
        maxBody = loc->_clientMaxBodySize;

    if (declared > maxBody || req.getBody().size() > maxBody) {
        setError(413, *config, loc->_root);
        return -1;
    }

    std::string fsPath = buildFilesystemPath(
        loc->_root,
        loc->_path,
        path
    );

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
        struct stat dst;

        size_t slash = fsPath.rfind('/');

        std::string dir;

        if (slash != std::string::npos)
            dir = fsPath.substr(0, slash);

        if (req.getMethod() != "POST" ||
            dir.empty() ||
            stat(dir.c_str(), &dst) != 0 ||
            !S_ISDIR(dst.st_mode)) {

            setError(404, *config, loc->_root);
            return -1;
        }
    }
    else if (!S_ISREG(st.st_mode) ||
             access(fsPath.c_str(), R_OK) != 0) {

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
    cgiConfig.contentType = req.getHeader("content-type");
    cgiConfig.remoteAddr = remoteAddr;
    cgiConfig.remotePort = remotePort;
    cgiConfig.serverPort = intToString(config->_port);
    cgiConfig.serverSoftware = "Webserv";
    cgiConfig.documentRoot = loc->_root;
    cgiConfig.requestUri = path;
    cgiConfig.pathInfo = path;
    cgiConfig.pathTranslated = fsPath;

    cgiConfig.serverName = req.getHeader("host");

    std::string uri = req.getUri();
    size_t queryPos = uri.find('?');

    if (queryPos != std::string::npos)
        cgiConfig.queryString = uri.substr(queryPos + 1);
    else
        cgiConfig.queryString.clear();

    cgiConfig.httpHeaders = req.getHeaders();

    return 1;
}

/* ------------------------- BUILD ------------------------- */

void Response::build(
    const Request& req,
    const ServerConfig* config)
{
    if (!config) {
        setStatus(500);
        _body = "<html><body><h1>500 Internal Server Error</h1></body></html>";
        return;
    }

    const std::string& path = req.getPath();

    const LocationConfig* loc = findLocation(*config, path);

    if (!loc) {
        setError(404, *config, "./www");
        return;
    }

    const std::string& root = loc->_root;

    if (!loc->_redirect.empty()) {
        std::string::size_type sp = loc->_redirect.find(' ');
        int code = 301;
        std::string url = loc->_redirect;

        if (sp != std::string::npos) {
            code = std::atoi(loc->_redirect.substr(0, sp).c_str());
            url = loc->_redirect.substr(sp + 1);
        }
        setRedirect(url);
        setStatus(code);
        return;
    }

    if (path.find("..") != std::string::npos) {
        setError(403, *config, root);
        return;
    }

    if (!isMethodAllowed(*loc, req.getMethod())) {
        if (!targetExists(root, loc->_path, path)) {
            setError(404, *config, root);
            return;
        }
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

    unsigned long declared = std::strtoul(
        req.getHeader("content-length").c_str(),
        NULL,
        10
    );

    size_t maxBody = bodyLimit(*config, path);

    if (declared > maxBody || req.getBody().size() > maxBody) {
        setError(413, *config, root);
        return;
    }

    std::string fsPath = buildFilesystemPath(
        root,
        loc->_path,
        path
    );

    if (req.getMethod() == "GET") {
        handleGet(fsPath, path, *loc, *config);
    }
    else if (req.getMethod() == "POST") {
        handlePost(req, path, *loc, *config);
    }
    else if (req.getMethod() == "DELETE") {
        handleDelete(fsPath, *loc, *config);
    }
    else {
        setError(405, *config, root);
    }
}

/* ------------------------- SERIALIZE ------------------------- */

std::string Response::serialize() const {
    std::string response =
        "HTTP/1.1 " + intToString(_statusCode) +
        " " + _statusMessage + "\r\n";

    response += "Content-Type: " + _contentType + "\r\n";
    response += "Content-Length: " + intToString(_body.size()) + "\r\n";
    response += _extraHeaders;
    response += "Connection: close\r\n";
    response += "\r\n";
    response += _body;

    return response;
}