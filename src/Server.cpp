/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.cpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: marvin <marvin@student.42.fr>              +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/28 09:39:24 by imatouil          #+#    #+#             */
/*   Updated: 2026/11/27 20:27:56 by marvin           ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../includes/Server.hpp"
#include "../includes/Request.hpp"
#include "../includes/Response.hpp"
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <iostream>
#include <cctype>
#include <sstream>
#include <ctime>


// Server::Server(int port) : _port(port), _listener(-1) {};

// "a.b.c.d" -> address in network byte order (inet_addr is not allowed)
static bool	parseIPv4(const std::string& host, unsigned long& out)
{
	unsigned long	parts[4];
	size_t			pos = 0;
	for (int k = 0; k < 4; k++)
	{
		if (pos >= host.size() || !std::isdigit((unsigned char)host[pos]))
			return (false);
		unsigned long v = 0;
		size_t digits = 0;
		while (pos < host.size() && std::isdigit((unsigned char)host[pos]) && digits < 4)
		{
			v = v * 10 + (host[pos++] - '0');
			digits++;
		}
		if (v > 255)
			return (false);
		parts[k] = v;
		if (k < 3 && (pos >= host.size() || host[pos++] != '.'))
			return (false);
	}
	if (pos != host.size())
		return (false);
	out = (parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3];
	return (true);
}

// network-order IPv4 -> "a.b.c.d" (inet_ntoa is not allowed)
static std::string	ipToString(unsigned long hostOrder)
{
	std::ostringstream ss;
	ss << ((hostOrder >> 24) & 255) << '.' << ((hostOrder >> 16) & 255) << '.'
		<< ((hostOrder >> 8) & 255) << '.' << (hostOrder & 255);
	return (ss.str());
}

Server::Server(const std::vector<ServerConfig> &configs) : _configs(configs) {}

Server::~Server()
{
	for (std::map<int, CGI*>::iterator it = _cgis.begin(); it != _cgis.end(); ++it)
		delete it->second;
	for (size_t i = 0; i < _fds.size(); i++)
		close(_fds[i].fd); // listeners and clients
}

bool	Server::init()
{
	if (_configs.empty())
	{
		std::cerr << "Error: No server configurations provided" << std::endl;
		return (false);
	}
	for (size_t i = 0; i < _configs.size(); i++)
	{
		for (size_t j = 0; j < i; j++)
		{
			if (_configs[j]._host == _configs[i]._host && _configs[j]._port == _configs[i]._port)
			{
				std::cerr << "Error: duplicate listen " << _configs[i]._host << ":"
					<< _configs[i]._port << std::endl;
				return (false);
			}
		}
		unsigned long ip = INADDR_ANY;
		if (!_configs[i]._host.empty() && !parseIPv4(_configs[i]._host, ip))
		{
			std::cerr << "Error: invalid listen address: " << _configs[i]._host << std::endl;
			return (false);
		}
		int	listener = socket(AF_INET, SOCK_STREAM, 0);
		if (listener < 0)
		{
			std::cerr << "Error: socket() creattion falied" << std::endl;
			return (false);
		}
		int opt = 1;
		if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0)
		{
			close(listener);
			return (false);
		}
		struct sockaddr_in addr;
		std::memset(&addr, 0, sizeof(addr));
		addr.sin_family = AF_INET;
		addr.sin_addr.s_addr = htonl(ip);
		addr.sin_port = htons(_configs[i]._port);

		if (bind(listener, (struct sockaddr*)&addr, sizeof(addr)) < 0
			|| listen(listener, 128) < 0
			|| fcntl(listener, F_SETFL, O_NONBLOCK) < 0)
		{
			std::cerr << "Error: bind/listen failed on port " << _configs[i]._port << std::endl;
			close(listener);
			return false;
		}
		_listeners.push_back(listener);
		_listenerConfig[listener] = &_configs[i];
		addPollFd(listener, POLLIN);
		std::cout << "Listening on " << _configs[i]._host << ":" << _configs[i]._port << std::endl;
	}
	return (true);
}

void	Server::addPollFd(int fd, short events)
{
	struct pollfd p;
	p.fd = fd;
	p.events = events;
	p.revents = 0;
	_fds.push_back(p);
}

bool	Server::isListener(int fd) const
{
	for (size_t i = 0; i < _listeners.size(); i++)
	{
		if (_listeners[i] == fd)
			return (true);
	}
	return (false);
}

void	Server::acceptClient(int listenerFd)
{
	struct sockaddr_in	peer;
	socklen_t			plen = sizeof(peer);
	std::memset(&peer, 0, sizeof(peer));
	int cfd = accept(listenerFd, (struct sockaddr*)&peer, &plen);
	if (cfd < 0)
		return ;
	if (fcntl(cfd, F_SETFL, O_NONBLOCK) < 0)
	{
		close(cfd);
		return;
	}
	const ServerConfig* conf = NULL;
    std::map<int, const ServerConfig*>::iterator it = _listenerConfig.find(listenerFd);
    if (it != _listenerConfig.end())
        conf = it->second;

    addPollFd(cfd, POLLIN);
    _clients[cfd] = Client(cfd, conf, ipToString(ntohl(peer.sin_addr.s_addr)));
    std::cout << "New client accepted on fd: " << cfd << std::endl;
}

void	Server::dropCgi(int clientFd)
{
	std::map<int, CGI*>::iterator it = _cgis.find(clientFd);
	if (it == _cgis.end())
		return ;
	delete it->second;	// ~CGI kills the child and closes the pipes
	_cgis.erase(it);
}

void	Server::removeClient(int clienfd)
{
	dropCgi(clienfd);
	for (size_t i = 0; i < _fds.size(); i++)
    {
        if (_fds[i].fd == clienfd)
        {
            _fds.erase(_fds.begin() + i);
            break;
        }
    }
    close(clienfd);
    _clients.erase(clienfd);
    std::cout << "Closed and removed client fd: " << clienfd << std::endl;
}

void	Server::handelRead(size_t i, bool &closeIT)
{
    Client &c = _clients[_fds[i].fd];
    if (!c.readFromSocket())
    {
        closeIT = true;		// recv() returned 0 or -1 (also kills a running CGI)
        return;
    }
    if (_cgis.count(_fds[i].fd))
    {
        c.clearIn();		// CGI running: we only watch for a disconnect
        return;
    }
    if (!c.isRequestComplet())
        return;
    if (c.isTooLarge())
    {
        std::string page = "<html><body><h1>413 Payload Too Large</h1></body></html>";
        c.setResponse("HTTP/1.1 413 Payload Too Large\r\nContent-Type: text/html\r\nContent-Length: "
            + CGI::intToString(page.size()) + "\r\nConnection: close\r\n\r\n" + page);
        c.clearIn();
        _fds[i].events = POLLOUT;
        return;
    }

    Request req;
    // header block too big (npos = no end found within the limit) or malformed -> 400
    if (c.getIn().find("\r\n\r\n") > Client::MAX_HEADER_SIZE || !req.parse(c.getIn()))
    {
        c.setResponse("HTTP/1.1 400 Bad Request\r\nContent-Length: 11\r\nConnection: close\r\n\r\nBad Request");
        c.clearIn();
        _fds[i].events = POLLOUT;
        return;
    }

    Response res;
    CGI::Config cgiCfg;
    int r = res.prepareCGIConfig(req, c.getDefaultConfig(), cgiCfg, c.getRemoteAddr(), "0");
    if (r == 1)
    {
        req.swapBody(cgiCfg.body);	// steal the body, no copy
        c.clearIn();			// free the raw request buffer now
        CGI* cgi = new CGI();
        if (cgi->start(cgiCfg))
        {
            _cgis[_fds[i].fd] = cgi;
            _fds[i].events = POLLIN;	// wait for the CGI; POLLIN only to see a disconnect
            return;
        }
        delete cgi;
        c.setResponse("HTTP/1.1 500 Internal Server Error\r\nContent-Length: 21\r\nConnection: close\r\n\r\nInternal Server Error");
    }
    else if (r == -1)
        c.setResponse(res.serialize());
    else
    {
        res.build(req, c.getDefaultConfig());
        c.setResponse(res.serialize());
    }
    c.clearIn();
    _fds[i].events = POLLOUT;
}

// Feed poll() results to every running CGI and hand finished output to its client.
void	Server::pollCgis()
{
	std::vector<int> finished;
	for (std::map<int, CGI*>::iterator it = _cgis.begin(); it != _cgis.end(); ++it)
	{
		CGI* cgi = it->second;
		short inEv = 0, outEv = 0;
		int inFd = cgi->getInputFd(), outFd = cgi->getOutputFd();
		for (size_t k = _fds.size(); k < _pollBuf.size(); k++)
		{
			if (inFd >= 0 && _pollBuf[k].fd == inFd)
				inEv = _pollBuf[k].revents;
			else if (outFd >= 0 && _pollBuf[k].fd == outFd)
				outEv = _pollBuf[k].revents;
		}
		CGI::Result res = cgi->handleEvents(inEv, outEv);
		if (!res.ready)
			continue ;
		std::map<int, Client>::iterator cl = _clients.find(it->first);
		if (cl != _clients.end())
		{
			cl->second.setResponse(res.headers, res.body);
			for (size_t k = 0; k < _fds.size(); k++)
				if (_fds[k].fd == it->first)
					_fds[k].events = POLLOUT;
		}
		finished.push_back(it->first);
	}
	for (size_t k = 0; k < finished.size(); k++)
		dropCgi(finished[k]);
}

// Close clients with no I/O for IDLE_TIMEOUT seconds. A client waiting for
// its CGI is skipped: the CGI has its own timeout (504).
void	Server::closeIdleClients()
{
	time_t now = std::time(NULL);
	std::vector<int> idle;
	for (std::map<int, Client>::iterator it = _clients.begin(); it != _clients.end(); ++it)
	{
		if (_cgis.count(it->first))
			continue ;
		if (now - it->second.getLastActivity() >= Client::IDLE_TIMEOUT)
			idle.push_back(it->first);
	}
	for (size_t k = 0; k < idle.size(); k++)
	{
		std::cout << "Idle timeout on fd: " << idle[k] << std::endl;
		removeClient(idle[k]);
	}
}

void	Server::handelWrite(size_t i, bool &closeIt)
{
	Client &c = _clients[_fds[i].fd];
	if (!c.writeToSocket())
	{
		closeIt = true;
		return;
	}
	if (c.isResponseSent())
		closeIt = true;
}

void	Server::run()
{
	while (true)
	{
		// poll set = listeners + clients, plus the pipes of running CGIs
		_pollBuf = _fds;
		for (std::map<int, CGI*>::iterator it = _cgis.begin(); it != _cgis.end(); ++it)
		{
			struct pollfd p;
			p.revents = 0;
			if (it->second->getInputFd() >= 0)
			{
				p.fd = it->second->getInputFd();
				p.events = POLLOUT;
				_pollBuf.push_back(p);
			}
			if (it->second->getOutputFd() >= 0)
			{
				p.fd = it->second->getOutputFd();
				p.events = POLLIN;
				_pollBuf.push_back(p);
			}
		}
		// never -1: the idle and CGI timeouts are checked after every poll()
		int timeout = _cgis.empty() ? 1000 : 50;
		if (poll(&_pollBuf[0], _pollBuf.size(), timeout) < 0)
			continue ;	// never stop the server on a poll() failure
		for (size_t i = 0; i < _fds.size(); i++)
			_fds[i].revents = _pollBuf[i].revents;

		pollCgis();

		std::vector<int> toClose;
		for (size_t i = 0; i < _fds.size(); i++)
		{
			short re = _fds[i].revents;
			if (re == 0)
				continue;
			if (isListener(_fds[i].fd))
			{
				if (re & POLLIN)
					acceptClient(_fds[i].fd);
				continue;
			}
			bool closeIt = false;
			if (re & (POLLERR | POLLNVAL | POLLHUP))
				closeIt = true;
			else
			{
				if (re & POLLIN)
					handelRead(i, closeIt);
				if (!closeIt && (re & POLLOUT))
					handelWrite(i, closeIt);
			}
			if (closeIt)
				toClose.push_back(_fds[i].fd);
		}
		for (size_t k = 0; k < toClose.size(); k++)
			removeClient(toClose[k]);
		closeIdleClients();
	}
}
