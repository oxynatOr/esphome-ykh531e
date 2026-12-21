#include "ykh531e.h"
#include "esphome/core/log.h"
#include <algorithm>
#include <cmath>

namespace esphome
{
  namespace ykh531e
  {

    static const char *const TAG = "ykh531e.climate";

    namespace
    {

    // The encoders expect a temperature that transmit_state() has already limited to the valid range
    uint8_t encode_temperature_celsius(float temperature) { return (uint8_t)roundf(temperature - 8); }

    float decode_temperature_celsius(uint8_t encoded_temperature) { return encoded_temperature + 8.0f; }

    constexpr float fahrenheit_to_celsius(int temp_f) { return (temp_f - 32) * 5.0f / 9.0f; }

    uint8_t encode_temperature_fahrenheit(float temperature_c)
    {
      // Convert Celsius to Fahrenheit and apply offset for protocol
      float temp_f = temperature_c * 9.0f / 5.0f + 32.0f;
      return (uint8_t)roundf(temp_f) + 8; // Apply +8 offset for protocol encoding
    }

    } // namespace

    void YKH531EClimate::transmit_state()
    {
      // Protocol constraints:
      // - Auto mode: fan speed should be auto
      // - Dry mode: fan speed should be low
      // - Fan mode: fan speed cannot be auto, temperature field is 0
      //
      // Bytes not set below stay 0.
      uint8_t ir_message[13] = {0};

      // byte 0: preamble
      ir_message[0] = YKH531E_PREAMBLE;

      // byte1: temperature and vertical swing
      // Note: Only vertical swing is supported by hardware
      switch (this->swing_mode)
      {
      case climate::CLIMATE_SWING_VERTICAL:
        ir_message[1] |= YKH531E_SWING_ON;
        break;
      case climate::CLIMATE_SWING_OFF:
      default:
        ir_message[1] |= YKH531E_SWING_OFF;
        break;
      }

      // byte2: 5 unknown bits and horizontal swing. 0 would mean "on", so always send "off" like the remote
      ir_message[2] = static_cast<uint8_t>(YKH531E_SWING_HORIZONTAL_OFF << 5);

      // Limit the target itself, so that the published state matches what is sent. The Fahrenheit range
      // (60-90°F) is slightly wider than 16-32°C.
      this->target_temperature =
          this->transmit_fahrenheit_
              ? std::clamp(this->target_temperature, fahrenheit_to_celsius(YKH531E_TEMP_MIN_F),
                           fahrenheit_to_celsius(YKH531E_TEMP_MAX_F))
              : std::clamp(this->target_temperature, YKH531E_TEMP_MIN, YKH531E_TEMP_MAX);

      // Set temperature based on mode
      // Fan-only mode has the temperature field set to 0; all other modes send the target
      if (this->mode != climate::CLIMATE_MODE_FAN_ONLY)
      {
        if (this->transmit_fahrenheit_)
        {
          ESP_LOGV(TAG, "Transmitting in Fahrenheit mode");
          // Fahrenheit mode - only use Fahrenheit field, leave Celsius field empty

          // Set Fahrenheit temperature (bits 81-87 = byte 10, bits 1-7)
          uint8_t temp_f_encoded = encode_temperature_fahrenheit(this->target_temperature);
          ESP_LOGV(TAG, "Target %.1f°C encoded as %d", this->target_temperature, temp_f_encoded);
          ir_message[10] |= (temp_f_encoded << 1) & 0b11111110;
        }
        else
        {
          ESP_LOGV(TAG, "Transmitting in Celsius mode");
          // Celsius mode - use Celsius field only
          ir_message[1] |= static_cast<uint8_t>(encode_temperature_celsius(this->target_temperature) << 3);
        }
      }
      else
      {
        ESP_LOGV(TAG, "Fan-only mode doesn't use temperature - skipping temperature encoding");
      }

      // byte4: 5 unknown bits and fan speed
      // Enforce the protocol constraints and keep the published state consistent
      if (this->mode == climate::CLIMATE_MODE_AUTO)
      {
        this->fan_mode = climate::CLIMATE_FAN_AUTO;
      }
      else if (this->mode == climate::CLIMATE_MODE_DRY)
      {
        this->fan_mode = climate::CLIMATE_FAN_LOW;
      }
      else if (this->mode == climate::CLIMATE_MODE_FAN_ONLY && this->fan_mode.value_or(climate::CLIMATE_FAN_AUTO) == climate::CLIMATE_FAN_AUTO)
      {
        this->fan_mode = climate::CLIMATE_FAN_LOW;
      }

      switch (this->fan_mode.value_or(climate::CLIMATE_FAN_AUTO))
      {
      case climate::CLIMATE_FAN_LOW:
        ir_message[4] |= YKH531E_FAN_SPEED_LOW << 5;
        break;
      case climate::CLIMATE_FAN_MEDIUM:
        ir_message[4] |= YKH531E_FAN_SPEED_MID << 5;
        break;
      case climate::CLIMATE_FAN_HIGH:
        ir_message[4] |= YKH531E_FAN_SPEED_HIGH << 5;
        break;
      case climate::CLIMATE_FAN_AUTO:
        ir_message[4] |= YKH531E_FAN_SPEED_AUTO << 5;
        break;
      default:
        break;
      }

      // byte6: 2 unknown bits, sleep, 2 unknown bits and mode
      ir_message[6] = this->preset == climate::CLIMATE_PRESET_SLEEP ? 1 << 2 : 0;

      // Set Fahrenheit flag (bit 49 = byte 6, bit 1)
      if (this->transmit_fahrenheit_)
      {
        ir_message[6] |= 0b00000010;
      }

      switch (this->mode)
      {
      case climate::CLIMATE_MODE_AUTO:
        ir_message[6] |= YKH531E_MODE_AUTO << 5;
        break;
      case climate::CLIMATE_MODE_COOL:
        ir_message[6] |= YKH531E_MODE_COOL << 5;
        break;
      case climate::CLIMATE_MODE_DRY:
        ir_message[6] |= YKH531E_MODE_DRY << 5;
        break;
      case climate::CLIMATE_MODE_HEAT:
        ESP_LOGD(TAG, "Heat mode is experimental and may not work on all units, log an issue to confirm support");
        ir_message[6] |= YKH531E_MODE_HEAT << 5;
        break;
      case climate::CLIMATE_MODE_FAN_ONLY:
        ir_message[6] |= YKH531E_MODE_FAN << 5;
        break;
      default:
        // CLIMATE_MODE_OFF: mode bits stay 0 (auto), the power bit below turns the unit off
        break;
      }

      // byte9: 5 unknown bits, power and 2 unknown bits
      ir_message[9] = this->mode == climate::CLIMATE_MODE_OFF ? 0 : 1 << 5;

      // byte12: checksum
      uint8_t checksum = 0;
      for (int i = 0; i < 12; i++)
      {
        checksum += ir_message[i];
      }
      ir_message[12] = checksum;
      ESP_LOGD(TAG, "Transmitting: %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X",
               ir_message[0], ir_message[1], ir_message[2], ir_message[3], ir_message[4],
               ir_message[5], ir_message[6], ir_message[7], ir_message[8], ir_message[9],
               ir_message[10], ir_message[11], ir_message[12]);
      auto transmit = this->transmitter_->transmit();
      auto *data = transmit.get_data();

      data->set_carrier_frequency(YKH531E_IR_FREQUENCY);
      // header, 13 * 8 bits and footer, each a mark and a space
      data->reserve(2 + 13 * 8 * 2 + 2);

      // header
      data->item(YKH531E_HEADER_MARK, YKH531E_HEADER_SPACE);
      // data
      for (uint8_t i : ir_message)
      {
        for (uint8_t j = 0; j < 8; j++)
        {
          bool bit = i & (1 << j);
          data->item(YKH531E_BIT_MARK, bit ? YKH531E_ONE_SPACE : YKH531E_ZERO_SPACE);
        }
      }

      // footer
      data->item(YKH531E_BIT_MARK, 0);

      transmit.perform();
    }

    bool YKH531EClimate::on_receive(remote_base::RemoteReceiveData data)
    {
      // validate header
      if (!data.expect_item(YKH531E_HEADER_MARK, YKH531E_HEADER_SPACE))
      {
        // Check if signal might be inverted (peek() does not check the length itself)
        if (data.is_valid(1) && data.peek(0) < 0 && data.peek(1) > 0)
        {
          ESP_LOGW(TAG, "Header fail - received inverted signal. "
                        "Try adding 'inverted: true' to your remote_receiver pin configuration.");
        }

        ESP_LOGV(TAG, "Header fail");
        return false;
      }
      ESP_LOGV(TAG, "Header received");

      uint8_t ir_message[13] = {0};
      for (int i = 0; i < 13; i++)
      {
        // read all bits
        for (int j = 0; j < 8; j++)
        {
          if (data.expect_item(YKH531E_BIT_MARK, YKH531E_ONE_SPACE))
          {
            ir_message[i] |= 1 << j;
          }
          else if (!data.expect_item(YKH531E_BIT_MARK, YKH531E_ZERO_SPACE))
          {
            ESP_LOGV(TAG, "Byte %d bit %d fail", i, j);
            return false;
          }
        }
        ESP_LOGVV(TAG, "Byte %d %02X", i, ir_message[i]);
      }

      // validate footer
      if (!data.expect_mark(YKH531E_BIT_MARK))
      {
        ESP_LOGV(TAG, "Footer fail");
        return false;
      }

      // validate checksum
      uint8_t checksum = 0;
      for (int i = 0; i < 12; i++)
      {
        checksum += ir_message[i];
      }
      if (ir_message[12] != checksum)
      {
        ESP_LOGV(TAG, "Checksum fail");
        return false;
      }

      // validate preamble
      if (ir_message[0] != YKH531E_PREAMBLE)
      {
        ESP_LOGV(TAG, "Preamble fail");
        return false;
      }

      bool power = (ir_message[9] & 0b00100000) >> 5;
      if (!power)
      {
        this->mode = climate::CLIMATE_MODE_OFF;
      }
      else
      {
        // Decode the mode first and reject unknown codes before any state is touched
        climate::ClimateMode new_mode;
        uint8_t mode_code = (ir_message[6] & 0b11100000) >> 5;
        switch (mode_code)
        {
        case YKH531E_MODE_AUTO:
          new_mode = climate::CLIMATE_MODE_AUTO;
          break;
        case YKH531E_MODE_COOL:
          new_mode = climate::CLIMATE_MODE_COOL;
          break;
        case YKH531E_MODE_DRY:
          new_mode = climate::CLIMATE_MODE_DRY;
          break;
        case YKH531E_MODE_HEAT:
          new_mode = climate::CLIMATE_MODE_HEAT;
          break;
        case YKH531E_MODE_FAN:
          new_mode = climate::CLIMATE_MODE_FAN_ONLY;
          break;
        default:
          ESP_LOGV(TAG, "Unknown mode code %d", mode_code);
          return false;
        }
        // Do not publish a mode the entity does not offer (supports_cool / supports_heat)
        if (!this->traits().supports_mode(new_mode))
        {
          ESP_LOGW(TAG, "Remote frame ignored, the shown state may be outdated: set '%s: true' to follow this mode",
                   new_mode == climate::CLIMATE_MODE_HEAT ? "supports_heat" : "supports_cool");
          return false;
        }
        this->mode = new_mode;

        uint8_t vertical_swing = ir_message[1] & 0b00000111;

        if (vertical_swing == YKH531E_SWING_ON)
        {
          this->swing_mode = climate::CLIMATE_SWING_VERTICAL;
        }
        else
        {
          this->swing_mode = climate::CLIMATE_SWING_OFF;
        }

        uint8_t fan_speed = (ir_message[4] & 0b11100000) >> 5;
        switch (fan_speed)
        {
        case YKH531E_FAN_SPEED_LOW:
          this->fan_mode = climate::CLIMATE_FAN_LOW;
          break;
        case YKH531E_FAN_SPEED_MID:
          this->fan_mode = climate::CLIMATE_FAN_MEDIUM;
          break;
        case YKH531E_FAN_SPEED_HIGH:
          this->fan_mode = climate::CLIMATE_FAN_HIGH;
          break;
        case YKH531E_FAN_SPEED_AUTO:
          this->fan_mode = climate::CLIMATE_FAN_AUTO;
          break;
        default:
          ESP_LOGV(TAG, "Unknown fan code %d - keeping current fan mode", fan_speed);
          break;
        }

        this->preset = ir_message[6] & 0b00000100 ? climate::CLIMATE_PRESET_SLEEP : climate::CLIMATE_PRESET_NONE;

        // Fan-only mode has the temperature field set to 0, all other modes carry a target
        if (new_mode != climate::CLIMATE_MODE_FAN_ONLY)
        {
          // Check if temperature is in Fahrenheit (bit 49 = byte 6, bit 1)
          bool fahrenheit = (ir_message[6] & 0b00000010) >> 1;
          bool temp_valid;
          float temp_c;

          if (fahrenheit)
          {
            // Fahrenheit temperature is in bits 81-87 (byte 10, bits 1-7)
            uint8_t raw_f = (ir_message[10] & 0b11111110) >> 1;
            // The protocol value is the Fahrenheit temperature + 8, subtract it again
            int temp_f = raw_f - 8;
            temp_valid = temp_f >= YKH531E_TEMP_MIN_F && temp_f <= YKH531E_TEMP_MAX_F;
            // Do not round: whole degrees Celsius would turn 74°F into 73°F on the next transmit
            temp_c = fahrenheit_to_celsius(temp_f);
            ESP_LOGV(TAG, "Temperature: %d°F = %.1f°C", temp_f, temp_c);
          }
          else
          {
            // Celsius temperature is in bits 11-15 (byte 1, bits 3-7)
            temp_c = decode_temperature_celsius((ir_message[1] & 0b11111000) >> 3);
            temp_valid = temp_c >= YKH531E_TEMP_MIN && temp_c <= YKH531E_TEMP_MAX;
            ESP_LOGV(TAG, "Temperature: %.0f°C", temp_c);
          }

          if (temp_valid)
          {
            this->target_temperature = temp_c;
          }
          else
          {
            ESP_LOGV(TAG, "Temperature out of range - keeping current setting");
          }
        }
        else
        {
          ESP_LOGV(TAG, "Fan-only mode doesn't use temperature - preserving current setting");
        }
      }

      this->publish_state();
      return true;
    }

    climate::ClimateTraits YKH531EClimate::traits()
    {
      // The base class already handles cool/heat/dry/fan_only, sensors, ranges, fan, swing and presets.
      // Only the mode set needs adjusting: this unit has AUTO instead of HEAT_COOL.
      auto traits = climate_ir::ClimateIR::traits();

      climate::ClimateModeMask modes;
      for (auto candidate : {climate::CLIMATE_MODE_OFF, climate::CLIMATE_MODE_COOL, climate::CLIMATE_MODE_HEAT,
                        climate::CLIMATE_MODE_DRY, climate::CLIMATE_MODE_FAN_ONLY})
      {
        if (traits.supports_mode(candidate))
          modes.insert(candidate);
      }
      modes.insert(climate::CLIMATE_MODE_AUTO);
      traits.set_supported_modes(modes);

      return traits;
    }

  } // namespace ykh531e
} // namespace esphome
