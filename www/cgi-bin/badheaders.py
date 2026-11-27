#!/usr/bin/env python3
import os
import sys

# Output headers without the required blank line separator
print("Content-Type: text/html")
print("X-Custom: value")
# Missing blank line!
print("<h1>Bad Headers</h1>")