// www/cgi-bin/test.cpp
#include <iostream>
#include <cstdlib>

int main()
{
    std::cout << "Content-Type: text/html\r\n\r\n";
    std::cout << "<h1>C++ CGI works</h1>\n";

    const char *method = std::getenv("REQUEST_METHOD");
    std::cout << "<p>Method: " << (method ? method : "unknown") << "</p>\n";
    return 0;
}