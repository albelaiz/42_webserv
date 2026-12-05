#!/bin/sh
# Regression test: a missing target must give 404 before any 405 method check.
# Usage: sh tests/routing_test.sh   (run from the repo root, after `make`)

PORT=18080
CONF=/tmp/webserv_routing_test.conf
sed -e "s/8080/$PORT/; s/8081/$((PORT + 1))/" configs/default.conf > "$CONF"

./webserv "$CONF" > /tmp/webserv_routing_test.log 2>&1 &
PID=$!
trap 'kill $PID 2>/dev/null; rm -f "$CONF"' EXIT
sleep 1

FAIL=0

# check METHOD PATH EXPECTED_STATUS [EXPECTED_ALLOW]
check() {
    out=$(curl -s -i -X "$1" -d 'a=b' "http://127.0.0.1:$PORT$2" | tr -d '\r')
    status=$(printf '%s\n' "$out" | head -1 | cut -d' ' -f2)
    allow=$(printf '%s\n' "$out" | grep -i '^Allow:' | cut -d' ' -f2-)
    if [ "$status" != "$3" ] || { [ -n "$4" ] && [ "$allow" != "$4" ]; }; then
        echo "FAIL $1 $2: got $status (Allow: $allow), want $3 ${4:+(Allow: $4)}"
        FAIL=1
    else
        echo "ok   $1 $2 -> $status${allow:+ (Allow: $allow)}"
    fi
}

check POST   /fsadgafgdf        404
check DELETE /fsadgafgdf        404
check PUT    /fsadgafgdf        404
check POST   /errors/nope       404
check GET    /fsadgafgdf        404
check POST   /index.html        405 GET
check DELETE /index.html        405 GET
check POST   /errors/404.html   405 GET
check GET    /index.html        200

exit $FAIL
