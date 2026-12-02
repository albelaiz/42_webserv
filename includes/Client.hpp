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
#include <ctime>
#include "ConfigData.hpp"

class Client
{
	private:
		int					_fd;
		std::string			_in;
		std::string			_out;
		ssize_t				_sent;
		const ServerConfig*	_defaultConfig;
		std::string			_remoteAddr;	// "a.b.c.d" of the peer (for CGI)
		time_t				_lastActivity;	// last successful recv/send
		bool				_tooLarge;		// body bigger than client_max_body_size
	public:
		static const size_t	MAX_HEADER_SIZE = 32768;	// bigger header block -> 400
		static const int	IDLE_TIMEOUT = 30;			// seconds without any I/O

		Client();
		explicit Client(int clinetFd, const ServerConfig* config = NULL,
				const std::string& remoteAddr = "127.0.0.1");
		Client(const Client& obj);
		Client&	operator=(const Client& obj);
		~Client();

		int	getFd() const;
		const std::string& getIn() const;
		const ServerConfig* getDefaultConfig() const;
		const std::string& getRemoteAddr() const;
		time_t	getLastActivity() const;
		bool	isTooLarge() const;
		
		bool	hasPendingOut() const;
		bool	readFromSocket();
		bool	writeToSocket();
		bool	isRequestComplet();
		bool	isResponseSent() const;
		void	setResponse(const std::string& resp);
		void	setResponse(const std::string& head, std::string& body);
		void	clearIn();
};

#endif