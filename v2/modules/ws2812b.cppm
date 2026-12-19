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

export module hal.display:ws2812b;

import std;

import hal;

import :color;

namespace hal::display {
/**
 * @brief WS2812B driver: strip of RGB LEDs with a single data line
 *
 * @warning Not tested on hardware yet. It passes its unit tests, but nobody
 * has run it on a real strip.
 *
 * Each LED on the strip takes the first color it receives and passes the rest
 * on to the next LED. The application keeps the colors in an array and sends
 * the whole array for every change.
 *
 * The strip has no clock line. A bit is a pulse, and its length says whether
 * the bit is a 0 or a 1. The driver makes the pulses with the data output of an
 * SPI bus. Connect only that pin (COPI) to the strip. The clock pin has to
 * stay unconnected, and no other device can share the bus.
 *
 * Usage:
 *
 * ```cpp
 * using hal::display::rgb888;
 *
 * hal::display::ws2812b strip(spi1);
 * std::array<rgb888, 60> pixels{};  // every LED off
 * pixels[0] = { .red = 255 };
 * pixels[1] = { .green = 16, .blue = 16 };  // dim cyan
 * strip.write(pixels);
 * ```
 *
 * The SPI bus must meet these requirements:
 *
 * - It can run at a clock rate between 2.64 MHz and 4.5 MHz.
 * - It sends the bytes of a transfer without pauses, for example by DMA. A
 *   pause in the middle of a pulse changes the color.
 * - It leaves the data line low after a transfer that ends with a 0 bit.
 *
 * The LEDs show their new colors once the data line stays low long enough. The
 * driver sends one LED's color per transfer, and the line is low between
 * transfers. WS2812B datasheets allow at least 50 µs there. An interrupt that
 * takes longer than that can split an update in two.
 *
 * Datasheet: https://cdn-shop.adafruit.com/datasheets/WS2812B.pdf
 */
export class ws2812b final
{
public:
  /**
   * @brief Create a driver for a strip of WS2812B LEDs
   *
   * Configures the bus and sends nothing, so the LEDs keep their colors until
   * the first `write()`.
   *
   * @param p_spi - the bus whose data output is connected to the strip. The
   * driver needs it for itself, and it must outlive the driver.
   * @throws hal::operation_not_supported - if the bus has no clock rate that
   * makes pulses of the right length
   */
  explicit ws2812b(hal::ref<hal::raw_spi_bus> p_spi [[clang::lifetimebound]]);

  /**
   * @brief Send a color to each LED, starting with the LED nearest the
   * controller
   *
   * LEDs past the end of `p_pixels` keep their colors. Blocks until the LEDs
   * show the new colors. At 4.5 MHz that is 32 µs for each LED plus 0.3 ms, and
   * the time the bus needs between transfers.
   *
   * @param p_pixels - the colors to show
   */
  void write(std::span<rgb888 const> p_pixels);

private:
  hal::ref<hal::raw_spi_bus> m_spi;
  /// The SPI bits that make the pulse of a 1 at the bus's clock rate
  hal::byte m_one;
};
}  // namespace hal::display
