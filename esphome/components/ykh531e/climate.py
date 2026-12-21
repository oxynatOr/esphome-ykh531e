import esphome.codegen as cg
from esphome.components import climate_ir
import esphome.config_validation as cv
from esphome.const import CONF_SUPPORTS_HEAT, CONF_USE_FAHRENHEIT

CONF_SUPPORTS_HEAT_COOL = "supports_heat_cool"

AUTO_LOAD = ["climate_ir"]
CODEOWNERS = ["@smazurov"]

ykh531e_ns = cg.esphome_ns.namespace("ykh531e")
YKH531EClimate = ykh531e_ns.class_("YKH531EClimate", climate_ir.ClimateIR)

CONFIG_SCHEMA = cv.All(
    # First, so that an old ESPHome reports its version and not a follow-up error
    cv.require_esphome_version(2026, 12, 0),
    climate_ir.climate_ir_with_receiver_schema(YKH531EClimate).extend(
        {
            # Experimental and missing on cooling-only units, so opt-in (climate_ir defaults to true)
            cv.Optional(CONF_SUPPORTS_HEAT, default=False): cv.boolean,
            # climate_ir accepts this option, but traits() never offers the mode
            cv.Optional(CONF_SUPPORTS_HEAT_COOL): cv.invalid(
                "This unit has no heat_cool mode, its own automatic mode is always offered as 'auto'"
            ),
            cv.Optional(CONF_USE_FAHRENHEIT, default=False): cv.boolean,
        }
    ),
)

async def to_code(config):
    var = await climate_ir.new_climate_ir(config)
    cg.add(var.set_fahrenheit(config[CONF_USE_FAHRENHEIT]))
