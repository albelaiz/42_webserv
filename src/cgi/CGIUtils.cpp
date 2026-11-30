/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   CGIUtils.cpp                                       :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: yaamaich <yaamaich@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/30 17:56:28 by yaamaich          #+#    #+#             */
/*   Updated: 2026/11/30 17:58:49 by yaamaich         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../../includes/CGI.hpp"
#include <cctype>
#include <unistd.h>
#include <fcntl.h>

std::string CGI::toLower(const std::string& s)
{
    std::string r(s);
    for (size_t i = 0; i < r.size(); ++i)
        r[i] = std::tolower((unsigned char)r[i]);
    return r;
}

std::string CGI::trim(const std::string& s)
{
    size_t b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos)
        return "";
    return s.substr(b, s.find_last_not_of(" \t\r\n") - b + 1);
}

const char* CGI::reasonPhrase(int code)
{
    switch (code)
    {
        case 200: return "OK";
        case 201: return "Created";
        case 202: return "Accepted";
        case 204: return "No Content";
        case 301: return "Moved Permanently";
        case 302: return "Found";
        case 303: return "See Other";
        case 304: return "Not Modified";
        case 307: return "Temporary Redirect";
        case 308: return "Permanent Redirect";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 408: return "Request Timeout";
        case 411: return "Length Required";
        case 413: return "Payload Too Large";
        case 500: return "Internal Server Error";
        case 501: return "Not Implemented";
        case 502: return "Bad Gateway";
        case 503: return "Service Unavailable";
        case 504: return "Gateway Timeout";
        default:  return "Unknown";
    }
}

// Replace the result with a small HTML error page.
void CGI::setFail(Result& r, int code)
{
    std::string title = intToString(code) + " " + reasonPhrase(code);
    r.body = "<html><body><h1>" + title + "</h1></body></html>";
    r.headers = "HTTP/1.1 " + title + "\r\nContent-Type: text/html\r\n"
                "Content-Length: " + intToString(r.body.size()) + "\r\n"
                "Connection: close\r\n\r\n";
    r.statusCode = code;
    r.ready = true;
}

// Subject (macOS part): fcntl() only with F_SETFL, O_NONBLOCK, FD_CLOEXEC.
void CGI::setCloexec(int fd)  { fcntl(fd, F_SETFD, FD_CLOEXEC); }
void CGI::setNonBlock(int fd) { fcntl(fd, F_SETFL, O_NONBLOCK); }

void CGI::closeFd(int& fd)
{
    if (fd != -1)
        close(fd);
    fd = -1;
}
