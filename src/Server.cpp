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


// Server::Server(int port) : _port(port), _listener(-1) {};

Server::Server(const std::vector<ServerConfig> &configs) : _configs(configs) {}

Server::~Server()
{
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
	int cfd = accept(listenerFd, NULL, NULL);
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
    _clients[cfd] = Client(cfd, conf);
    std::cout << "New client accepted on fd: " << cfd << std::endl;
}

void	Server::removeClient(int clienfd)
{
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
        closeIT = true;
        return;
    }
    if (c.isRequestComplet())
    {
        Request req;
        if (req.parse(c.getIn()))
        {
            Response res;
            res.build(req, c.getDefaultConfig());
            c.setResponse(res.serialize());
        }
        else
        {
            c.setResponse("HTTP/1.1 400 Bad Request\r\nContent-Length: 11\r\n\r\nBad Request");
        }
        _fds[i].events = POLLOUT;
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
		if (poll(&_fds[0], _fds.size(), -1) < 0)
			break;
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
