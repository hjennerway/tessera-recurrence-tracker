"""ESPHome component registration for the Recurrence Tracker tile."""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import smart_display
from esphome.const import CONF_ID

DEPENDENCIES = ["smart_display"]

recurrence_tracker_ns = cg.esphome_ns.namespace("recurrence_tracker")
RecurrenceTracker = recurrence_tracker_ns.class_("RecurrenceTracker", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {cv.GenerateID(): cv.declare_id(RecurrenceTracker)}
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await smart_display.register_plugin(var, __file__)
