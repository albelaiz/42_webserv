*This project has been created as part of the 42 curriculum by yaamaich, albelaiz, imatouil.*

# Webserv

## Description

Webserv is an HTTP server written in C++98 as part of the 42 curriculum. The goal of the project is to understand how web servers work internally by implementing an HTTP server from scratch, including network communication, HTTP request parsing, response generation, configuration handling, and CGI execution.

The server can be accessed using a standard web browser or tested with command-line tools such as `curl`. Its configuration is inspired by NGINX.

### Features

- Non-blocking I/O managed through a single `poll()` event loop, including listening sockets.
- Support for multiple listening interface and port combinations.
- Support for the HTTP methods `GET`, `POST`, and `DELETE`.
- Static file serving, directory listings, and default index files.
- Client file uploads.
- HTTP redirections and custom or default error pages.
- CGI (Common Gateway Interface) execution based on file extensions.
- Decoding of chunked request bodies before CGI execution.
- Configurable maximum client request body size.

## Instructions

### Prerequisites

- A C++ compiler supporting the C++98 standard.
- `make`.
- A Unix-like environment supporting POSIX sockets and `poll()`.
- A web browser or `curl` for manual testing.
- The appropriate script interpreter when testing CGI scripts.

### Compilation

From the root of the Git repository, run:

```bash
make
```

The executable is named `webserv`. The project is compiled using the following flags:

```text
-Wall -Wextra -Werror -std=c++98
```

Other available Makefile commands:

| Command | Description |
| --- | --- |
| `make clean` | Removes object files. |
| `make fclean` | Removes object files and the executable. |
| `make re` | Cleans and rebuilds the project. |

### Execution

Run the server with a configuration file:

```bash
./webserv configs/default.conf
```

You can also start the server without specifying a configuration file to use its built-in default configuration path:

```bash
./webserv
```

### Configuration

The configuration file defines how the server handles incoming HTTP requests. It can be used to configure listening addresses and ports, document roots, allowed HTTP methods, index files, directory listings, uploads, redirections, error pages, CGI execution, and client body size limits.

Refer to the configuration files supplied with the repository for the exact supported directives and syntax.

### Usage and testing

For a server configured to listen on `127.0.0.1:8080`, open the following URL in a browser:

```text
http://127.0.0.1:8080/
```

Alternatively, send an HTTP GET request using `curl`:

```bash
curl -i http://127.0.0.1:8080/
```

For a configuration that enables uploads and deletion at `/upload`, the following commands illustrate POST and DELETE requests using a disposable test file:

```bash
printf 'Webserv test file\n' > test.txt
curl -i -X POST -F 'file=@test.txt' http://127.0.0.1:8080/upload
curl -i -X DELETE http://127.0.0.1:8080/upload/test.txt
```

Adjust the port, routes, and uploaded filename to match the active configuration. The expected status codes and responses depend on the configured routes and allowed methods.

Stop the server with `Ctrl+C`.

## Resources

### Documentation and references

- [RFC 1945 — HTTP/1.0](https://datatracker.ietf.org/doc/html/rfc1945): HTTP/1.0 protocol fundamentals.
- [RFC 9110 — HTTP Semantics](https://datatracker.ietf.org/doc/html/rfc9110): HTTP methods, headers, status codes, and semantics.
- [RFC 9112 — HTTP/1.1](https://datatracker.ietf.org/doc/html/rfc9112): HTTP/1.1 message syntax, framing, and chunked transfer coding.
- [RFC 3875 — CGI/1.1](https://datatracker.ietf.org/doc/html/rfc3875): CGI interfaces, environment variables, and communication with scripts.
- [NGINX documentation](https://nginx.org/en/docs/): Reference for web server behavior and configuration concepts.
- [Beej's Guide to Network Programming](https://beej.us/guide/bgnet/): Introduction to socket programming and network communication.
- [Linux manual pages](https://man7.org/linux/man-pages/): Reference for system calls and functions such as `socket()`, `bind()`, `listen()`, `accept()`, `poll()`, `fork()`, `execve()`, and `waitpid()`.

### AI usage

AI was used solely for studying and learning, helping us better understand HTTP, networking, sockets, CGI, and web server architecture.
