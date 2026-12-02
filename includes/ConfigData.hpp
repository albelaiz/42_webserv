/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   ConfigData.hpp                                     :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: imatouil <imatouil@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/20 13:04:26 by imatouil          #+#    #+#             */
/*   Updated: 2026/11/29 19:45:31 by imatouil         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef CONFIGDATA_HPP
#define CONFIGDATA_HPP

#include <string>
#include <vector>
#include <map>
#include <cstddef>

struct LocationConfig
{
	std::string							_path;
	std::vector<std::string>			_allowedMethods;
	std::string							_root;
	std::string							_index;
	bool								_autoindex;
	std::string							_redirect;		// target URL
	int									_redirectCode;	// 301, 302, ...
	std::string							_uploadStor;
	std::map<std::string, std::string>	_cgi;
	size_t 								_clientMaxBodySize;
	bool    							_hasClientMaxBodySize;
	LocationConfig();
};

struct ServerConfig
{
	std::string					_host;
	int							_port;
	std::vector<std::string>	_serverNames;
	size_t						_clientMaxBodySize;
	std::map<int, std::string>	_errorPages;
	std::vector<LocationConfig>	_locatios;
	ServerConfig();
};

#endif
