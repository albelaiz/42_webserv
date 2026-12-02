
#ifndef RESPONSE_HPP
#define RESPONSE_HPP

#include <string>
#include "Request.hpp"
#include "ConfigData.hpp"
#include "CGI.hpp"

class Response {
private:
    int         _statusCode;
    std::string _statusMessage;
    std::string _body;
    std::string _contentType;
    std::string _extraHeaders;

    static std::string intToString(unsigned long n);
    static std::string statusText(int code);
    static std::string getMimeType(const std::string& path);
    static bool readFile(const std::string& path, std::string& out);
    static bool isMethodAllowed(
        const LocationConfig& loc, const std::string& method);

    void setStatus(int code);
    void setError(int code, const ServerConfig& cfg,
                  const std::string& root);
    void setRedirect(int code, const std::string& url);
    void setMethodNotAllowed(const LocationConfig& loc, const ServerConfig& cfg);

    void serveFile(const std::string& fsPath,
                   const LocationConfig& loc,
                   const ServerConfig& cfg);

    void buildAutoindex(const std::string& fsPath,
                        const std::string& path,
                        const LocationConfig& loc,
                        const ServerConfig& cfg);

    void handleGet(const std::string& fsPath,
                   const std::string& path,
                   const LocationConfig& loc,
                   const ServerConfig& cfg);

    void handlePost(const Request& req,
                    const std::string& path,
                    const LocationConfig& loc,
                    const ServerConfig& cfg);

    void handleDelete(const std::string& fsPath,
                      const LocationConfig& loc,
                      const ServerConfig& cfg);

public:
    static const LocationConfig* findLocation(
        const ServerConfig& cfg, const std::string& path);
    // body limit that applies to `path` (location overrides server)
    static size_t bodyLimit(const ServerConfig& cfg, const std::string& path);

    Response();
    Response(const Response& other);
    Response& operator=(const Response& other);
    ~Response();

    void build(const Request& req, const ServerConfig* config);
    std::string serialize() const;

    // Returns:
    //  1 = CGI request prepared successfully
    //  0 = not a CGI request
    // -1 = CGI request rejected; use serialize() for the error
    int prepareCGIConfig(
        const Request& req,
        const ServerConfig* config,
        CGI::Config& cgiConfig,
        const std::string& remoteAddr,
        const std::string& remotePort);
};

#endif
