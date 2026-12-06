/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Client.hpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: yaamaich <yaamaich@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/10 18:54:47 by imatouil          #+#    #+#             */
/*   Updated: 2026/12/06 20:22:34 by yaamaich         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <string>
#include <cstddef>
#include <ctime>
#include <sys/socket.h>
#include <unistd.h>
#include "ConfigData.hpp"

class Client
{
	private:
		int					_fd;
		std::string			_in;
		std::string			_out;
		ssize_t				_sent;
		const ServerConfig*	_defaultConfig;
		std::time_t			_lastActivity;
		std::string			_addr;	
		std::string			_port;	
		size_t				_drainLeft;	

	public:
		Client();
		explicit Client(int clientFd, const ServerConfig* config = NULL,
				const std::string& addr = "127.0.0.1",
				const std::string& port = "0");
		Client(const Client& obj);
		Client& operator=(const Client& obj);
		~Client();

		int	getFd() const;
		const std::string& getIn() const;
		const ServerConfig* getDefaultConfig() const;
		std::time_t getLastActivity() const;
		const std::string& getAddr() const;
		const std::string& getPort() const;

		bool	hasPendingOut() const;
		bool	readFromSocket();
		bool	writeToSocket();
		bool	isRequestComplet() const;
		bool	isResponseSent() const;
		void	setResponse(const std::string& resp);
		void	setResponse(const std::string& head, std::string& body);
		void	clearIn();
		size_t	missingBody() const;
		void	setDrain(size_t bytes);
		size_t	getDrain() const;
		bool	drainSocket();
};

#endif
