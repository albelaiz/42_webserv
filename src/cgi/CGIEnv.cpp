/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   CGIEnv.cpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: yaamaich <yaamaich@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/30 17:55:49 by yaamaich          #+#    #+#             */
/*   Updated: 2026/11/30 17:55:51 by yaamaich         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../../includes/CGI.hpp"
#include <cctype>

// CGI/1.1 environment (RFC 3875) + every request header as HTTP_<NAME>.
std::vector<std::string> CGI::buildEnvironment(const Config& c)
{
    std::vector<std::string> env;
    std::string host = c.serverName.substr(0, c.serverName.find(':')); // no port
    std::string uri = c.requestUri;
    if (!c.queryString.empty())
        uri += "?" + c.queryString;

    env.push_back("GATEWAY_INTERFACE=CGI/1.1");
    env.push_back("SERVER_PROTOCOL=HTTP/1.1");
    env.push_back("SERVER_SOFTWARE=" + c.serverSoftware);
    env.push_back("SERVER_NAME=" + host);
    env.push_back("SERVER_PORT=" + c.serverPort);
    env.push_back("REQUEST_METHOD=" + c.method);
    env.push_back("REQUEST_URI=" + uri);
    env.push_back("QUERY_STRING=" + c.queryString);
    env.push_back("SCRIPT_NAME=" + c.requestUri);
    env.push_back("SCRIPT_FILENAME=" + c.scriptPath);
    env.push_back("PATH_INFO=" + c.pathInfo);
    env.push_back("PATH_TRANSLATED=" + c.pathTranslated);
    env.push_back("DOCUMENT_ROOT=" + c.documentRoot);
    env.push_back("CONTENT_TYPE=" + c.contentType);
    env.push_back("CONTENT_LENGTH=" + intToString(c.body.size()));
    env.push_back("REMOTE_ADDR=" + c.remoteAddr);
    env.push_back("REMOTE_PORT=" + c.remotePort);
    env.push_back("REDIRECT_STATUS=200");   // needed by php-cgi

    // "user-agent: x" -> "HTTP_USER_AGENT=x". Content-Type/Length already
    // have their own variables. "Proxy" is skipped: HTTP_PROXY would let a
    // client choose the script's proxy (the "httpoxy" vulnerability).
    std::map<std::string, std::string>::const_iterator it;
    for (it = c.httpHeaders.begin(); it != c.httpHeaders.end(); ++it)
    {
        if (it->first == "content-type" || it->first == "content-length"
            || it->first == "proxy")
            continue;
        std::string name = "HTTP_" + it->first;
        for (size_t i = 0; i < name.size(); ++i)
            name[i] = (name[i] == '-') ? '_' : std::toupper((unsigned char)name[i]);
        env.push_back(name + "=" + it->second);
    }
    return env;
}
