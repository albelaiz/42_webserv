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
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <iostream>
#include <cerrno>


// Server::Server(int port) : _port(port), _listener(-1) {};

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
		if (_configs[i]._host.empty() || _configs[i]._host == "0.0.0.0")
			addr.sin_addr.s_addr = htonl(INADDR_ANY);
		else
			addr.sin_addr.s_addr = inet_addr(_configs[i]._host.c_str());
		addr.sin_port = htons(_configs[i]._port);

		if (bind(listener, (struct sockaddr*)&addr, sizeof(addr)) < 0
			|| listen(listener, 128) < 0
			|| fcntl(listener, F_SETFL, O_NONBLOCK) < 0
			|| fcntl(listener, F_SETFD, FD_CLOEXEC) < 0)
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
	int cfd = accept(listenerFd, NULL, NULL);
	if (cfd < 0)
		return ;
	if (fcntl(cfd, F_SETFL, O_NONBLOCK) < 0 || fcntl(cfd, F_SETFD, FD_CLOEXEC) < 0)
	{
		close(cfd);
		return;
	}
	const ServerConfig* conf = NULL;
    std::map<int, const ServerConfig*>::iterator it = _listenerConfig.find(listenerFd);
    if (it != _listenerConfig.end())
        conf = it->second;

    addPollFd(cfd, POLLIN);
    _clients[cfd] = Client(cfd, conf);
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
	if (_cgis.count(_fds[i].fd))	// a CGI is running for this client
	{
		if (!c.readFromSocket())	// 0 = client closed, -1 = error
			closeIT = true;			// -> removeClient() -> dropCgi() -> ~CGI() kills the script
		else
			c.clearIn();			// one request per connection: ignore extra bytes
		return ;
	}
    if (!c.readFromSocket())
    {
        closeIT = true;
        return;
    }
    if (!c.isRequestComplet())
        return;

    Request req;
    if (!req.parse(c.getIn()))
    {
        c.setResponse("HTTP/1.1 400 Bad Request\r\nContent-Length: 11\r\nConnection: close\r\n\r\nBad Request");
        c.clearIn();
        _fds[i].events = POLLOUT;
        return;
    }

    Response res;
    CGI::Config cgiCfg;
    std::string addr = "127.0.0.1";
    std::string port = "0";
    struct sockaddr_in peer;
    socklen_t plen = sizeof(peer);
    if (getpeername(_fds[i].fd, (struct sockaddr*)&peer, &plen) == 0)
    {
        addr = inet_ntoa(peer.sin_addr);
        port = CGI::intToString(ntohs(peer.sin_port));
    }

    int r = res.prepareCGIConfig(req, c.getDefaultConfig(), cgiCfg, addr, port);
    if (r == 1)
    {
        req.swapBody(cgiCfg.body);	// steal the body, no copy
        c.clearIn();			// free the raw request buffer now
        CGI* cgi = new CGI();
        if (cgi->start(cgiCfg))
        {
            _cgis[_fds[i].fd] = cgi;
            c.clearIn();
            _fds[i].events = POLLIN;	// keep watching: recv() == 0 means the client left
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
		// short timeout while a CGI runs: needed for child exit + CGI timeout
		int timeout = _cgis.empty() ? -1 : 50;
		if (poll(&_pollBuf[0], _pollBuf.size(), timeout) < 0)
		{
			if (errno == EINTR)
				continue ;
			break;
		}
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
	}
}