"""OpenTherm boiler simulator (bench tool, see opentherm-boiler-sim.yaml).

Answers the OpenTherm requests of a thermostat connected GPIO to GPIO, without
adapters, and simulates a modulating boiler. The protocol and the boiler model
are in otsim_core.h (tested on the PC by tests/otsim_test.cpp).
"""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import pins
from esphome.const import CONF_ID

CODEOWNERS = []

CONF_IN_PIN = "in_pin"
CONF_OUT_PIN = "out_pin"

otsim_ns = cg.esphome_ns.namespace("otsim")
OtSimComponent = otsim_ns.class_("OtSimComponent", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(OtSimComponent),
        cv.Required(CONF_IN_PIN): pins.internal_gpio_input_pin_schema,
        cv.Required(CONF_OUT_PIN): pins.internal_gpio_output_pin_schema,
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    # make the headers visible to the YAML lambdas (main.cpp)
    cg.add_global(cg.RawStatement('#include "esphome/components/otsim/otsim.h"'))
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_in_pin(await cg.gpio_pin_expression(config[CONF_IN_PIN])))
    cg.add(var.set_out_pin(await cg.gpio_pin_expression(config[CONF_OUT_PIN])))
