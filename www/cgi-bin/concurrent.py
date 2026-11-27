#!/usr/bin/env python3
import os
import sys
import time
import random

print("Content-Type: text/html")
print()

# Random sleep between 0.1 and 1 second to simulate variable load
sleep_time = random.uniform(0.1, 1.0)
time.sleep(sleep_time)

print("<h1>Concurrent CGI Test</h1>")
print("<p>Request processed after {:.2f}s</p>".format(sleep_time))
print("<p>Method: {}</p>".format(os.environ.get('REQUEST_METHOD', 'unknown')))
print("<p>PID: {}</p>".format(os.getpid()))