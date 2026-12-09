#!/bin/sh
# Host-side checks (no ESPHome needed). Run from the project folder: sh tests/run_tests.sh
set -e
cd "$(dirname "$0")"
INC="-I stub -I ../components/tstat -I ../components/otsim -DCONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY=1"
echo "== control simulation";   g++ -std=gnu++17 -O2 -I stub -o /tmp/sim_core sim_core.cpp && /tmp/sim_core | tail -1
echo "== MQTT bridge";          g++ -std=gnu++17 -O1 $INC mqtt_bridge_test.cpp -o /tmp/mqtt_test -lpthread && /tmp/mqtt_test | tail -1
echo "== Ecowitt HTTP receiver"; g++ -std=gnu++17 -O1 $INC http_receiver_test.cpp -o /tmp/http_test -lpthread && /tmp/http_test | tail -1
echo "== MQTT server (broker)"; g++ -std=gnu++17 -O1 -DTSTAT_BROKER_TEST_SNDBUF=8192 -I stub -I ../components/tstat broker_host.cpp -o /tmp/broker_host -lpthread && python3 broker_test.py /tmp/broker_host | tail -1
echo "== OpenTherm boiler simulator"; g++ -std=gnu++17 -O2 -I ../components/otsim otsim_test.cpp -o /tmp/otsim_test && /tmp/otsim_test | tail -1
echo "== OpenTherm guard";      g++ -std=gnu++17 -O2 -Wall -I ../components/tstat -I ../components/otsim otguard_test.cpp -o /tmp/otguard_test && /tmp/otguard_test | tail -1
echo "== simulator component";  g++ -std=gnu++17 -fsyntax-only -Wall $INC ../components/otsim/otsim.cpp && echo OK
echo "== YAML configuration";   python3 check_yaml.py ../smart-thermostat.yaml ../thermostat-m5.yaml ../thermostat-shelly1g3.yaml ../thermostat-shelly1g4.yaml ../opentherm-boiler-sim.yaml
for Y in smart-thermostat thermostat-m5 thermostat-shelly1g3 thermostat-shelly1g4 opentherm-boiler-sim; do
  echo "== YAML lambdas: $Y.yaml"; python3 gen_lambdas.py ../$Y.yaml /tmp/lambdas_$Y.cpp && g++ -std=gnu++17 -fsyntax-only -Wall $INC /tmp/lambdas_$Y.cpp && echo OK
done
echo "UI preview: python3 tests/mock_esphome.py www 8080  ->  http://127.0.0.1:8080"
