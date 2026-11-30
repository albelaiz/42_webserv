/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Client.hpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: imatouil <imatouil@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/10 18:54:47 by imatouil          #+#    #+#             */
/*   Updated: 2026/11/29 23:12:59 by imatouil         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <string>
#include <cstddef>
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
	public:
		Client();
		explicit Client(int clinetFd, const ServerConfig* config = NULL);
		Client(const Client& obj);
		Client&	operator=(const Client& obj);
		~Client();

		int	getFd() const;
		const std::string& getIn() const;
		const ServerConfig* getDefaultConfig() const;
		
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