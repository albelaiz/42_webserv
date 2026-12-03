----------------------------254589485120879642650444
Content-Disposition: form-data; name=""; filename="test.sh"
Content-Type: application/x-sh

#!/bin/sh
echo "Content-Type: text/html"
echo ""
echo "<h1>Shell CGI Works!</h1>"
echo "<p>Method: $REQUEST_METHOD</p>"
echo "<p>Query String: $QUERY_STRING</p>"
echo "<p>Content-Type: $CONTENT_TYPE</p>"
echo "<p>Content-Length: $CONTENT_LENGTH</p>"
echo "<p>Server Software: $SERVER_SOFTWARE</p>"
echo "<p>Server Name: $SERVER_NAME</p>"
echo "<p>Server Port: $SERVER_PORT</p>"
echo "<p>Remote Addr: $REMOTE_ADDR</p>"
echo "<p>Remote Port: $REMOTE_PORT</p>"
echo "<p>Request URI: $REQUEST_URI</p>"
echo "<p>Script Name: $SCRIPT_NAME</p>"
echo "<p>Script Filename: $SCRIPT_FILENAME</p>"
echo "<p>Path Info: $PATH_INFO</p>"
echo "<p>Path Translated: $PATH_TRANSLATED</p>"
echo "<p>Gateway Interface: $GATEWAY_INTERFACE</p>"
echo "<p>Server Protocol: $SERVER_PROTOCOL</p>"

if [ "$REQUEST_METHOD" = "POST" ]; then
    if [ -n "$CONTENT_LENGTH" ] && [ "$CONTENT_LENGTH" -gt 0 ]; then
        echo "<h2>POST Body:</h2>"
        echo "<pre>"
        # Read exactly CONTENT_LENGTH bytes, don't rely on EOF
        head -c "$CONTENT_LENGTH"
        echo ""
        echo "</pre>"
    fi
fi

echo "<h2>HTTP Headers:</h2>"
echo "<ul>"
env | grep '^HTTP_' | while read -r line; do
    echo "<li>$line</li>"
done
echo "</ul>"
----------------------------254589485120879642650444--
