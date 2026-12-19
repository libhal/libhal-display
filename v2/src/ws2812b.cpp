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

module hal.display;

import std;

import hal;
import hal.util;
import scatter_span;

import :ws2812b;

// Pulse lengths, from the datasheets of the older and the newer parts:
//
//                          WS2812B             WS2812B V5
//   0, high            0.4 µs ± 150 ns        220 to 380 ns
//   1, high            0.8 µs ± 150 ns        580 ns to 1 µs
//   0, low             0.85 µs ± 150 ns       580 ns to 1 µs
//   1, low             0.45 µs ± 150 ns       580 ns to 1 µs
//   low to show        above 50 µs            above 280 µs
//
// WS2812B, page 4:
// https://cdn-shop.adafruit.com/datasheets/WS2812B.pdf#page=4
//
// The low times can be longer than the datasheets say. The LEDs tell a 0 from
// a 1 by the high time, and measured parts accept several microseconds of low
// time between bits:
// https://wp.josh.com/2014/05/13/ws2812-neopixels-are-not-so-finicky-once-you-get-to-know-them/
namespace hal::display {
ws2812b::ws2812b(hal::ref<hal::raw_spi_bus> p_spi)
  : m_spi(p_spi)
{
  using namespace mp_units::si::unit_symbols;

  // One SPI bit is 222 ns, close to the shortest pulse allowed for a 0. The
  // older datasheet asks for 250 ns, but the measured parts accept 200 ns.
  constexpr hal::spi_settings settings{ .clock_rate = 4'500 * kHz,
                                        .bus_mode = hal::spi_mode::m0 };
  // One SPI bit is 379 ns, close to the longest pulse allowed for a 0.
  constexpr hal::hertz slowest = 2'640 * kHz;
  // Three SPI bits are 949 ns, close to the longest pulse allowed for a 1.
  // Below this, two SPI bits make a pulse of 633 ns or more. The older
  // datasheet asks for 650 ns, but the measured parts accept 550 ns.
  constexpr hal::hertz slowest_for_three_bits = 3'160 * kHz;

  auto const rate = m_spi->clock_rate(settings);
  if (rate < slowest) {
    throw hal::operation_not_supported(this);
  }
  m_one = (rate < slowest_for_three_bits) ? 0b01'1000 : 0b01'1100;

  m_spi->configure(settings);
}

void ws2812b::write(std::span<rgb888 const> p_pixels)
{
  // How many SPI bits make one color bit. The first and last of them are always
  // 0, so the line is low whenever a transfer starts or ends, and a pause
  // between transfers never changes the length of a pulse.
  constexpr unsigned spi_bits_per_bit = 6;
  // A 0 is high for one SPI bit.
  constexpr hal::u32 zero = 0b01'0000;

  for (auto const& pixel : p_pixels) {
    // Green, red, blue, most significant bit first. Page 5:
    // https://cdn-shop.adafruit.com/datasheets/WS2812B.pdf#page=5
    hal::u32 color = (hal::u32{ pixel.green } << 16U) |
                     (hal::u32{ pixel.red } << 8U) | hal::u32{ pixel.blue };

    std::array<hal::byte, (24 * spi_bits_per_bit) / 8> encoded;
    // Every 4 color bits make 3 bytes.
    for (std::size_t i = 0; i < encoded.size(); i += 3) {
      hal::u32 spi_bits = 0;
      for (int bit = 0; bit < 4; bit++) {
        bool const is_one = hal::bit_is_set<hal::bit_mask::from(23)>(color);
        spi_bits = (spi_bits << spi_bits_per_bit) | (is_one ? m_one : zero);
        color <<= 1U;
      }
      encoded[i] = static_cast<hal::byte>(spi_bits >> 16U);
      encoded[i + 1] = static_cast<hal::byte>(spi_bits >> 8U);
      encoded[i + 2] = static_cast<hal::byte>(spi_bits);
    }
    m_spi->transfer({ encoded });
  }

  // Hold the line low for at least 280 µs, so the LEDs show their colors. At
  // 4.5 MHz a byte takes 1.78 µs, which makes this 284 µs. It is longer at
  // slower clock rates.
  constexpr int show_transfers = 10;
  static constexpr std::array<hal::byte, 16> zeros{};
  for (int i = 0; i < show_transfers; i++) {
    m_spi->transfer({ zeros });
  }
}
}  // namespace hal::display
