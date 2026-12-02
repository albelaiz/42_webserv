/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   ConfigData.cpp                                     :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: imatouil <imatouil@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/20 13:04:24 by imatouil          #+#    #+#             */
/*   Updated: 2026/11/29 19:53:23 by imatouil         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../includes/ConfigData.hpp"

LocationConfig::LocationConfig() :
                _path(""),
                _root("./www"),
                _index("index.html"),
                _autoindex(false),
                _redirect(""),
                _redirectCode(0),
                _uploadStor(""),
                _clientMaxBodySize(0),
                _hasClientMaxBodySize(false)
{
    _allowedMethods.push_back("GET");
}

ServerConfig::ServerConfig() :
				_host("0.0.0.0"),
				_port(8080),
				_clientMaxBodySize(1024 * 1024) {}
