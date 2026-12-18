"""I2C-buss som går till det simulerade kortet i kor.py i stället för till riktiga kretsar."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import i2c
from esphome.const import CONF_ID

DEPENDENCIES = ["i2c", "api"]

SimBuss = cg.esphome_ns.namespace("simbuss").class_("SimBuss", i2c.I2CBus, cg.Component)

CONFIG_SCHEMA = cv.Schema({cv.GenerateID(): cv.declare_id(SimBuss)}).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    await cg.register_component(cg.new_Pvariable(config[CONF_ID]), config)
