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

export module hal.display:apa102;

import std;

import hal;

import :color;

namespace hal::display {
/**
 * @brief APA102 driver: strip of RGB LEDs with a data and a clock line
 *
 * @warning Not tested on hardware yet. It passes its unit tests, but nobody
 * has run it on a real strip.
 *
 * Each LED on the strip takes the first color it receives and passes the rest
 * on to the next LED. The application keeps the pixels in an array and sends
 * the whole array for every change. Pixels are stored the way the LEDs receive
 * them, so `write()` sends the array as it is, without a copy.
 *
 * Also drives the SK9822, a clone of the APA102.
 *
 * Usage:
 *
 * ```cpp
 * using hal::display::apa102;
 * using hal::display::rgb888;
 *
 * apa102 strip(spi);
 * std::array<apa102::pixel, 60> pixels{};  // every LED off
 * pixels[0] = rgb888{ .red = 255 };        // full brightness
 * pixels[1] = apa102::pixel({ .green = 255, .blue = 255 }, 4);  // dim cyan
 * strip.write(pixels);
 * ```
 *
 * The LEDs have no chip select pin, so a strip wired straight to the clock and
 * data lines also receives what is sent to other devices on the bus. Give the
 * strip a bus of its own, or gate its clock line with the channel's chip
 * select pin.
 *
 * Datasheet: https://cdn-shop.adafruit.com/datasheets/APA102.pdf
 */
export class apa102 final
{
public:
  /**
   * @brief The color and brightness of one LED
   *
   * Holds the 4 bytes the LED receives.
   */
  class pixel final
  {
  public:
    /// The highest brightness
    static constexpr hal::byte max_brightness = 31;

    /// Create a pixel that is off
    constexpr pixel() = default;

    /**
     * @brief Create a pixel with a color and a brightness
     *
     * @param p_color - the color to show
     * @param p_brightness - the current through the LEDs, from 0 (off) to 31
     * (full current). It dims the pixel without giving up any of the 256
     * levels of each color. Values above 31 are treated as 31.
     */
    constexpr pixel(rgb888 p_color, hal::byte p_brightness = max_brightness)
      : m_frame{ static_cast<hal::byte>(frame_marker |
                                        std::min(p_brightness, max_brightness)),
                 p_color.blue,
                 p_color.green,
                 p_color.red }
    {
    }

    /// @return rgb888 - the pixel's color
    [[nodiscard]] constexpr rgb888 color() const
    {
      return { .red = m_frame[3], .green = m_frame[2], .blue = m_frame[1] };
    }

    /// @return hal::byte - the pixel's brightness, from 0 to 31
    [[nodiscard]] constexpr hal::byte brightness() const
    {
      return static_cast<hal::byte>(m_frame[0] & max_brightness);
    }

    /// Compare the color and brightness of two pixels
    constexpr bool operator==(pixel const&) const = default;

  private:
    /// The three 1 bits that start an LED frame. "Cascading data structure",
    /// page 3: https://cdn-shop.adafruit.com/datasheets/APA102.pdf#page=3
    static constexpr hal::byte frame_marker = 0b1110'0000;

    /// The LED frame from the same page: marker and brightness, blue, green,
    /// red
    std::array<hal::byte, 4> m_frame{ frame_marker | max_brightness, 0, 0, 0 };
  };

  /**
   * @brief Create a driver for a strip of APA102 LEDs
   *
   * Configures the channel and sends nothing, so the LEDs keep their colors
   * until the first `write()`.
   *
   * @param p_spi - the channel the strip is connected to. It must outlive the
   * driver.
   * @param p_clock_rate - the fastest clock rate to use. The datasheet gives no
   * limit. Long strips and long wires need slower clocks.
   * @throws hal::operation_not_supported - if the bus can't run as slowly as
   * `p_clock_rate`
   */
  explicit apa102(hal::ref<hal::spi_channel> p_spi [[clang::lifetimebound]],
                  hal::hertz p_clock_rate = 1 *
                                            mp_units::si::unit_symbols::MHz);

  /**
   * @brief Send a color to each LED, starting with the LED nearest the
   * controller
   *
   * LEDs past the end of `p_pixels` keep their colors. Blocks until everything
   * is sent, and keeps the channel selected for that time.
   *
   * @param p_pixels - the pixels to show
   */
  void write(std::span<pixel const> p_pixels);

private:
  hal::ref<hal::spi_channel> m_spi;
};
}  // namespace hal::display
