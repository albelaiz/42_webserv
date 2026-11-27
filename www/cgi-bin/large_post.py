#!/usr/bin/env python3
import os
import sys
from html import escape

sys.stdout.reconfigure(encoding='utf-8')

print("Content-Type: text/html")
print()

try:
    content_length = int(os.environ.get('CONTENT_LENGTH') or 0)
except ValueError:
    content_length = 0

# Read raw bytes so the length is the real byte count
raw = sys.stdin.buffer.read(content_length) if content_length > 0 else b""
body = raw.decode('utf-8', errors='replace')

print("<h1>Large POST Test</h1>")
print("<p>Content-Length: {}</p>".format(content_length))
print("<p>Body length received: {}</p>".format(len(raw)))
print("<p>Match: {}</p>".format("YES" if len(raw) == content_length else "NO"))
print("<p>First 100 chars: {}</p>".format(escape(body[:100])))
print("<p>Last 100 chars: {}</p>".format(escape(body[-100:] if len(body) > 100 else body)))