#!/usr/bin/env python3
# Proves the CGI runs inside its own directory: opens a sibling file by a relative path.
import os
print("Content-Type: text/plain")
print()
with open("crash.py") as f:
    print("relative-open-ok", len(f.read()) > 0)
print("cwd=" + os.getcwd())
