/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Client.hpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: imatouil <imatouil@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/10 18:54:47 by imatouil          #+#    #+#             */
/*   Updated: 2026/12/03 21:50:51 by imatouil         ###   ########.fr       */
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

	public:
		Client();
		explicit Client(int clientFd, const ServerConfig* config = NULL);
		Client(const Client& obj);
		Client& operator=(const Client& obj);
		~Client();

		int	getFd() const;
		const std::string& getIn() const;
		const ServerConfig* getDefaultConfig() const;
		std::time_t getLastActivity() const;

		bool	hasPendingOut() const;
		bool	readFromSocket();
		bool	writeToSocket();
		bool	isRequestComplet() const;
		bool	isResponseSent() const;
		void	setResponse(const std::string& resp);
		void	setResponse(const std::string& head, std::string& body);
		void	clearIn();
};

#endif
