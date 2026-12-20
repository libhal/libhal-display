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
 * @warning Only use an SPI bus that transmits without the CPU's time, by DMA or
 * by interrupts. A bus that polls needs the CPU for every byte. Any interrupt
 * or thread that takes the CPU leaves a gap in the signal, and the LEDs can
 * show the wrong colors. If the application can tolerate it, calling `write()`
 * inside a critical section prevents the gaps on a bus that polls. We strongly
 * recommend against that, because it holds up every interrupt and thread for
 * the whole update: 2.2 ms for 60 LEDs.
 *
 * Each LED on the strip takes the first color it receives and passes the rest
 * on to the next LED. The application keeps the pixels in an array and sends
 * the whole array for every change.
 *
 * The strip has no clock line. A bit is a pulse, and its length says whether
 * the bit is a 0 or a 1. The driver makes the pulses with the data output of an
 * SPI bus. Connect only that pin (COPI) to the strip. The clock pin has to
 * stay unconnected, and no other device can share the bus.
 *
 * A pixel holds the SPI bytes that make its pulses, 18 for each LED. The work
 * of making them is done once, when the application sets a color. `write()`
 * sends the array as it is, in one transfer.
 *
 * Usage:
 *
 * ```cpp
 * using hal::display::rgb888;
 * using hal::display::ws2812b;
 *
 * ws2812b strip(spi1);
 * std::array<ws2812b::pixel, 60> pixels{};  // every LED off
 * pixels[0] = rgb888{ .red = 255 };
 * pixels[1] = rgb888{ .green = 16, .blue = 16 };  // dim cyan
 * strip.write(pixels);
 * ```
 *
 * The SPI bus must meet these requirements:
 *
 * - It can run at a clock rate between 2.64 MHz and 4.5 MHz.
 * - It sends the bytes of a transfer without pauses, so it must use DMA or
 *   interrupts. A pause in the middle of a pulse changes the color, and a long
 *   one splits the update in two. A bus that uses interrupts has to have the
 *   next byte ready in time: at 4.5 MHz, a byte takes 1.8 µs.
 * - It leaves the data line low after a transfer that ends with a 0 bit.
 *
 * Datasheet: https://cdn-shop.adafruit.com/datasheets/WS2812B.pdf
 */
export class ws2812b final
{
public:
  /**
   * @brief The color of one LED
   *
   * Holds the 18 bytes that the SPI bus sends for the LED.
   */
  class pixel final
  {
  public:
    /// Create a pixel that is off
    constexpr pixel()
      : pixel(rgb888{})
    {
    }

    /**
     * @brief Create a pixel with a color
     *
     * @param p_color - the color to show
     */
    constexpr pixel(rgb888 p_color)
    {
      // Green, red, blue, most significant bit first. Page 5:
      // https://cdn-shop.adafruit.com/datasheets/WS2812B.pdf#page=5
      hal::u32 color = (hal::u32{ p_color.green } << 16U) |
                       (hal::u32{ p_color.red } << 8U) |
                       hal::u32{ p_color.blue };

      // Every 4 color bits make 3 bytes.
      for (std::size_t i = 0; i < m_spi_bytes.size(); i += 3) {
        hal::u32 spi_bits = 0;
        for (int bit = 0; bit < 4; bit++) {
          bool const is_one = (color & 0x80'0000U) != 0;
          spi_bits = (spi_bits << spi_bits_per_bit) | (is_one ? one : zero);
          color <<= 1U;
        }
        m_spi_bytes[i] = static_cast<hal::byte>(spi_bits >> 16U);
        m_spi_bytes[i + 1] = static_cast<hal::byte>(spi_bits >> 8U);
        m_spi_bytes[i + 2] = static_cast<hal::byte>(spi_bits);
      }
    }

    /// @return rgb888 - the pixel's color
    [[nodiscard]] constexpr rgb888 color() const
    {
      hal::u32 color = 0;
      for (std::size_t bit = 0; bit < color_bits; bit++) {
        // The third SPI bit of a pulse is 1 only for a 1.
        std::size_t const position = (bit * spi_bits_per_bit) + 2;
        hal::u32 const spi_byte = m_spi_bytes[position / 8];
        color = (color << 1U) | ((spi_byte >> (7 - (position % 8))) & 1U);
      }
      return { .red = static_cast<hal::byte>(color >> 8U),
               .green = static_cast<hal::byte>(color >> 16U),
               .blue = static_cast<hal::byte>(color) };
    }

    /// Compare the colors of two pixels
    constexpr bool operator==(pixel const&) const = default;

  private:
    static constexpr std::size_t color_bits = 24;
    /// How many SPI bits make the pulse of one color bit. The first and last of
    /// them are always 0, so the line is low before and after every pixel.
    static constexpr std::size_t spi_bits_per_bit = 6;
    /// A 0 is high for one SPI bit, 222 ns to 379 ns.
    static constexpr hal::u32 zero = 0b01'0000;
    /// A 1 is high for three SPI bits, 667 ns to 1.14 µs.
    static constexpr hal::u32 one = 0b01'1100;

    std::array<hal::byte, (color_bits * spi_bits_per_bit) / 8> m_spi_bytes{};
  };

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
   * show the new colors. At 4.5 MHz that is 32 µs for each LED plus 0.3 ms.
   *
   * @param p_pixels - the pixels to show
   */
  void write(std::span<pixel const> p_pixels);

private:
  hal::ref<hal::raw_spi_bus> m_spi;
};
}  // namespace hal::display
