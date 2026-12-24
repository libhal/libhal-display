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

module;

// std::lock_guard comes from <mutex>: libc++ built without threads, as on
// bare-metal targets, leaves it out of the std module.
#include <mutex>

module hal.display;

import std;

import hal;
import hal.util;
import scatter_span;

import :apa102;

namespace hal::display::inline v2 {
// write() sends an array of pixels as bytes, so there must be nothing between
// them.
static_assert(sizeof(apa102::pixel) == 4);

apa102::apa102(hal::ref<hal::spi_channel> p_spi, hal::hertz p_clock_rate)
  : m_spi(p_spi)
{
  // The LEDs sample data on the rising edge of the clock. Page 4:
  // https://cdn-shop.adafruit.com/datasheets/APA102.pdf#page=4
  m_spi->configure(
    { .clock_rate = p_clock_rate, .bus_mode = hal::spi_mode::m0 });
}

void apa102::write(std::span<pixel const> p_pixels)
{
  // 32 zero bits start an update. Page 3:
  // https://cdn-shop.adafruit.com/datasheets/APA102.pdf#page=3
  constexpr std::size_t start_frame_size = 4;

  // Zeros to send after the pixels, for two reasons:
  //
  // - Each LED delays the data by half a clock cycle, so the last LED needs
  //   half a cycle more per LED before it has all of its data: one byte for
  //   every 16 LEDs.
  //   https://cpldcpu.com/2014/11/30/understanding-the-apa102-superled/
  // - The SK9822 shows its new color only after 32 more zero bits.
  //   https://cpldcpu.com/2016/12/13/sk9822-a-clone-of-the-apa102/
  //
  // The datasheet's end frame is 32 one bits, which is too short for more than
  // 64 LEDs. An LED past the last pixel would also take the ones as a color,
  // full white. It ignores zeros.
  constexpr std::size_t leds_per_byte = 16;
  constexpr std::size_t sk9822_latch_size = 4;
  auto end_frame_size =
    sk9822_latch_size +
    hal::divide<hal::rounding::ceil, leds_per_byte>(p_pixels.size());

  static constexpr std::array<hal::byte, 16> zeros{};

  std::lock_guard const selected(*m_spi);
  m_spi->transfer(
    { std::span(zeros).first(start_frame_size), hal::as_bytes(p_pixels) });
  while (end_frame_size > 0) {
    auto const size = std::min(end_frame_size, zeros.size());
    m_spi->transfer({ std::span(zeros).first(size) });
    end_frame_size -= size;
  }
}
}  // namespace hal::display::inline v2
