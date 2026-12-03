/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Client.cpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: imatouil <imatouil@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/10 22:33:33 by imatouil          #+#    #+#             */
/*   Updated: 2026/12/03 21:52:08 by imatouil         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../includes/Client.hpp"
#include "../includes/Response.hpp"
#include <cctype>
#include <cstdlib>

Client::Client()
	: _fd(-1), _in(""), _out(""), _sent(0),
	  _defaultConfig(NULL), _lastActivity(std::time(NULL)) {}

Client::Client(int fd, const ServerConfig* config)
	: _fd(fd), _in(""), _out(""), _sent(0),
	  _defaultConfig(config), _lastActivity(std::time(NULL)) {}

Client::Client(const Client& obj)
	: _fd(obj._fd),
	  _in(obj._in),
	  _out(obj._out),
	  _sent(obj._sent),
	  _defaultConfig(obj._defaultConfig),
	  _lastActivity(obj._lastActivity) {}

Client& Client::operator=(const Client& obj)
{
	if (this != &obj)
	{
		_fd = obj._fd;
		_in = obj._in;
		_out = obj._out;
		_sent = obj._sent;
		_defaultConfig = obj._defaultConfig;
		_lastActivity = obj._lastActivity;
	}
	return (*this);
}

Client::~Client() {}

int	Client::getFd() const
{
	return (_fd);
}

const std::string& Client::getIn() const
{
	return (_in);
}

const ServerConfig* Client::getDefaultConfig() const
{
	return (_defaultConfig);
}

std::time_t Client::getLastActivity() const
{
	return (_lastActivity);
}

bool	Client::hasPendingOut() const
{
	return (_sent < (ssize_t)_out.size());
}

bool	Client::readFromSocket()
{
	char buffer[65536];
	ssize_t n = recv(_fd, buffer, sizeof(buffer), 0);

	if (n <= 0)
		return (false);

	_in.append(buffer, n);
	_lastActivity = std::time(NULL);
	return (true);
}

bool	Client::writeToSocket()
{
	ssize_t n = send(_fd, _out.c_str() + _sent,
					 _out.size() - _sent, 0);

	if (n <= 0)
		return (false);

	_sent += n;
	_lastActivity = std::time(NULL);
	return (true);
}

static std::string lowerStr(const std::string& s)
{
	std::string r = s;

	for (size_t i = 0; i < r.size(); i++)
		r[i] = static_cast<char>(
			std::tolower(static_cast<unsigned char>(r[i])));

	return (r);
}

bool	Client::isRequestComplet() const
{
	size_t headerEnd = _in.find("\r\n\r\n");

	if (headerEnd == std::string::npos)
		return (false);

	size_t bodyStart = headerEnd + 4;
	std::string headers = lowerStr(_in.substr(0, headerEnd));

	if (headers.find("\r\ntransfer-encoding:") != std::string::npos
		&& headers.find("chunked") != std::string::npos)
	{
		return (_in.size() >= bodyStart + 5
			&& _in.compare(_in.size() - 5, 5, "0\r\n\r\n") == 0);
	}

	size_t pos = headers.find("\r\ncontent-length:");

	if (pos == std::string::npos)
		return (true);

	unsigned long len = std::strtoul(
		headers.c_str() + pos + 17, NULL, 10);

	if (_defaultConfig)
	{
		std::string path;
		size_t sp1 = _in.find(' ');

		if (sp1 != std::string::npos && sp1 < headerEnd)
		{
			size_t sp2 = _in.find_first_of(" ?\r", sp1 + 1);

			if (sp2 != std::string::npos)
				path = _in.substr(sp1 + 1, sp2 - sp1 - 1);
		}

		if (len > Response::bodyLimit(*_defaultConfig, path))
			return (true);
	}

	return (_in.size() >= bodyStart + len);
}

bool	Client::isResponseSent() const
{
	return (!_out.empty() && _sent >= (ssize_t)_out.size());
}

void	Client::setResponse(const std::string& resp)
{
	_out = resp;
	_sent = 0;
	_lastActivity = std::time(NULL);
}

void	Client::setResponse(const std::string& head, std::string& body)
{
	_out.swap(body);
	_out.insert(0, head);
	_sent = 0;
	_lastActivity = std::time(NULL);
}

void	Client::clearIn()
{
	std::string().swap(_in);
}
