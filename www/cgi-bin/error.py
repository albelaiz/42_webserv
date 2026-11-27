#!/usr/bin/env python3
import os
import sys

# Return a custom status code
print("Status: 418 I'm a teapot")
print("Content-Type: text/html")
print()
print("<h1>418 I'm a teapot</h1>")
print("<p>This CGI script returns a custom status code.</p>")
sys.exit(0)