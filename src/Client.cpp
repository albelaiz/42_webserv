/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Client.cpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: albelaiz <albelaiz@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/10 22:33:33 by imatouil          #+#    #+#             */
/*   Updated: 2026/11/27 20:36:35 by albelaiz         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../includes/Client.hpp"
#include "../includes/Response.hpp"
#include <cctype>
#include <cstdlib>

Client::Client() 
	: _fd(-1), _in(""), _out(""), _sent(0), _defaultConfig(NULL),
	  _remoteAddr("127.0.0.1"), _lastActivity(std::time(NULL)), _tooLarge(false) {}

Client::Client(int fd, const ServerConfig* config, const std::string& remoteAddr) 
	: _fd(fd), _in(""), _out(""), _sent(0), _defaultConfig(config),
	  _remoteAddr(remoteAddr), _lastActivity(std::time(NULL)), _tooLarge(false) {}

Client::Client(const Client& obj) 
	: _fd(obj._fd), 
	  _in(obj._in), 
	  _out(obj._out), 
	  _sent(obj._sent), 
	  _defaultConfig(obj._defaultConfig) {}

Client& Client::operator=(const Client& obj)
{
	if (this != &obj)
	{
		_fd = obj._fd;
		_in = obj._in;
		_out = obj._out;
		_sent = obj._sent;
		_defaultConfig = obj._defaultConfig;
		_remoteAddr = obj._remoteAddr;
		_lastActivity = obj._lastActivity;
		_tooLarge = obj._tooLarge;
	}
	return (*this);
}

Client::~Client() {}

int	Client::getFd() const
{
	return (_fd);
}

const std::string&	Client::getIn() const
{
	return (_in);
}

const ServerConfig*	Client::getDefaultConfig() const
{
	return (_defaultConfig);
}

const std::string&	Client::getRemoteAddr() const
{
	return (_remoteAddr);
}

time_t	Client::getLastActivity() const
{
	return (_lastActivity);
}

bool	Client::isTooLarge() const
{
	return (_tooLarge);
}

bool	Client::hasPendingOut() const
{
	return (_sent < (ssize_t)_out.size());
}

bool	Client::readFromSocket()
{
	char buffer[65536];
	ssize_t	n = recv(_fd, buffer, sizeof(buffer), 0);
	if (n <= 0)		// 0 = peer closed, -1 = error: the caller closes the client
		return (false);
	_in.append(buffer, n);
	_lastActivity = std::time(NULL);
	return (true);
}

bool	Client::writeToSocket()
{
	ssize_t	n = send(_fd, _out.c_str() + _sent, _out.size() - _sent, 0);
	if (n <= 0)		// -1 = error (e.g. reset), 0 = nothing sent: close the client
		return (false);
	_sent += n;
	_lastActivity = std::time(NULL);
	return (true);
}

static std::string lowerStr(const std::string& s)
{
	std::string r = s;
	for (size_t i = 0; i < r.size(); i++)
		r[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(r[i])));
	return (r);
}

// Bytes of decoded body in a (possibly unfinished) chunked stream.
static size_t	chunkedBodySize(const std::string& in, size_t pos)
{
	size_t total = 0;
	while (true)
	{
		size_t eol = in.find("\r\n", pos);
		if (eol == std::string::npos)
			return (total);
		unsigned long size = std::strtoul(in.c_str() + pos, NULL, 16);
		if (size == 0)
			return (total);
		if (size > in.size())
			return (in.size());	// bogus size: more than we have, no overflow
		total += size;
		pos = eol + 2 + size + 2;
		if (pos >= in.size())
			return (total);
	}
}

// true when the request can be handled: full headers + full body,
// or when it is already clear the answer will be 400 / 413.
bool	Client::isRequestComplet()
{
	size_t headerEnd = _in.find("\r\n\r\n");
	if (headerEnd == std::string::npos)
		return (_in.size() > MAX_HEADER_SIZE);	// huge header: answer 400 now
	size_t bodyStart = headerEnd + 4;
	std::string headers = lowerStr(_in.substr(0, headerEnd));

	// limit of the matching location (falls back to the server limit)
	size_t limit = (size_t)-1;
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
		limit = Response::bodyLimit(*_defaultConfig, path);
	}

	if (headers.find("\r\ntransfer-encoding:") != std::string::npos
		&& headers.find("chunked") != std::string::npos)
	{
		// raw size can only exceed the limit by the chunk framing: then count
		if (_in.size() - bodyStart > limit
			&& chunkedBodySize(_in, bodyStart) > limit)
		{
			_tooLarge = true;	// stop reading, answer 413
			return (true);
		}
		// the terminating chunk is the last thing in the stream
		return (_in.size() >= bodyStart + 5
			&& _in.compare(_in.size() - 5, 5, "0\r\n\r\n") == 0);
	}

	size_t pos = headers.find("\r\ncontent-length:");
	if (pos == std::string::npos)
		return (true);
	unsigned long len = std::strtoul(headers.c_str() + pos + 17, NULL, 10);
	if (len > limit)
		return (true);	// too big: Response answers 413 right away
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
	_lastActivity = std::time(NULL);	// idle timer restarts for the send phase
}

// head + body without building a third copy: the body is stolen (swapped in)
void	Client::setResponse(const std::string& head, std::string& body)
{
	_out.swap(body);
	_out.insert(0, head);
	_sent = 0;
	_lastActivity = std::time(NULL);
}

void	Client::clearIn()
{
	std::string().swap(_in);	// release the memory, not just the size
}
