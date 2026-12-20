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

// Moves one red, one green and one blue dot along the strip, at a low
// brightness that a board's 5 V supply can handle.
void application()
{
  using namespace std::chrono_literals;
  using hal::display::apa102;
  using hal::display::rgb888;

  // Change this to the number of LEDs on the strip.
  constexpr std::size_t led_count = 8;
  constexpr hal::byte brightness = 2;

  auto spi = resources::spi_channel();
  apa102 strip(spi);

  std::array<apa102::pixel, led_count> pixels{};
  pixels[0] = apa102::pixel({ .red = 255 }, brightness);
  pixels[1] = apa102::pixel({ .green = 255 }, brightness);
  pixels[2] = apa102::pixel({ .blue = 255 }, brightness);

  while (true) {
    strip.write(pixels);
    std::ranges::rotate(pixels, pixels.end() - 1);
    hal::sleep_for(100ms);
  }
}
