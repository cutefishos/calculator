// SPDX-License-Identifier: BSD-3-Clause

#include "converter.h"

#include "base/i18n.h"

#include <algorithm>

using cutefish::i18n::trNoop;

namespace units {

namespace {

Unit unit(const char* name, const char* symbol, const char* numerator = "1", const char* denominator = "1",
          const char* offset = "0")
{
    return {name, symbol, *Decimal::parse(numerator), *Decimal::parse(denominator), *Decimal::parse(offset)};
}

const Unit kData[] = {
    unit(trNoop("Megabytes"), "MB", "1e6"),
    unit(trNoop("Gigabytes"), "GB", "1e9"),
    unit(trNoop("Bits"), "bit", "1", "8"),
    unit(trNoop("Bytes"), "B"),
    unit(trNoop("Kilobits"), "kbit", "1000", "8"),
    unit(trNoop("Megabits"), "Mbit", "1e6", "8"),
    unit(trNoop("Gigabits"), "Gbit", "1e9", "8"),
    unit(trNoop("Kilobytes"), "kB", "1000"),
    unit(trNoop("Terabytes"), "TB", "1e12"),
    unit(trNoop("Petabytes"), "PB", "1e15"),
    unit(trNoop("Kibibytes"), "KiB", "1024"),
    unit(trNoop("Mebibytes"), "MiB", "1048576"),
    unit(trNoop("Gibibytes"), "GiB", "1073741824"),
    unit(trNoop("Tebibytes"), "TiB", "1099511627776"),
    unit(trNoop("Pebibytes"), "PiB", "1125899906842624"),
};

const Unit kSpeed[] = {
    unit(trNoop("Knots"), "kn", "1852", "3600"),
    unit(trNoop("Kilometers per hour"), "km/h", "1000", "3600"),
    unit(trNoop("Miles per hour"), "mph", "1609.344", "3600"),
    unit(trNoop("Meters per second"), "m/s"),
    unit(trNoop("Feet per second"), "ft/s", "0.3048"),
};

const Unit kAngle[] = {
    unit(trNoop("Degrees"), "°"),
    unit(trNoop("Radians"), "rad", "180", "3.1415926535897932384626433832795028841971693993751"),
    unit(trNoop("Gradians"), "gon", "0.9"),
    unit(trNoop("Turns"), "turn", "360"),
    unit(trNoop("Arcminutes"), "′", "1", "60"),
    unit(trNoop("Arcseconds"), "″", "1", "3600"),
};

const Unit kArea[] = {
    unit(trNoop("Square meters"), "m²"),
    unit(trNoop("Square feet"), "ft²", "0.09290304"),
    unit(trNoop("Square centimeters"), "cm²", "0.0001"),
    unit(trNoop("Square kilometers"), "km²", "1e6"),
    unit(trNoop("Square inches"), "in²", "0.00064516"),
    unit(trNoop("Square yards"), "yd²", "0.83612736"),
    unit(trNoop("Square miles"), "mi²", "2589988.110336"),
    unit(trNoop("Hectares"), "ha", "10000"),
    unit(trNoop("Acres"), "ac", "4046.8564224"),
};

const Unit kEnergy[] = {
    unit(trNoop("Joules"), "J"),
    unit(trNoop("Calories"), "cal", "4.184"),
    unit(trNoop("Kilojoules"), "kJ", "1000"),
    unit(trNoop("Kilocalories"), "kcal", "4184"),
    unit(trNoop("Watt-hours"), "Wh", "3600"),
    unit(trNoop("Kilowatt-hours"), "kWh", "3600000"),
    unit(trNoop("Electronvolts"), "eV", "1.602176634e-19"),
};

const Unit kForce[] = {
    unit(trNoop("Newtons"), "N"),
    unit(trNoop("Pounds-force"), "lbf", "4.4482216152605"),
    unit(trNoop("Kilonewtons"), "kN", "1000"),
    unit(trNoop("Kilograms-force"), "kgf", "9.80665"),
};

const Unit kFrequency[] = {
    unit(trNoop("Hertz"), "Hz"),
    unit(trNoop("Kilohertz"), "kHz", "1e3"),
    unit(trNoop("Megahertz"), "MHz", "1e6"),
    unit(trNoop("Gigahertz"), "GHz", "1e9"),
    unit(trNoop("Revolutions per minute"), "rpm", "1", "60"),
};

const Unit kLength[] = {
    unit(trNoop("Meters"), "m"),
    unit(trNoop("Feet"), "ft", "0.3048"),
    unit(trNoop("Nanometers"), "nm", "1e-9"),
    unit(trNoop("Micrometers"), "µm", "1e-6"),
    unit(trNoop("Millimeters"), "mm", "0.001"),
    unit(trNoop("Centimeters"), "cm", "0.01"),
    unit(trNoop("Kilometers"), "km", "1000"),
    unit(trNoop("Inches"), "in", "0.0254"),
    unit(trNoop("Yards"), "yd", "0.9144"),
    unit(trNoop("Miles"), "mi", "1609.344"),
    unit(trNoop("Nautical miles"), "nmi", "1852"),
};

const Unit kMass[] = {
    unit(trNoop("Kilograms"), "kg"),
    unit(trNoop("Pounds"), "lb", "0.45359237"),
    unit(trNoop("Micrograms"), "µg", "1e-9"),
    unit(trNoop("Milligrams"), "mg", "1e-6"),
    unit(trNoop("Grams"), "g", "0.001"),
    unit(trNoop("Metric tons"), "t", "1000"),
    unit(trNoop("Ounces"), "oz", "0.028349523125"),
    unit(trNoop("Stones"), "st", "6.35029318"),
    unit(trNoop("US short tons"), "US ton", "907.18474"),
    unit(trNoop("Imperial long tons"), "imp ton", "1016.0469088"),
};

const Unit kPower[] = {
    unit(trNoop("Watts"), "W"),
    unit(trNoop("Kilowatts"), "kW", "1000"),
    unit(trNoop("Milliwatts"), "mW", "0.001"),
    unit(trNoop("Megawatts"), "MW", "1e6"),
    unit(trNoop("Mechanical horsepower"), "hp", "745.69987158227022"),
    unit(trNoop("Metric horsepower"), "PS", "735.49875"),
};

const Unit kPressure[] = {
    unit(trNoop("Kilopascals"), "kPa", "1000"),
    unit(trNoop("Pounds per square inch"), "psi", "4.4482216152605", "0.00064516"),
    unit(trNoop("Pascals"), "Pa"),
    unit(trNoop("Hectopascals"), "hPa", "100"),
    unit(trNoop("Bars"), "bar", "100000"),
    unit(trNoop("Millibars"), "mbar", "100"),
    unit(trNoop("Standard atmospheres"), "atm", "101325"),
    unit(trNoop("Torr"), "Torr", "101325", "760"),
};

const Unit kTemperature[] = {
    unit(trNoop("Celsius"), "°C", "1", "1", "273.15"),
    unit(trNoop("Fahrenheit"), "°F", "5", "9", "459.67"),
    unit(trNoop("Kelvin"), "K"),
    unit(trNoop("Rankine"), "°R", "5", "9"),
};

const Unit kTime[] = {
    unit(trNoop("Minutes"), "min", "60"),
    unit(trNoop("Seconds"), "s"),
    unit(trNoop("Milliseconds"), "ms", "0.001"),
    unit(trNoop("Microseconds"), "µs", "1e-6"),
    unit(trNoop("Hours"), "h", "3600"),
    unit(trNoop("Days"), "d", "86400"),
    unit(trNoop("Weeks"), "wk", "604800"),
};

const Unit kVolume[] = {
    unit(trNoop("Liters"), "L"),
    unit(trNoop("US gallons"), "US gal", "3.785411784"),
    unit(trNoop("Milliliters"), "mL", "0.001"),
    unit(trNoop("Cubic meters"), "m³", "1000"),
    unit(trNoop("Cubic inches"), "in³", "0.016387064"),
    unit(trNoop("Cubic feet"), "ft³", "28.316846592"),
    unit(trNoop("US teaspoons"), "US tsp", "0.00492892159375"),
    unit(trNoop("US tablespoons"), "US tbsp", "0.01478676478125"),
    unit(trNoop("US fluid ounces"), "US fl oz", "0.0295735295625"),
    unit(trNoop("US cups"), "US cup", "0.2365882365"),
    unit(trNoop("Metric cups"), "metric cup", "0.25"),
    unit(trNoop("US pints"), "US pt", "0.473176473"),
    unit(trNoop("US quarts"), "US qt", "0.946352946"),
    unit(trNoop("Imperial fluid ounces"), "imp fl oz", "0.0284130625"),
    unit(trNoop("Imperial pints"), "imp pt", "0.56826125"),
    unit(trNoop("Imperial gallons"), "imp gal", "4.54609"),
};

const Category kCategories[] = {
    {trNoop("Data Storage"), kData},
    {trNoop("Speed"), kSpeed},
    {trNoop("Angle"), kAngle},
    {trNoop("Area"), kArea},
    {trNoop("Energy"), kEnergy},
    {trNoop("Force"), kForce},
    {trNoop("Frequency"), kFrequency},
    {trNoop("Length"), kLength},
    {trNoop("Mass"), kMass},
    {trNoop("Power"), kPower},
    {trNoop("Pressure"), kPressure},
    {trNoop("Temperature"), kTemperature},
    {trNoop("Time"), kTime},
    {trNoop("Volume"), kVolume},
};

} // namespace

std::span<const Category> categories()
{
    return kCategories;
}

Decimal convert(const Decimal& value, const Unit& from, const Unit& to)
{
    if (&from == &to)
        return value;

    // Compose the ratios and offsets before division. For example, -40 °C is exactly -40 °F.
    const Decimal numerator = from.numerator * to.denominator;
    const Decimal denominator = from.denominator * to.numerator;
    const Decimal offset = from.offset * numerator - to.offset * denominator;
    const int digits = std::max(Decimal::Precision,
                                int(value.coefficient().digitCount() + numerator.coefficient().digitCount()));
    const Decimal scaled = Decimal::multiply(value, numerator, digits);
    return Decimal::divide(Decimal::add(scaled, offset, digits), denominator, digits);
}

} // namespace units
