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

export module hal.display:color;

import hal;

namespace hal::display::inline v2 {
/**
 * @brief A color with 8 bits each of red, green and blue
 *
 * 0 turns a color's LED off and 255 is its full output. The default is black,
 * which is off.
 */
export struct rgb888
{
  hal::byte red = 0;
  hal::byte green = 0;
  hal::byte blue = 0;

  /// Compare two colors
  constexpr bool operator==(rgb888 const&) const = default;
};
}  // namespace hal::display::inline v2
