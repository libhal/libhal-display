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
// The low times and the high time of a 1 can be longer than the datasheets say.
// The LEDs tell a 0 from a 1 by whether the high time is short or long, and
// measured parts accept 5 µs for each of these:
// https://wp.josh.com/2014/05/13/ws2812-neopixels-are-not-so-finicky-once-you-get-to-know-them/
namespace hal::display::inline v2 {
// write() sends an array of pixels as bytes, so there must be nothing between
// them.
static_assert(sizeof(ws2812b::pixel) == 18);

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

  if (m_spi->clock_rate(settings) < slowest) {
    throw hal::operation_not_supported(this);
  }
  m_spi->configure(settings);
}

void ws2812b::write(std::span<pixel const> p_pixels)
{
  m_spi->transfer({ hal::as_bytes(p_pixels) });

  // Hold the line low for at least 280 µs, so the LEDs show their colors. At
  // 4.5 MHz a byte takes 1.78 µs, which makes this 284 µs. It is longer at
  // slower clock rates.
  constexpr int show_transfers = 10;
  static constexpr std::array<hal::byte, 16> zeros{};
  for (int i = 0; i < show_transfers; i++) {
    m_spi->transfer({ zeros });
  }
}
}  // namespace hal::display::inline v2
