// Host test for the IR encoder and decoder. Run it with tests/run.sh (see README, Development).
#include "ykh531e.h"

#include <array>
#include <cmath>
#include <cstdio>

using namespace esphome;
using namespace esphome::climate;

using Frame = std::array<uint8_t, 13>;

static int failures = 0;

#define CHECK(condition, ...) \
  do { \
    if (!(condition)) { \
      failures++; \
      printf("FAIL %s:%d %s: ", __FILE__, __LINE__, #condition); \
      printf(__VA_ARGS__); \
      printf("\n"); \
    } \
  } while (0)

class TestClimate : public ykh531e::YKH531EClimate {
 public:
  Frame send() {
    this->transmit_state();
    const auto &timings = this->transmitter.data.timings;
    CHECK(timings.size() == 212, "frame has %zu timings", timings.size());
    Frame frame{};
    for (size_t bit = 0; bit < 104; bit++) {
      if (-timings[2 + 2 * bit + 1] > 1000)
        frame[bit / 8] |= 1 << (bit % 8);
    }
    return frame;
  }

  // Timings as captured from the original remote in the reference article
  bool receive(const Frame &frame) {
    remote_base::RemoteReceiveData data;
    data.timings = {8973, -4505};
    for (size_t bit = 0; bit < 104; bit++) {
      data.timings.push_back(561);
      data.timings.push_back((frame[bit / 8] >> (bit % 8)) & 1 ? -1685 : -561);
    }
    data.timings.push_back(561);
    return this->on_receive(data);
  }
};

static Frame with_checksum(Frame frame) {
  frame[12] = 0;
  for (size_t i = 0; i < 12; i++)
    frame[12] += frame[i];
  return frame;
}

static Frame fahrenheit_frame(int temp_f) {
  return with_checksum({0xC3, 0x07, 0xE0, 0, 0xA0, 0, 0x22, 0, 0, 0x20, static_cast<uint8_t>((temp_f + 8) << 1), 0, 0});
}

// Cool, 20 °C, fan high, swing off: the example of the reference article, which has the on/off button code (5)
// in byte 11. The component always sends button code 0.
static void test_reference_frame() {
  const Frame reference{0xC3, 0x67, 0xE0, 0, 0x20, 0, 0x20, 0, 0, 0x20, 0, 0x05, 0x6F};

  TestClimate rx;
  CHECK(rx.receive(reference), "reference frame rejected");
  CHECK(rx.mode == CLIMATE_MODE_COOL, "mode %d", rx.mode);
  CHECK(rx.target_temperature == 20.0f, "target %.2f", rx.target_temperature);
  CHECK(rx.fan_mode == CLIMATE_FAN_HIGH, "fan");
  CHECK(rx.swing_mode == CLIMATE_SWING_OFF, "swing");

  Frame expected = reference;
  expected[11] = 0;
  expected = with_checksum(expected);
  const Frame sent = rx.send();
  for (size_t i = 0; i < sent.size(); i++)
    CHECK(sent[i] == expected[i], "byte %zu is %02X, expected %02X", i, sent[i], expected[i]);
}

static void test_horizontal_swing_is_off() {
  for (auto swing : {CLIMATE_SWING_OFF, CLIMATE_SWING_VERTICAL}) {
    TestClimate tx;
    tx.swing_mode = swing;
    for (auto mode : {CLIMATE_MODE_OFF, CLIMATE_MODE_COOL}) {
      tx.mode = mode;
      const Frame frame = tx.send();
      CHECK(frame[2] == 0xE0, "byte 2 is %02X", frame[2]);
    }
  }
}

static void test_round_trip() {
  for (bool fahrenheit : {false, true})
    for (auto mode : {CLIMATE_MODE_COOL, CLIMATE_MODE_HEAT, CLIMATE_MODE_AUTO, CLIMATE_MODE_DRY, CLIMATE_MODE_FAN_ONLY})
      for (int temp = 16; temp <= 32; temp++)
        for (auto fan : {CLIMATE_FAN_AUTO, CLIMATE_FAN_LOW, CLIMATE_FAN_MEDIUM, CLIMATE_FAN_HIGH})
          for (auto swing : {CLIMATE_SWING_OFF, CLIMATE_SWING_VERTICAL})
            for (auto preset : {CLIMATE_PRESET_NONE, CLIMATE_PRESET_SLEEP}) {
              TestClimate tx;
              tx.set_fahrenheit(fahrenheit);
              tx.mode = mode;
              tx.target_temperature = temp;
              tx.fan_mode = fan;
              tx.swing_mode = swing;
              tx.preset = preset;
              const Frame frame = tx.send();

              TestClimate rx;
              CHECK(rx.receive(frame), "mode %d temp %d rejected", mode, temp);
              CHECK(rx.mode == mode, "mode %d became %d", mode, rx.mode);
              CHECK(rx.fan_mode == tx.fan_mode, "fan, mode %d", mode);
              CHECK(rx.swing_mode == swing, "swing, mode %d", mode);
              CHECK(rx.preset == preset, "preset, mode %d", mode);
              // Fan-only does not carry a temperature; Fahrenheit is only exact to one degree F
              if (mode != CLIMATE_MODE_FAN_ONLY) {
                const float tolerance = fahrenheit ? 0.3f : 0.0f;
                CHECK(std::fabs(rx.target_temperature - temp) <= tolerance, "%d became %.2f", temp, rx.target_temperature);
              }
            }
}

// What the remote sets must survive being sent again, for example when only the fan is changed later
static void test_fahrenheit_is_kept() {
  for (int temp_f = 60; temp_f <= 90; temp_f++) {
    TestClimate climate;
    climate.set_fahrenheit(true);
    CHECK(climate.receive(fahrenheit_frame(temp_f)), "%d F rejected", temp_f);
    const int sent_f = (climate.send()[10] >> 1) - 8;
    CHECK(sent_f == temp_f, "%d F was sent again as %d F", temp_f, sent_f);
  }
}

static void test_fahrenheit_out_of_range_is_ignored() {
  for (int temp_f : {-8, 0, 59, 91, 119}) {
    TestClimate climate;
    climate.target_temperature = 21.0f;
    CHECK(climate.receive(fahrenheit_frame(temp_f)), "%d F: frame rejected", temp_f);
    CHECK(climate.target_temperature == 21.0f, "%d F changed the target to %.2f", temp_f, climate.target_temperature);
  }
}

// The entity must show what was sent
static void test_target_is_limited() {
  for (auto mode : {CLIMATE_MODE_COOL, CLIMATE_MODE_FAN_ONLY})
    for (bool fahrenheit : {false, true})
      for (float target : {-10.0f, 5.0f, 40.0f, 200.0f}) {
        TestClimate climate;
        climate.set_fahrenheit(fahrenheit);
        climate.mode = mode;
        climate.target_temperature = target;
        const Frame frame = climate.send();
        const bool low = target < 16.0f;
        const float expected = fahrenheit ? ((low ? 60 : 90) - 32) * 5.0f / 9.0f : (low ? 16.0f : 32.0f);
        CHECK(std::fabs(climate.target_temperature - expected) < 0.01f, "%.0f became %.2f", target,
              climate.target_temperature);
        if (mode == CLIMATE_MODE_FAN_ONLY)
          continue;
        const int sent = fahrenheit ? (frame[10] >> 1) - 8 : (frame[1] >> 3) + 8;
        const int expected_sent = fahrenheit ? (low ? 60 : 90) : (low ? 16 : 32);
        CHECK(sent == expected_sent, "%.0f was sent as %d", target, sent);
      }
}

static void test_invalid_frames_change_nothing() {
  const Frame good = with_checksum({0xC3, 0x67, 0xE0, 0, 0x20, 0, 0x20, 0, 0, 0x20, 0, 0, 0});
  Frame bad_checksum = good;
  bad_checksum[12]++;
  Frame bad_preamble = good;
  bad_preamble[0] = 0xC2;
  Frame bad_mode = good;
  bad_mode[6] = 0b111 << 5;
  Frame heat = good;
  heat[6] = 0b100 << 5;

  for (const Frame &frame : {bad_checksum, with_checksum(bad_preamble), with_checksum(bad_mode), with_checksum(heat)}) {
    TestClimate climate;
    climate.set_supports_heat(false);
    CHECK(!climate.receive(frame), "frame accepted");
    CHECK(climate.mode == CLIMATE_MODE_OFF && climate.target_temperature == 24.0f, "state changed");
    CHECK(climate.publish_count == 0, "state published");
  }
}

int main() {
  test_reference_frame();
  test_horizontal_swing_is_off();
  test_round_trip();
  test_fahrenheit_is_kept();
  test_fahrenheit_out_of_range_is_ignored();
  test_target_is_limited();
  test_invalid_frames_change_nothing();
  printf(failures == 0 ? "All codec tests passed\n" : "%d checks failed\n", failures);
  return failures == 0 ? 0 : 1;
}
