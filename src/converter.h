// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "decimal.h"

#include <span>

namespace units {

struct Unit
{
    const char* name;
    const char* symbol;
    // The common unit is (value + offset) × numerator / denominator.
    Decimal numerator;
    Decimal denominator;
    Decimal offset;
};

struct Category
{
    const char* name;
    std::span<const Unit> choices;
};

std::span<const Category> categories();
Decimal convert(const Decimal& value, const Unit& from, const Unit& to);

} // namespace units
