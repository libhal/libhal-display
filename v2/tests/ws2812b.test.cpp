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
using hal::display::rgb888;
using hal::display::ws2812b;
using namespace mp_units::si::unit_symbols;

/// What an LED strip sees on its data line
struct waveform
{
  /// Whether the line was low at the start and end of every transfer
  bool low_between_transfers = true;
  /// The length of every high pulse, in SPI bits
  std::vector<int> pulses;
  /// The length of the low time after each pulse, in SPI bits
  std::vector<int> gaps;
};

waveform read_waveform(std::vector<std::vector<hal::byte>> const& p_transfers)
{
  waveform result;
  bool previous = false;
  for (auto const& transfer : p_transfers) {
    if (std::bitset<8>(transfer.front())[7] or
        std::bitset<8>(transfer.back())[0]) {
      result.low_between_transfers = false;
    }
    for (std::bitset<8> const byte : transfer) {
      for (std::size_t bit = 8; bit-- > 0;) {
        bool const level = byte[bit];
        if (level and not previous) {
          result.pulses.push_back(0);
          result.gaps.push_back(0);
        }
        if (level) {
          result.pulses.back()++;
        } else if (not result.gaps.empty()) {
          result.gaps.back()++;
        }
        previous = level;
      }
    }
  }
  return result;
}

/// The colors a strip shows for a waveform: green, red, blue, most significant
/// bit first. Any pulse longer than one SPI bit is a 1.
std::vector<rgb888> decode(waveform const& p_waveform)
{
  std::vector<hal::byte> bytes(p_waveform.pulses.size() / 8);
  for (std::size_t i = 0; i < p_waveform.pulses.size(); i++) {
    auto& byte = bytes.at(i / 8);
    byte = static_cast<hal::byte>((byte * 2) + (p_waveform.pulses[i] > 1));
  }
  std::vector<rgb888> pixels;
  for (std::size_t i = 0; i + 2 < bytes.size(); i += 3) {
    pixels.push_back(
      { .red = bytes[i + 1], .green = bytes[i], .blue = bytes[i + 2] });
  }
  return pixels;
}
}  // namespace

int main()
{
  using namespace boost::ut;

  "pixel keeps its color"_test = []() {
    // Setup
    constexpr rgb888 color{ .red = 1, .green = 2, .blue = 3 };

    // Exercise
    constexpr ws2812b::pixel pixel = color;
    constexpr ws2812b::pixel off;

    // Verify
    expect(color == pixel.color());
    expect(rgb888{} == off.color());
    expect(pixel != off);
    for (int i = 0; i < 256; i++) {
      auto const level = static_cast<hal::byte>(i);
      auto const inverse = static_cast<hal::byte>(255 - i);
      rgb888 const mixed{ .red = level, .green = inverse, .blue = level };
      expect(mixed == ws2812b::pixel(mixed).color()) << "level" << i;
    }
  };

  "constructor configures the bus and sends nothing"_test = []() {
    // Setup
    test::fake_spi_bus spi(72 * MHz);

    // Exercise
    ws2812b strip(spi);

    // Verify
    std::vector<hal::spi_settings> const expected{
      { .clock_rate = 4'500 * kHz, .bus_mode = hal::spi_mode::m0 },
    };
    expect(expected == spi.settings);
    expect(spi.transfers.empty());
  };

  "constructor throws when the bus is too slow"_test = []() {
    // Setup
    test::fake_spi_bus spi(5 * MHz);

    // Exercise + Verify
    expect(
      throws<hal::operation_not_supported>([&spi]() { ws2812b strip(spi); }));
    expect(spi.settings.empty());
  };

  "constructor throws when the bus can't run slowly enough"_test = []() {
    // Setup
    test::fake_spi_bus spi(2'000 * MHz);

    // Exercise + Verify
    expect(
      throws<hal::operation_not_supported>([&spi]() { ws2812b strip(spi); }));
  };

  "constructor accepts the slowest clock rate"_test = []() {
    // Setup: the bus runs at 2.656 MHz
    test::fake_spi_bus spi(85 * MHz);

    // Exercise
    ws2812b strip(spi);

    // Verify
    expect(that % 1 == spi.settings.size());
  };

  "write sends the exact bits of one LED"_test = []() {
    // Setup
    test::fake_spi_bus spi(72 * MHz);
    ws2812b strip(spi);
    std::array<ws2812b::pixel, 1> const pixels{
      rgb888{ .red = 0xFF, .green = 0xA0, .blue = 0x00 },
    };

    // Exercise
    strip.write(pixels);

    // Verify: six SPI bits for each color bit
    std::vector<hal::byte> const expected{
      0b011100'01, 0b0000'0111, 0b00'010000,  // green, 1010
      0b010000'01, 0b0000'0100, 0b00'010000,  // green, 0000
      0b011100'01, 0b1100'0111, 0b00'011100,  // red, 1111
      0b011100'01, 0b1100'0111, 0b00'011100,  // red, 1111
      0b010000'01, 0b0000'0100, 0b00'010000,  // blue, 0000
      0b010000'01, 0b0000'0100, 0b00'010000,  // blue, 0000
    };
    expect(expected == spi.transfers.at(0));
  };

  "every pulse is within the datasheet's limits"_test = []() {
    // Source clocks whose SPI rates are 4.5, 4, 3.125 and 3 MHz
    for (auto const source_clock : { 72, 64, 100, 48 }) {
      // Setup
      test::fake_spi_bus spi(source_clock * MHz);
      ws2812b strip(spi);
      std::array const colors{
        rgb888{ .red = 0x01, .green = 0x80, .blue = 0x55 },
        rgb888{ .red = 0xFF, .green = 0x00, .blue = 0xAA },
        rgb888{ .red = 0x12, .green = 0x34, .blue = 0x56 },
      };
      std::array<ws2812b::pixel, 3> const pixels{ colors[0],
                                                  colors[1],
                                                  colors[2] };

      // Exercise
      strip.write(pixels);

      // Verify
      auto const wave = read_waveform(spi.transfers);
      auto const rate = spi.clock_rate(spi.settings.at(0));
      auto const bit_ns =
        1e9 / static_cast<double>(rate.numerical_value_in(hal::hertz::unit));
      expect(that % 72 == wave.pulses.size());
      expect(wave.low_between_transfers);
      expect(std::ranges::equal(colors, decode(wave)));
      for (auto const pulse : wave.pulses) {
        auto const length = pulse * bit_ns;
        expect((length >= 220 and length <= 380) or
               (length >= 580 and length <= 1000))
          << length << "ns high at a source clock of" << source_clock << "MHz";
      }
      for (auto const gap : wave.gaps) {
        expect(gap * bit_ns >= 580.0)
          << gap * bit_ns << "ns low at a source clock of" << source_clock
          << "MHz";
      }
      // The line stays low long enough for the LEDs to show the colors.
      expect(wave.gaps.back() * bit_ns >= 280'000.0);
    }
  };

  "write sends every LED in one transfer"_test = []() {
    // Setup
    test::fake_spi_bus spi(72 * MHz);
    ws2812b strip(spi);
    std::vector<ws2812b::pixel> const pixels(100);

    // Exercise
    strip.write(pixels);

    // Verify
    expect(that % 1800 == spi.transfers.at(0).size());
    std::vector<rgb888> const off(100);
    expect(std::ranges::equal(off, decode(read_waveform(spi.transfers))));
  };
}
