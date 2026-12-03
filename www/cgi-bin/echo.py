#!/usr/bin/env python3
# Reads the request body from stdin (until EOF) and sends it back on stdout.
import os
import sys

body = sys.stdin.buffer.read()          # read stdin until EOF

sys.stdout.write("Content-Type: application/octet-stream\r\n")
sys.stdout.write("X-Content-Length-Env: " + os.environ.get("CONTENT_LENGTH", "") + "\r\n")
sys.stdout.write("X-Bytes-Read: " + str(len(body)) + "\r\n")
sys.stdout.write("\r\n")
sys.stdout.flush()
sys.stdout.buffer.write(body)           # echo the body exactly