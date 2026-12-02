/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.hpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: emad <emad@student.42.fr>                  +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/10 16:21:36 by imatouil          #+#    #+#             */
/*   Updated: 2026/10/22 12:55:15 by emad             ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef SERVER_HPP
#define SERVER_HPP

#include <vector>
#include <map>
#include <string>
#include <poll.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <cstring>
#include <iostream>

#include "ConfigData.hpp"
#include "Client.hpp"
#include "CGI.hpp"

class Server
{
	private:
		std::vector<ServerConfig>			_configs;
		std::vector<int>					_listeners;
		std::map<int, const ServerConfig*>	_listenerConfig;
		std::vector<struct pollfd>			_fds;
		std::vector<struct pollfd>			_pollBuf; // _fds + CGI pipes
		std::map<int, Client>				_clients;
		std::map<int, CGI*>					_cgis; // client fd -> running CGI

		Server(const Server &);
		Server& operator=(const Server &);

		void	acceptClient(int listnerFd);
		void	handelRead(size_t i, bool &closeIt);
		void	handelWrite(size_t i, bool &closeIt);
		void	removeClient(int clienfd); // add sgs yssy
		void	addPollFd(int fd, short events);
		bool	isListener(int fd) const;
		void	pollCgis();
		void	dropCgi(int clientFd);
		void	closeIdleClients();
	public:
		// explicit Server(int port);
		explicit Server(const std::vector<ServerConfig> &configs);
		~Server();
		
		bool	init(); // socket, bind, listen, non-blocking
		void	run(); // poll loop
};

#endif