"""CoperniTherm: Shelly BLU TRV radiator valves over Bluetooth, without a gateway (valves.yaml)."""

import esphome.codegen as cg
from esphome.components import esp32_ble, esp32_ble_client, esp32_ble_tracker, switch, text_sensor
from esphome.components.esp32_ble import BTLoggers
import esphome.config_validation as cv
from esphome.const import CONF_ID

AUTO_LOAD = ["esp32_ble_client"]
DEPENDENCIES = ["esp32_ble_tracker"]

CONF_CLIENT_ID = "client_id"
CONF_OUTPUT_ID = "output_id"
CONF_STATE_ID = "state_id"

blutrv_ns = cg.global_ns.namespace("blutrv")
Hub = blutrv_ns.class_("Hub", cg.Component)
Client = blutrv_ns.class_("Client", esp32_ble_client.BLEClientBase)

CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(Hub),
            cv.GenerateID(CONF_CLIENT_ID): cv.declare_id(Client),
            cv.Required(CONF_OUTPUT_ID): cv.use_id(switch.Switch),
            cv.Required(CONF_STATE_ID): cv.use_id(text_sensor.TextSensor),
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(esp32_ble_tracker.ESP_BLE_DEVICE_SCHEMA),
    esp32_ble.consume_connection_slots(1, "blutrv"),
)


async def to_code(config):
    esp32_ble.register_bt_logger(BTLoggers.GATT, BTLoggers.SMP)
    cg.add_define("USE_ESP32_BLE_UUID")
    cg.add_define("USE_BLUTRV")
    client = cg.new_Pvariable(config[CONF_CLIENT_ID])
    await cg.register_component(client, config)
    await esp32_ble_tracker.register_client(client, config)
    hub = cg.new_Pvariable(config[CONF_ID], client)
    await cg.register_component(hub, {})
    cg.add(hub.set_output_switch(await cg.get_variable(config[CONF_OUTPUT_ID])))
    cg.add(hub.set_state_sensor(await cg.get_variable(config[CONF_STATE_ID])))
