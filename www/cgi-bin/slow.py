#!/usr/bin/env python3
import os
import sys
import time

print("Content-Type: text/html")
print()

print("<h1>Slow CGI Test</h1>")
print("<p>Starting slow operation...</p>")
sys.stdout.flush()

# Sleep for 5 seconds (should be less than 30s timeout)
time.sleep(5)

print("<p>Slow operation completed!</p>")
print("<p>Method: {}</p>".format(os.environ.get('REQUEST_METHOD', 'unknown')))