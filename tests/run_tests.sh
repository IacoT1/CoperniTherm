#!/bin/sh
# Host-side checks (no ESPHome needed). Run from the project folder: sh tests/run_tests.sh
# All the checks run even if one fails; the exit code is 1 if anything failed.
cd "$(dirname "$0")" || exit 1
INC="-I stub -I ../components/tstat -I ../components/otsim -DCONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY=1"
FAIL=0
bad() { echo "FAILED"; FAIL=1; }
check() {  # command [args...]: prints the last line of its output, and the failed checks if any
  "$@" >/tmp/host_out.txt
  rc=$?
  [ $rc -eq 0 ] || grep -E "^ +FAIL" /tmp/host_out.txt | head -n 30
  tail -n 1 /tmp/host_out.txt
  return $rc
}
echo "== control simulation";   g++ -std=gnu++17 -O2 -I stub -o /tmp/sim_core sim_core.cpp && check /tmp/sim_core || bad
echo "== MQTT bridge";          g++ -std=gnu++17 -O1 $INC mqtt_bridge_test.cpp -o /tmp/mqtt_test -lpthread && check /tmp/mqtt_test || bad
echo "== Ecowitt HTTP receiver"; g++ -std=gnu++17 -O1 $INC http_receiver_test.cpp -o /tmp/http_test -lpthread && check /tmp/http_test || bad
echo "== zones and web login";  g++ -std=gnu++17 -O1 -Wall $INC zones_test.cpp -o /tmp/zones_test -lpthread && check /tmp/zones_test || bad
echo "== thermostats of the network"; g++ -std=gnu++17 -O1 -Wall -Wextra -I ../components/tstat net_test.cpp -o /tmp/net_test && check /tmp/net_test || bad
echo "== MQTT server (broker)"; g++ -std=gnu++17 -O1 -DTSTAT_BROKER_TEST_SNDBUF=8192 -I stub -I ../components/tstat broker_host.cpp -o /tmp/broker_host -lpthread && check python3 broker_test.py /tmp/broker_host || bad
echo "== radiator valves (BLU TRV)"; g++ -std=gnu++17 -O2 -Wall -Wextra -I ../components/blutrv trv_test.cpp -o /tmp/trv_test && check /tmp/trv_test || bad
echo "== OpenTherm boiler simulator"; g++ -std=gnu++17 -O2 -I ../components/otsim otsim_test.cpp -o /tmp/otsim_test && check /tmp/otsim_test || bad
echo "== OpenTherm guard";      g++ -std=gnu++17 -O2 -Wall -I ../components/tstat -I ../components/otsim otguard_test.cpp -o /tmp/otguard_test && check /tmp/otguard_test || bad
echo "== simulator component";  g++ -std=gnu++17 -fsyntax-only -Wall $INC ../components/otsim/otsim.cpp && echo OK || bad
echo "== YAML configuration";   python3 check_yaml.py ../smart-thermostat.yaml ../thermostat-m5.yaml ../thermostat-shelly1g3.yaml ../thermostat-shelly1g4.yaml ../opentherm-boiler-sim.yaml || bad
for Y in smart-thermostat thermostat-m5 thermostat-shelly1g3 thermostat-shelly1g4 opentherm-boiler-sim; do
  echo "== YAML lambdas: $Y.yaml"; python3 gen_lambdas.py ../$Y.yaml /tmp/lambdas_$Y.cpp && g++ -std=gnu++17 -fsyntax-only -Wall $INC /tmp/lambdas_$Y.cpp && echo OK || bad
done
echo "UI preview: python3 tests/mock_esphome.py www 8080  ->  http://127.0.0.1:8080"
[ $FAIL -eq 0 ] && echo "HOST TESTS: ALL PASSED" || echo "HOST TESTS: FAILURES"
exit $FAIL
