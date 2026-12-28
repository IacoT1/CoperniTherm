"""Smart Thermostat helper component.

Loads the C++ headers of this folder into the build and makes sure the
ESP-IDF pieces used by the runtime-configurable MQTT bridge are part of the
firmware:

* the esp-mqtt client: ESP-IDF ``mqtt`` component up to ESP-IDF 5, managed
  component ``espressif/mqtt`` from ESP-IDF 6 (default since ESPHome 2026.12)
* ESP-IDF ``esp_http_server`` (Ecowitt HTTP receiver, its own port)
* lwIP sockets for the built-in MQTT server (``mqtt_server_max_clients``)
* mbedTLS certificate bundle (``TLS (CA bundle)`` security mode)
* ESP-TLS insecure option (``TLS (insecure)`` security mode)

Written defensively: it only relies on APIs that exist in every recent
ESPHome release and probes optional helpers at runtime.
"""

import logging

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.core import CORE

_LOGGER = logging.getLogger(__name__)

CODEOWNERS = []
DEPENDENCIES = ["wifi"]
AUTO_LOAD = ["json", "socket"]


def _require_esp32(config):
    if not getattr(CORE, "is_esp32", False):
        raise cv.Invalid("The 'tstat' component requires an ESP32 target")
    return config


CONF_MQTT_SERVER_MAX_CLIENTS = "mqtt_server_max_clients"
# ESP-IDF handles 64 file descriptors in all: with 32 clients the sockets of the
# firmware are 58 (MqttBroker::MAX_CLIENTS_LIMIT)
MQTT_SERVER_MAX_CLIENTS = 32

# esp-mqtt for ESP-IDF 6: the same version used by ESPHome's mqtt component
MQTT_COMPONENT = "espressif/mqtt"
MQTT_COMPONENT_VERSION = "1.0.0"


def _consume_sockets(config):
    """Reserve the sockets used by the MQTT client (1), by the Ecowitt HTTP
    receiver (listener + control + 2 connections) and by the built-in MQTT
    server (listener + max clients + 1 refused connection), so that ESPHome
    sizes CONFIG_LWIP_MAX_SOCKETS accordingly (Socket Consumption API)."""
    clients = config.get(CONF_MQTT_SERVER_MAX_CLIENTS, MQTT_SERVER_MAX_CLIENTS)
    try:
        from esphome.components import socket

        socket.consume_sockets(1, "tstat_mqtt")(config)
        socket.consume_sockets(4, "tstat_http")(config)
        try:
            socket.consume_sockets(clients + 1, "tstat_mqtt_server")(config)
            socket.consume_sockets(1, "tstat_mqtt_server", socket.SocketType.TCP_LISTEN)(config)
        except (AttributeError, TypeError):  # releases without socket types
            socket.consume_sockets(clients + 2, "tstat_mqtt_server")(config)
    except Exception as err:  # pylint: disable=broad-except
        _LOGGER.debug("socket.consume_sockets not available: %s", err)
    return config


CONFIG_SCHEMA = cv.All(
    cv.Schema({cv.Optional(CONF_MQTT_SERVER_MAX_CLIENTS, default=MQTT_SERVER_MAX_CLIENTS): cv.int_range(min=1, max=MQTT_SERVER_MAX_CLIENTS)}),
    _require_esp32,
    _consume_sockets,
)

_HEADERS = (
    "tstat_core.h",
    "tstat_mqtt_ca.h",
    "tstat_mqtt.h",
    "tstat_http.h",
    "tstat_clock.h",
    "tstat_broker.h",
    "tstat_zones.h",
    "tstat_login.h",
    "tstat_webgate.h",
    "tstat_net.h",
    "tstat_secrets.h",
    "tstat_model.h",
)


def _ensure_idf_component(name: str) -> None:
    """Recent ESPHome releases may strip unused ESP-IDF components from the
    build to speed it up.  Re-enable ``name`` with whatever API is available."""
    try:
        from esphome.components import esp32
    except ImportError:  # pragma: no cover
        return

    for fn_name in (
        "include_builtin_idf_component",
        "include_idf_component",
        "require_idf_component",
    ):
        fn = getattr(esp32, fn_name, None)
        if callable(fn):
            try:
                fn(name)
                return
            except Exception as err:  # pylint: disable=broad-except
                _LOGGER.debug("%s(%s) failed: %s", fn_name, name, err)

    # Fallback: remove it from any exclusion list we can find.
    for attr in dir(esp32):
        if "EXCLUDE" not in attr.upper():
            continue
        val = getattr(esp32, attr, None)
        try:
            if isinstance(val, set) and name in val:
                val.discard(name)
            elif isinstance(val, list) and name in val:
                val.remove(name)
            elif isinstance(val, (tuple, frozenset)) and name in val:
                setattr(esp32, attr, type(val)(v for v in val if v != name))
        except Exception:  # pylint: disable=broad-except
            pass

    data = CORE.data.get("esp32")
    if isinstance(data, dict):
        for key, val in data.items():
            if "exclu" not in str(key).lower():
                continue
            if isinstance(val, set):
                val.discard(name)
            elif isinstance(val, list) and name in val:
                val.remove(name)


def _enable_mqtt_client() -> None:
    """Add the esp-mqtt client to the build.  ESP-IDF 6 no longer contains it:
    it is the managed component ``espressif/mqtt``, as in ESPHome's own mqtt
    component.  Being external, it does not pull in the TLS stack by itself."""
    from esphome.components import esp32

    idf_version = getattr(esp32, "idf_version", None)
    if idf_version is None or idf_version() < cv.Version(6, 0, 0):
        _ensure_idf_component("mqtt")
        return
    esp32.add_idf_component(name=MQTT_COMPONENT, ref=MQTT_COMPONENT_VERSION)
    request_tls = getattr(esp32, "request_tls", None)
    if callable(request_tls):
        request_tls()
    else:
        _ensure_idf_component("esp-tls")


def _sdkconfig(name: str, value) -> None:
    try:
        from esphome.components.esp32 import add_idf_sdkconfig_option
    except ImportError:  # pragma: no cover
        return
    try:
        add_idf_sdkconfig_option(name, value)
    except Exception as err:  # pylint: disable=broad-except
        _LOGGER.warning("Could not set %s: %s", name, err)


async def to_code(config):
    cg.add_define("USE_TSTAT")
    cg.add_define("TSTAT_BROKER_MAX_CLIENTS", config[CONF_MQTT_SERVER_MAX_CLIENTS])
    # make the headers visible to the YAML lambdas (main.cpp) whatever the
    # ESPHome version does with component headers; #pragma once avoids doubles
    for header in _HEADERS:
        cg.add_global(cg.RawStatement(f'#include "esphome/components/tstat/{header}"'))
    _enable_mqtt_client()
    _ensure_idf_component("esp_http_server")
    _sdkconfig("CONFIG_MBEDTLS_CERTIFICATE_BUNDLE", True)
    _sdkconfig("CONFIG_ESP_TLS_INSECURE", True)
    _sdkconfig("CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY", True)
    # TCP connections: web UI, API, OTA, MQTT client, Ecowitt receiver, up to
    # 32 MQTT server clients and the loopback link (two ends) of the local
    # client. lwIP allocates them from the heap only when used.
    _sdkconfig("CONFIG_LWIP_MAX_ACTIVE_TCP", 56)
    _sdkconfig("CONFIG_LWIP_SO_LINGER", True)  # the MQTT server frees at once the memory of a client that does not read
    _sdkconfig("CONFIG_LWIP_NETIF_LOOPBACK", True)  # 127.0.0.1 (ESP-IDF default)
