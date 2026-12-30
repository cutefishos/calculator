// SPDX-License-Identifier: BSD-3-Clause

#include "converter.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <string_view>

static const units::Unit& findUnit(std::string_view category, std::string_view symbol)
{
    const auto categories = units::categories();
    const auto group = std::ranges::find_if(categories, [&](const auto& item) { return item.name == category; });
    return *std::ranges::find_if(group->choices, [&](const auto& item) { return item.symbol == symbol; });
}

TEST(ConverterTest, StandardFactors)
{
    const auto convert = [](int64_t value, std::string_view category, std::string_view from, std::string_view to) {
        return units::convert(Decimal(value), findUnit(category, from), findUnit(category, to));
    };
    EXPECT_EQ(convert(1000, "Data Storage", "MB", "GB"), Decimal(1));
    EXPECT_EQ(convert(1024, "Data Storage", "MiB", "GiB"), Decimal(1));
    EXPECT_EQ(convert(1, "Data Storage", "MiB", "MB").toString(), "1.048576");
    EXPECT_EQ(convert(8, "Data Storage", "bit", "B"), Decimal(1));
    EXPECT_EQ(convert(10, "Speed", "kn", "km/h").toString(), "18.52");
    EXPECT_EQ(convert(1, "Length", "nmi", "m"), Decimal(1852));
    EXPECT_EQ(convert(1, "Volume", "US gal", "L").toString(), "3.785411784");
    EXPECT_EQ(convert(1, "Volume", "imp gal", "L").toString(), "4.54609");
    EXPECT_EQ(convert(0, "Temperature", "°C", "°F"), Decimal(32));
    EXPECT_EQ(convert(-40, "Temperature", "°F", "°C"), Decimal(-40));
    EXPECT_EQ(convert(212, "Temperature", "°F", "K").toString(), "373.15");
}

TEST(ConverterTest, UnitsRoundTrip)
{
    const Decimal value = *Decimal::parse("5.123456789012345");
    for (const auto& category : units::categories()) {
        for (const auto& from : category.choices) {
            for (const auto& to : category.choices) {
                const Decimal converted = units::convert(value, from, to);
                EXPECT_EQ(units::convert(converted, to, from).rounded(30), value)
                    << category.name << " / " << from.symbol << " / " << to.symbol;
            }
        }
    }
}
