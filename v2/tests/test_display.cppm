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

export module test_display;

import std;

import hal;
import scatter_span;

export namespace test {
/**
 * @brief SPI channel that records what drivers send
 */
class fake_spi_channel final : public hal::spi_channel
{
public:
  /// Every settings passed to `configure()`, in order
  std::vector<hal::spi_settings> settings;
  /// Every byte sent while the channel was selected, one entry per selection
  std::vector<std::vector<hal::byte>> selections;
  /// How many transfers ran while the channel wasn't selected
  int unselected_transfers = 0;
  bool selected = false;

private:
  void driver_configure(hal::spi_settings const& p_settings) override
  {
    settings.push_back(p_settings);
  }

  hal::hertz driver_clock_rate() override
  {
    return settings.back().clock_rate;
  }

  void driver_chip_select(bool p_select) override
  {
    if (p_select and not selected) {
      selections.emplace_back();
    }
    selected = p_select;
  }

  void driver_transfer(mem::scatter_span<hal::byte const> p_data_out,
                       mem::scatter_span<hal::byte>,
                       hal::byte) override
  {
    if (not selected) {
      unselected_transfers++;
      return;
    }
    for (auto const element : p_data_out) {
      selections.back().push_back(element);
    }
  }
};

/**
 * @brief SPI bus that records what drivers send
 *
 * Its clock rate is a source clock divided by a power of two from 2 to 256,
 * like many SPI peripherals.
 */
class fake_spi_bus final : public hal::raw_spi_bus
{
public:
  explicit fake_spi_bus(hal::hertz p_source_clock)
    : m_source_clock(p_source_clock)
  {
  }

  /// Every settings passed to `configure()`, in order
  std::vector<hal::spi_settings> settings;
  /// The bytes sent by each transfer
  std::vector<std::vector<hal::byte>> transfers;

private:
  void driver_configure(hal::spi_settings const& p_settings) override
  {
    if (driver_clock_rate(p_settings) > p_settings.clock_rate) {
      throw hal::operation_not_supported(this);
    }
    settings.push_back(p_settings);
  }

  hal::hertz driver_clock_rate(hal::spi_settings const& p_settings) override
  {
    unsigned divider = 2;
    while (divider < 256 and
           (m_source_clock / divider) > p_settings.clock_rate) {
      divider *= 2;
    }
    return m_source_clock / divider;
  }

  void driver_transfer(mem::scatter_span<hal::byte const> p_data_out,
                       mem::scatter_span<hal::byte>,
                       hal::byte) override
  {
    auto& bytes = transfers.emplace_back();
    for (auto const element : p_data_out) {
      bytes.push_back(element);
    }
  }

  hal::hertz m_source_clock;
};
}  // namespace test
