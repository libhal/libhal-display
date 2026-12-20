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

module display_demos;

import std;

import hal;
import hal.util;
import hal.display;

// Moves one red, one green and one blue dot along the strip, dim enough for a
// board's 5 V supply.
void application()
{
  using namespace std::chrono_literals;
  using hal::display::rgb888;
  using hal::display::ws2812b;

  // Change this to the number of LEDs on the strip.
  constexpr std::size_t led_count = 8;
  constexpr hal::byte level = 16;

  auto spi = resources::spi_bus();
  ws2812b strip(spi);

  std::array<ws2812b::pixel, led_count> pixels{};
  pixels[0] = rgb888{ .red = level };
  pixels[1] = rgb888{ .green = level };
  pixels[2] = rgb888{ .blue = level };

  while (true) {
    strip.write(pixels);
    std::ranges::rotate(pixels, pixels.end() - 1);
    hal::sleep_for(100ms);
  }
}
