#!/bin/sh
# Web UI tests: headless Chromium against a mock of the ESPHome web server
# (tests/mock_esphome.py), desktop and mobile, ESP32-S3/M5 and Shelly entity sets.
# Needs: pip install pyyaml playwright && playwright install chromium
# (a system Chrome is used if CHROME points to it). Run from anywhere:
#   sh tests/run_ui_tests.sh
cd "$(dirname "$0")/.." || exit 1
[ -z "$CHROME" ] && [ -x /usr/bin/google-chrome ] && export CHROME=/usr/bin/google-chrome
mkdir -p tests/shots
FAIL=0
run() {  # port url-mode device test-script [args...]
  port=$1 mode=$2 dev=$3
  shift 3
  MOCK_DEVICE=$dev python3 tests/mock_esphome.py www "$port" "$mode" >"/tmp/mock_$port.log" 2>&1 &
  pid=$!
  python3 - "$port" <<'PY'
import socket, sys, time
for _ in range(100):
    try:
        socket.create_connection(("127.0.0.1", int(sys.argv[1])), 0.2).close()
        break
    except OSError:
        time.sleep(0.1)
PY
  echo "== $* ($dev, $mode)"
  if python3 "$@" >"/tmp/ui_out_$port.txt" 2>&1; then
    tail -n 1 "/tmp/ui_out_$port.txt"
  else
    grep -E "FAIL|Error|Traceback" "/tmp/ui_out_$port.txt" | head -n 30
    tail -n 1 "/tmp/ui_out_$port.txt"
    FAIL=1
  fi
  kill "$pid" 2>/dev/null
  wait "$pid" 2>/dev/null
}
run 8091 object_id s3 tests/ui_test.py http://127.0.0.1:8091 tests/shots object_id
run 8092 name s3 tests/ui_test.py http://127.0.0.1:8092 tests/shots name
run 8093 v2026 s3 tests/ui_test.py http://127.0.0.1:8093 tests/shots v2026
run 8094 v2026 shelly tests/ui_test_shelly.py http://127.0.0.1:8094 tests/shots
run 8095 object_id s3 tests/touch_test.py http://127.0.0.1:8095
run 8096 v2026 s3 tests/ui_test_zones.py http://127.0.0.1:8096 tests/shots
run 8097 v2026 s3 tests/ui_test_valves.py http://127.0.0.1:8097 tests/shots
MOCK_VALVES=0; export MOCK_VALVES
run 8098 v2026 shelly tests/ui_test_valves.py http://127.0.0.1:8098 tests/shots without-valves
unset MOCK_VALVES
[ $FAIL -eq 0 ] && echo "UI TESTS: ALL PASSED" || echo "UI TESTS: FAILURES"
exit $FAIL
