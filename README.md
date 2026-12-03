*This project has been created as part of the 42 curriculum by [<yaamaich>, [<albelaiz>, <imatouil>]].*

# Webserv

## Description

Webserv is an HTTP server written in C++ 98, built to understand how HTTP works under the hood. It can be tested with a real web browser and compared against NGINX.

**Features**
- Non-blocking I/O driven by a single `poll()` loop (listening sockets included)
- Multiple `interface:port` pairs, each serving different content
- `GET`, `POST` and `DELETE` methods
- Static website serving, directory listing, default index files
- File uploads from clients
- HTTP redirections and custom/default error pages
- CGI execution based on file extension (chunked requests are un-chunked)
- Configurable client body size limit

## Instructions

**Build**
```bash
make        # builds ./webserv
make clean  # removes object files
make fclean # removes objects and binary
make re     # full rebuild
```
Compiled with `c++ -Wall -Wextra -Werror -std=c++98`.

**Run**
```bash
./webserv [configuration file]
```
If no file is given, a default path is used.

**Configuration** (inspired by NGINX's `server` block)
```nginx
server {
    listen 127.0.0.1:8080;
    client_max_body_size 1M;
    error_page 404 /errors/404.html;

    location / {
        methods GET POST DELETE;
        root /var/www/site;
        index index.html;
        autoindex off;
    }
    location /upload {
        methods POST;
        upload_store /var/www/uploads;
    }
    location /old {
        return 301 /new;
    }
    location /cgi-bin {
        cgi_ext .py;
    }
}
```
> Directive names above are examples — adapt them to the ones your parser supports.

**Test**
```bash
curl -i http://localhost:8080/
curl -X POST -F "file=@test.txt" http://localhost:8080/upload
curl -X DELETE http://localhost:8080/upload/test.txt
```

## Resources

- [RFC 1945 – HTTP/1.0](https://datatracker.ietf.org/doc/html/rfc1945)
- [RFC 9110 – HTTP Semantics](https://datatracker.ietf.org/doc/html/rfc9110)
- [RFC 3875 – CGI 1.1](https://datatracker.ietf.org/doc/html/rfc3875)
- [NGINX documentation](https://nginx.org/en/docs/)
- [Beej's Guide to Network Programming](https://beej.us/guide/bgnet/)

**AI usage**
AI was used to <describe tasks, e.g. explain HTTP/CGI concepts, suggest test ideas, review the README>. All AI-generated content was reviewed, tested and understood by the team, and peer-reviewed before use.
