#pragma once
// Host test stub: just enough of ESPHome's climate_ir to compile the component with a plain g++.
// It does not replace the real build of test_device.yaml, which checks against the actual API.
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <set>
#include <vector>

namespace esphome {

template<typename T> using optional = std::optional<T>;

namespace climate {

enum ClimateMode : uint8_t {
  CLIMATE_MODE_OFF,
  CLIMATE_MODE_HEAT_COOL,
  CLIMATE_MODE_COOL,
  CLIMATE_MODE_HEAT,
  CLIMATE_MODE_FAN_ONLY,
  CLIMATE_MODE_DRY,
  CLIMATE_MODE_AUTO,
};
enum ClimateFanMode : uint8_t { CLIMATE_FAN_AUTO, CLIMATE_FAN_LOW, CLIMATE_FAN_MEDIUM, CLIMATE_FAN_HIGH };
enum ClimateSwingMode : uint8_t { CLIMATE_SWING_OFF, CLIMATE_SWING_VERTICAL };
enum ClimatePreset : uint8_t { CLIMATE_PRESET_NONE, CLIMATE_PRESET_SLEEP };

using ClimateModeMask = std::set<ClimateMode>;

struct ClimateTraits {
  ClimateModeMask modes;
  bool supports_mode(ClimateMode mode) const { return this->modes.count(mode) != 0; }
  void set_supported_modes(const ClimateModeMask &supported) { this->modes = supported; }
};

}  // namespace climate

namespace remote_base {

// Marks are positive, spaces negative, both in microseconds
struct RemoteTransmitData {
  std::vector<int32_t> timings;
  void set_carrier_frequency(uint32_t) {}
  void reserve(size_t size) { this->timings.reserve(size); }
  void item(uint32_t mark, uint32_t space) {
    this->timings.push_back(static_cast<int32_t>(mark));
    this->timings.push_back(-static_cast<int32_t>(space));
  }
};

struct RemoteReceiveData {
  std::vector<int32_t> timings;
  size_t index{0};

  bool is_valid(size_t offset) const { return this->index + offset < this->timings.size(); }
  int32_t peek(size_t offset) const { return this->timings[this->index + offset]; }
  bool expect_mark(uint32_t mark) {
    if (!this->is_valid(0) || !matches_(this->peek(0), mark))
      return false;
    this->index++;
    return true;
  }
  bool expect_item(uint32_t mark, uint32_t space) {
    if (!this->is_valid(1) || !matches_(this->peek(0), mark) || !matches_(-this->peek(1), space))
      return false;
    this->index += 2;
    return true;
  }

 protected:
  // 25 % is the default tolerance of remote_receiver
  static bool matches_(int32_t value, uint32_t expected) {
    return value >= expected * 0.75f && value <= expected * 1.25f;
  }
};

struct RemoteTransmitterBase {
  struct TransmitCall {
    RemoteTransmitterBase *parent;
    RemoteTransmitData *get_data() { return &this->parent->data; }
    void perform() {}
  };
  RemoteTransmitData data;
  TransmitCall transmit() {
    this->data.timings.clear();
    return TransmitCall{this};
  }
};

}  // namespace remote_base

namespace climate_ir {

class ClimateIR {
 public:
  ClimateIR(float, float, float, bool, bool, std::initializer_list<climate::ClimateFanMode>,
            std::initializer_list<climate::ClimateSwingMode>, std::initializer_list<climate::ClimatePreset>) {}
  virtual ~ClimateIR() = default;

  void set_supports_heat(bool supported) { this->supports_heat = supported; }
  void publish_state() { this->publish_count++; }

  climate::ClimateMode mode{climate::CLIMATE_MODE_OFF};
  float target_temperature{24.0f};
  optional<climate::ClimateFanMode> fan_mode{climate::CLIMATE_FAN_AUTO};
  climate::ClimateSwingMode swing_mode{climate::CLIMATE_SWING_OFF};
  optional<climate::ClimatePreset> preset{climate::CLIMATE_PRESET_NONE};

  bool supports_heat{true};
  int publish_count{0};
  remote_base::RemoteTransmitterBase transmitter;

 protected:
  virtual climate::ClimateTraits traits() {
    climate::ClimateTraits traits;
    traits.modes = {climate::CLIMATE_MODE_OFF, climate::CLIMATE_MODE_HEAT_COOL, climate::CLIMATE_MODE_COOL,
                    climate::CLIMATE_MODE_DRY, climate::CLIMATE_MODE_FAN_ONLY};
    if (this->supports_heat)
      traits.modes.insert(climate::CLIMATE_MODE_HEAT);
    return traits;
  }
  virtual void transmit_state() = 0;
  virtual bool on_receive(remote_base::RemoteReceiveData data) = 0;

  remote_base::RemoteTransmitterBase *transmitter_{&this->transmitter};
};

}  // namespace climate_ir
}  // namespace esphome
