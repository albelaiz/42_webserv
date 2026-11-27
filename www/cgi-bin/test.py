#!/usr/bin/env python3
import os
import sys
from html import escape

sys.stdout.reconfigure(encoding='utf-8')

print("Content-Type: text/html")
print()

def env(name, default):
    return escape(os.environ.get(name, default))

print("<h1>Python CGI Works!</h1>")
for label, var, default in [
    ("Method", "REQUEST_METHOD", "unknown"),
    ("Query String", "QUERY_STRING", "empty"),
    ("Content-Type", "CONTENT_TYPE", "none"),
    ("Content-Length", "CONTENT_LENGTH", "0"),
    ("Server Software", "SERVER_SOFTWARE", "unknown"),
    ("Server Name", "SERVER_NAME", "unknown"),
    ("Server Port", "SERVER_PORT", "unknown"),
    ("Remote Addr", "REMOTE_ADDR", "unknown"),
    ("Remote Port", "REMOTE_PORT", "unknown"),
    ("Request URI", "REQUEST_URI", "unknown"),
    ("Script Name", "SCRIPT_NAME", "unknown"),
    ("Script Filename", "SCRIPT_FILENAME", "unknown"),
    ("Path Info", "PATH_INFO", "none"),
    ("Path Translated", "PATH_TRANSLATED", "none"),
    ("Gateway Interface", "GATEWAY_INTERFACE", "unknown"),
    ("Server Protocol", "SERVER_PROTOCOL", "unknown"),
]:
    print("<p>{}: {}</p>".format(label, env(var, default)))

# Read and echo POST body if present (read bytes, not characters)
if os.environ.get('REQUEST_METHOD') == 'POST':
    try:
        content_length = int(os.environ.get('CONTENT_LENGTH') or 0)
    except ValueError:
        content_length = 0
    if content_length > 0:
        body = sys.stdin.buffer.read(content_length).decode('utf-8', errors='replace')
        print("<h2>POST Body:</h2>")
        print("<pre>{}</pre>".format(escape(body)))

# Print all HTTP_* headers
print("<h2>HTTP Headers:</h2>")
print("<ul>")
for key, value in sorted(os.environ.items()):
    if key.startswith('HTTP_'):
        print("<li>{}: {}</li>".format(escape(key), escape(value)))
print("</ul>")