/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.hpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: imatouil <imatouil@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/10 16:21:36 by imatouil          #+#    #+#             */
/*   Updated: 2026/12/03 21:52:56 by imatouil         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef SERVER_HPP
#define SERVER_HPP

#include <vector>
#include <map>
#include <set>
#include <string>
#include <ctime>
#include <poll.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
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
		std::vector<struct pollfd>			_pollBuf;
		std::map<int, Client>				_clients;
		std::map<int, CGI*>					_cgis;

		Server(const Server &);
		Server& operator=(const Server &);

		void	acceptClient(int listenerFd);
		void	handelRead(size_t i, bool &closeIt);
		void	handelWrite(size_t i, bool &closeIt);
		void	removeClient(int clientFd);
		void	addPollFd(int fd, short events);
		bool	isListener(int fd) const;
		void	pollCgis();
		void	dropCgi(int clientFd);

	public:
		explicit Server(const std::vector<ServerConfig> &configs);
		~Server();

		bool	init();
		void	run();
};

#endif