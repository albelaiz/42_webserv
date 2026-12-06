/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   ConfigParser.cpp                                   :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: yaamaich <yaamaich@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/21 17:10:53 by emad              #+#    #+#             */
/*   Updated: 2026/12/06 20:21:10 by yaamaich         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../includes/ConfigParser.hpp"
#include <cstdlib>
#include <stdexcept>
#include <cctype>
#include <climits>

static size_t parseBodySize(const std::string& value);

ConfigParser::ConfigParser()
{
    regesterHandlers();
}

void    ConfigParser::regesterHandlers()
{
    server_handlers["listen"] = &ConfigParser::handleListen;
    server_handlers["server_name"] = &ConfigParser::handleServerName;
    server_handlers["client_max_body_size"] = &ConfigParser::handleBodySize;
    server_handlers["error_page"] = &ConfigParser::handleErrorPage;
    server_handlers["location"] = &ConfigParser::handleLocation;

    location_handlers["root"] = &ConfigParser::handleRoot;
    location_handlers["index"] = &ConfigParser::handleIndex;
    location_handlers["autoindex"] = &ConfigParser::handleAutoIndex;
    location_handlers["allowed_methods"] = &ConfigParser::handleMethods;
    location_handlers["redirect"] = &ConfigParser::handleReturn;
    location_handlers["upload_path"] = &ConfigParser::handleUploadStore;
    location_handlers["cgi_extension"] = &ConfigParser::handleCgi;
    location_handlers["client_max_body_size"] = &ConfigParser::handleLocationBodySize;
}

void    ConfigParser::handleListen(TokenStream& tStream, ServerBuilder& sBuilder)
{
    std::string val = tStream.next();
    size_t colon = val.find(':');
    std::string host = "0.0.0.0";
    int port = 0;
    if (colon != std::string::npos)
    {
        host = val.substr(0, colon);
        port = std::atoi(val.substr(colon + 1).c_str());
    }
    else
        port = std::atoi(val.c_str());
    sBuilder.setHostAndPort(host, port);
    tStream.expect(";");
}

void    ConfigParser::handleServerName(TokenStream& tStream, ServerBuilder& sBuilder)
{
    while (tStream.peek() != ";")
        sBuilder.addServerName(tStream.next());
    tStream.expect(";");
}

void ConfigParser::handleBodySize(
    TokenStream& tStream,
    ServerBuilder& sBuilder)
{
    size_t size = parseBodySize(tStream.next());

    sBuilder.setMaxBodySize(size);
    tStream.expect(";");
}

void    ConfigParser::handleErrorPage(TokenStream& tStream, ServerBuilder& sBuilder)
{
    int code = std::atoi(tStream.next().c_str());
    std::string path = tStream.next();
    sBuilder.addErrorPages(code, path);
    tStream.expect(";");
}

void    ConfigParser::handleLocation(TokenStream& tStream, ServerBuilder& sBuilder)
{
    LocationBuilder locBuild;
    locBuild.setPath(tStream.next());
    parseLocationBlock(tStream, locBuild);
    sBuilder.addLocation(locBuild.build());
}

void    ConfigParser::handleRoot(TokenStream& tStream, LocationBuilder& lBuilder)
{
    lBuilder.setRoot(tStream.next());
    tStream.expect(";");
}

void    ConfigParser::handleIndex(TokenStream& tStream, LocationBuilder& lBuilder)
{
    lBuilder.setIndex(tStream.next());
    tStream.expect(";");
}

void    ConfigParser::handleAutoIndex(TokenStream& tStream, LocationBuilder& lBuilder)
{
    lBuilder.setAutoIndex(tStream.next() == "on");
    tStream.expect(";");
}

void    ConfigParser::handleMethods(TokenStream& tStream, LocationBuilder& lBuilder)
{
    lBuilder.clearMethoD();
    while (tStream.peek() != ";")
        lBuilder.addMethod(tStream.next());
    tStream.expect(";");
}

void ConfigParser::handleReturn(
    TokenStream& tStream,
    LocationBuilder& lBuilder)
{
    std::string code = tStream.next();
    std::string path = tStream.next();

    if (code != "301" && code != "302" &&
        code != "303" && code != "307" &&
        code != "308")
        throw std::runtime_error("Config Error: Invalid redirect status");

    lBuilder.setRedirect(code + " " + path);
    tStream.expect(";");
}

void    ConfigParser::handleUploadStore(TokenStream& tStream, LocationBuilder& lBuilder)
{
    lBuilder.setUploadStore(tStream.next());
    tStream.expect(";");
}

void    ConfigParser::handleCgi(TokenStream& tStream, LocationBuilder& lBuilder)
{
    std::string ext = tStream.next();
    std::string exec = tStream.next();
    lBuilder.addCgi(ext, exec);
    tStream.expect(";");
}

void ConfigParser::handleLocationBodySize(
    TokenStream& tStream,
    LocationBuilder& lBuilder)
{
    size_t size = parseBodySize(tStream.next());

    lBuilder.setMaxBodySize(size);
    tStream.expect(";");
}

void    ConfigParser::parseServerBlock(TokenStream& tStream, ServerBuilder& sBuilder)
{
    tStream.expect("{");
    while (tStream.peek() != "}")
    {
        std::string directive = tStream.next();
        std::map<std::string, ServerDirectiveHandler>::iterator it = server_handlers.find(directive);
        if (it == server_handlers.end())
            throw std::runtime_error("Config Error: Unknown server directive: " + directive);
        (this->*(it->second))(tStream, sBuilder);
    }
    tStream.expect("}");
}

void    ConfigParser::parseLocationBlock(TokenStream& tStream, LocationBuilder& lBuilder)
{
    tStream.expect("{");
    while (tStream.peek() != "}")
    {
        std::string directive = tStream.next();
        std::map<std::string, LocationDirectiveHandler>::iterator it = location_handlers.find(directive);
        if (it == location_handlers.end())
            throw std::runtime_error("Config Error: Unknown location directive: " + directive);
        (this->*(it->second))(tStream, lBuilder);
    }
    tStream.expect("}");
}

std::vector<ServerConfig>   ConfigParser::parse(const std::string& filePath)
{
    TokenStream tStream;
    tStream.loadFromFile(filePath);
    std::vector<ServerConfig> servers;
    while (tStream.hasNext())
    {
        std::string block = tStream.next();
        if (block != "server")
            throw std::runtime_error("Config Error: Unexpected top-level token: " + block);
        ServerBuilder sBuilder;
        parseServerBlock(tStream, sBuilder);
        servers.push_back(sBuilder.build());
    }
    if (servers.empty())
        throw std::runtime_error("Config Error: No server blocks found in configuration file");
    return (servers);
}

static size_t parseBodySize(const std::string& value)
{
    if (value.empty())
        throw std::runtime_error("Config Error: Empty body size");
    if (!std::isdigit(static_cast<unsigned char>(value[0])))
        throw std::runtime_error("Config Error: Invalid body size: " + value);

    char* end;
    unsigned long size = std::strtoul(value.c_str(), &end, 10);

    if (end == value.c_str())
        throw std::runtime_error("Config Error: Invalid body size: " + value);

    unsigned long multiplier = 1;

    if (*end != '\0')
    {
        char suffix = static_cast<char>(std::toupper(*end));

        if (suffix == 'K')
            multiplier = 1024UL;
        else if (suffix == 'M')
            multiplier = 1024UL * 1024UL;
        else
            throw std::runtime_error("Config Error: Invalid body size: " + value);

        ++end;
    }

    if (*end != '\0' || size > ULONG_MAX / multiplier)
        throw std::runtime_error("Config Error: Invalid body size: " + value);

    return static_cast<size_t>(size * multiplier);
}
