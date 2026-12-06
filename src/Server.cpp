/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.cpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: yaamaich <yaamaich@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/28 09:39:24 by imatouil          #+#    #+#             */
/*   Updated: 2026/12/06 20:22:24 by yaamaich         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../includes/Server.hpp"
#include "../includes/Request.hpp"
#include "../includes/Response.hpp"
#include <arpa/inet.h>
#include <netdb.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <iostream>
#include <cerrno>
#include <ctime>
#include <set>

#define CLIENT_IDLE_TIMEOUT 30
#define MAX_DRAIN (128UL * 1024 * 1024)

Server::Server(const std::vector<ServerConfig> &configs)
	: _configs(configs) {}

Server::~Server()
{
	for (std::map<int, CGI*>::iterator it = _cgis.begin();
		 it != _cgis.end(); ++it)
		delete it->second;
	for (size_t i = 0; i < _fds.size(); i++)
		close(_fds[i].fd);
}

bool	Server::init()
{
	if (_configs.empty())
	{
		std::cerr << "Error: No server configurations provided"
				  << std::endl;
		return (false);
	}
	for (size_t i = 0; i < _configs.size(); i++)
	{
		int listener = socket(AF_INET, SOCK_STREAM, 0);
		if (listener < 0)
		{
			std::cerr << "Error: socket() creation failed"
					  << std::endl;
			return (false);
		}
		int opt = 1;
		if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR,
					   &opt, sizeof(opt)) < 0)
		{
			close(listener);
			return (false);
		}
		struct sockaddr_in addr;
		std::memset(&addr, 0, sizeof(addr));
		addr.sin_family = AF_INET;
		if (_configs[i]._host.empty()
			|| _configs[i]._host == "0.0.0.0")
			addr.sin_addr.s_addr = htonl(INADDR_ANY);
		else
		{
			struct addrinfo hints;
			struct addrinfo* res = NULL;
			std::memset(&hints, 0, sizeof(hints));
			hints.ai_family = AF_INET;
			hints.ai_socktype = SOCK_STREAM;
			if (getaddrinfo(_configs[i]._host.c_str(), NULL, &hints, &res) != 0
				|| res == NULL)
			{
				std::cerr << "Error: invalid host "
						  << _configs[i]._host << std::endl;
				close(listener);
				return (false);
			}
			addr.sin_addr = ((struct sockaddr_in*)res->ai_addr)->sin_addr;
			freeaddrinfo(res);
		}
		addr.sin_port = htons(_configs[i]._port);
		if (bind(listener, (struct sockaddr*)&addr, sizeof(addr)) < 0
			|| listen(listener, 128) < 0
			|| fcntl(listener, F_SETFL, O_NONBLOCK) < 0)
		{
			std::cerr << "Error: bind/listen failed on port "
					  << _configs[i]._port << std::endl;
			close(listener);
			return (false);
		}
		_listeners.push_back(listener);
		_listenerConfig[listener] = &_configs[i];
		addPollFd(listener, POLLIN);
		std::cout << "Listening on " << _configs[i]._host
				  << ":" << _configs[i]._port << std::endl;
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

	struct sockaddr_in peer;
	socklen_t plen = sizeof(peer);
	std::memset(&peer, 0, sizeof(peer));
	int cfd = accept(listenerFd, (struct sockaddr*)&peer, &plen);
	if (cfd < 0)
		return;
	if (fcntl(cfd, F_SETFL, O_NONBLOCK) < 0)
	{
		close(cfd);
		return;
	}
	const ServerConfig* conf = NULL;
	std::map<int, const ServerConfig*>::iterator it =
		_listenerConfig.find(listenerFd);
	if (it != _listenerConfig.end())
		conf = it->second;
	addPollFd(cfd, POLLIN);

	unsigned long ip = ntohl(peer.sin_addr.s_addr);
	std::string addr = CGI::intToString((ip >> 24) & 255) + "."
		+ CGI::intToString((ip >> 16) & 255) + "."
		+ CGI::intToString((ip >> 8) & 255) + "."
		+ CGI::intToString(ip & 255);
	std::string port = CGI::intToString(ntohs(peer.sin_port));
	_clients[cfd] = Client(cfd, conf, addr, port);
	std::cout << "New client accepted on fd: "
			  << cfd << std::endl;
}

void	Server::dropCgi(int clientFd)
{
	std::map<int, CGI*>::iterator it = _cgis.find(clientFd);
	if (it == _cgis.end())
		return;
	delete it->second;
	_cgis.erase(it);
}

void	Server::removeClient(int clientFd)
{
	std::map<int, Client>::iterator clientIt =
		_clients.find(clientFd);

	if (clientIt == _clients.end())
		return;
	dropCgi(clientFd);
	for (size_t i = 0; i < _fds.size(); i++)
	{
		if (_fds[i].fd == clientFd)
		{
			_fds.erase(_fds.begin() + i);
			break;
		}
	}
	close(clientFd);
	_clients.erase(clientIt);
	std::cout << "Closed and removed client fd: "
			  << clientFd << std::endl;
}

void	Server::handelRead(size_t i, bool &closeIt)
{
	Client &c = _clients[_fds[i].fd];

	if (c.getDrain() > 0 && !c.hasPendingOut())
	{
		if (!c.drainSocket())
			closeIt = true;
		return;
	}
	if (_cgis.count(_fds[i].fd))
	{
		if (!c.readFromSocket())
			closeIt = true;
		else
			c.clearIn();
		return;
	}
	if (!c.readFromSocket())
	{
		closeIt = true;
		return;
	}
	if (!c.isRequestComplet())
		return;
	Request req;
	if (!req.parse(c.getIn()))
	{
		c.setResponse(
			"HTTP/1.1 400 Bad Request\r\n"
			"Content-Length: 11\r\n"
			"Connection: close\r\n\r\n"
			"Bad Request");
		c.clearIn();
		_fds[i].events = POLLOUT;
		return;
	}
	Response res;
	CGI::Config cgiCfg;
	std::string addr = c.getAddr();	
	std::string port = c.getPort();
	int r = res.prepareCGIConfig(
		req, c.getDefaultConfig(), cgiCfg, addr, port);
	if (r == 1)
	{
		req.swapBody(cgiCfg.body);
		c.clearIn();
		CGI* cgi = new CGI();
		if (cgi->start(cgiCfg))
		{
			_cgis[_fds[i].fd] = cgi;
			c.clearIn();
			_fds[i].events = POLLIN;
			return;
		}
		delete cgi;
		c.setResponse(
			"HTTP/1.1 500 Internal Server Error\r\n"
			"Content-Length: 21\r\n"
			"Connection: close\r\n\r\n"
			"Internal Server Error");
	}
	else if (r == -1)
		c.setResponse(res.serialize());
	else
	{
		res.build(req, c.getDefaultConfig());
		c.setResponse(res.serialize());
	}
	size_t missing = c.missingBody();
	c.setDrain(missing <= MAX_DRAIN ? missing : 0);
	c.clearIn();
	_fds[i].events = POLLOUT;
}

void	Server::pollCgis()
{
	std::vector<int> finished;
	for (std::map<int, CGI*>::iterator it = _cgis.begin();
		 it != _cgis.end(); ++it)
	{
		CGI* cgi = it->second;
		short inEv = 0;
		short outEv = 0;
		int inFd = cgi->getInputFd();
		int outFd = cgi->getOutputFd();
		for (size_t k = _fds.size(); k < _pollBuf.size(); k++)
		{
			if (inFd >= 0 && _pollBuf[k].fd == inFd)
				inEv = _pollBuf[k].revents;
			else if (outFd >= 0 && _pollBuf[k].fd == outFd)
				outEv = _pollBuf[k].revents;
		}
		CGI::Result res = cgi->handleEvents(inEv, outEv);
		if (!res.ready)
			continue;
		std::map<int, Client>::iterator cl =
			_clients.find(it->first);
		if (cl != _clients.end())
		{
			cl->second.setResponse(res.headers, res.body);
			for (size_t k = 0; k < _fds.size(); k++)
			{
				if (_fds[k].fd == it->first)
					_fds[k].events = POLLOUT;
			}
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
	{
		if (c.getDrain() > 0)
		{
			_fds[i].events = POLLIN;
			return;
		}
		closeIt = true;
	}
}

void	Server::run()
{
	while (true)
	{
		_pollBuf = _fds;
		for (std::map<int, CGI*>::iterator it = _cgis.begin();
			 it != _cgis.end(); ++it)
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
		int timeout = _cgis.empty() ? 1000 : 50;
		int pollResult = poll(
			&_pollBuf[0], _pollBuf.size(), timeout);
		if (pollResult < 0)
		{
			if (errno == EINTR)
				continue;
			std::cerr << "Error: poll() failed: "
					  << strerror(errno) << std::endl;
			break;
		}
		size_t polledFdCount = _fds.size();

		for (size_t i = 0; i < polledFdCount; i++)
			_fds[i].revents = _pollBuf[i].revents;
		pollCgis();
		std::set<int> toClose;
		for (size_t i = 0; i < polledFdCount; i++)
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
				toClose.insert(_fds[i].fd);
		}
		std::time_t now = std::time(NULL);
		for (std::map<int, Client>::iterator it = _clients.begin();
			 it != _clients.end(); ++it)
		{
			if (_cgis.count(it->first))
				continue;

			if (now - it->second.getLastActivity()
				>= CLIENT_IDLE_TIMEOUT)
			{
				toClose.insert(it->first);
				std::cout << "Client fd " << it->first
						  << " timed out after "
						  << CLIENT_IDLE_TIMEOUT
						  << " seconds" << std::endl;
			}
		}
		for (std::set<int>::iterator it = toClose.begin();
			 it != toClose.end(); ++it)
			removeClient(*it);
	}
}
