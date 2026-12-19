// Copyright 2026 Khalil Estell and the libhal contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//      http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include <boost/ut.hpp>

import std;

import hal;
import hal.display;
import test_display;

namespace {
using hal::display::apa102;
using hal::display::rgb888;

struct end_frame_case
{
  std::size_t led_count;
  std::size_t end_frame_size;
};

/// What the strip receives when every pixel is off
std::vector<hal::byte> expected_off(end_frame_case const& p_case)
{
  std::vector<hal::byte> bytes(4, 0x00);
  for (std::size_t i = 0; i < p_case.led_count; i++) {
    bytes.insert(bytes.end(), { 0xFF, 0x00, 0x00, 0x00 });
  }
  bytes.insert(bytes.end(), p_case.end_frame_size, 0x00);
  return bytes;
}
}  // namespace

int main()
{
  using namespace boost::ut;
  using namespace mp_units::si::unit_symbols;

  "pixel keeps its color and brightness"_test = []() {
    // Setup
    constexpr rgb888 color{ .red = 1, .green = 2, .blue = 3 };

    // Exercise
    constexpr apa102::pixel full = color;
    constexpr apa102::pixel dim(color, 4);
    constexpr apa102::pixel too_bright(color, 200);
    constexpr apa102::pixel off;

    // Verify
    expect(color == full.color());
    expect(that % 31 == full.brightness());
    expect(color == dim.color());
    expect(that % 4 == dim.brightness());
    expect(full == too_bright);
    expect(rgb888{} == off.color());
  };

  "constructor configures the channel and sends nothing"_test = []() {
    // Setup
    test::fake_spi_channel spi;

    // Exercise
    apa102 strip(spi);

    // Verify
    std::vector<hal::spi_settings> const expected{
      { .clock_rate = 1 * MHz, .bus_mode = hal::spi_mode::m0 },
    };
    expect(expected == spi.settings);
    expect(spi.selections.empty());
    expect(that % 0 == spi.unselected_transfers);
  };

  "constructor uses the clock rate it is given"_test = []() {
    // Setup
    test::fake_spi_channel spi;

    // Exercise
    apa102 strip(spi, 8 * MHz);

    // Verify
    expect(hal::hertz(8 * MHz) == spi.clock_rate());
  };

  "write sends a start frame, the pixels and an end frame"_test = []() {
    // Setup
    test::fake_spi_channel spi;
    apa102 strip(spi);
    std::array<apa102::pixel, 2> const pixels{
      rgb888{ .red = 0x11, .green = 0x22, .blue = 0x33 },
      apa102::pixel({ .red = 0x44, .green = 0x55, .blue = 0x66 }, 1),
    };

    // Exercise
    strip.write(pixels);

    // Verify
    std::vector<hal::byte> const expected{
      0x00, 0x00, 0x00, 0x00,        // start frame
      0xFF, 0x33, 0x22, 0x11,        // first LED: blue, green, red
      0xE1, 0x66, 0x55, 0x44,        // second LED
      0x00, 0x00, 0x00, 0x00, 0x00,  // end frame
    };
    expect(that % 1 == spi.selections.size());
    expect(expected == spi.selections.at(0));
    expect(that % 0 == spi.unselected_transfers);
    expect(not spi.selected);
  };

  "end frame grows by a byte for every 16 LEDs"_test = []() {
    constexpr std::array cases{
      end_frame_case{ .led_count = 0, .end_frame_size = 4 },
      end_frame_case{ .led_count = 1, .end_frame_size = 5 },
      end_frame_case{ .led_count = 16, .end_frame_size = 5 },
      end_frame_case{ .led_count = 17, .end_frame_size = 6 },
      end_frame_case{ .led_count = 192, .end_frame_size = 16 },
      end_frame_case{ .led_count = 193, .end_frame_size = 17 },
      end_frame_case{ .led_count = 1000, .end_frame_size = 67 },
    };
    for (auto const& current : cases) {
      // Setup
      test::fake_spi_channel spi;
      apa102 strip(spi);
      std::vector<apa102::pixel> const pixels(current.led_count);

      // Exercise
      strip.write(pixels);

      // Verify
      expect(expected_off(current) == spi.selections.at(0))
        << "with" << current.led_count << "LEDs";
    }
  };
}
