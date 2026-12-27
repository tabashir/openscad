#include "core/customizer/ParameterObject.h"

#include <boost/optional.hpp>
#include <catch2/catch_all.hpp>
#include <cmath>
#include <limits>
#include <locale>
#include <string>
#include <vector>

#include "utils/scope_guard.hpp"

namespace {

VectorParameter make_vector(const std::vector<double>& value)
{
  return {"v", "", "", value, boost::none, boost::none, boost::none};
}

std::string encode(const std::vector<double>& value)
{
  return make_vector(value).exportValue().data();
}

// A decimal comma and digit grouping, as used by the number format of many system locales.
struct DecimalComma : std::numpunct<char> {
  char do_decimal_point() const override { return ','; }
  char do_thousands_sep() const override { return '.'; }
  std::string do_grouping() const override { return "\3"; }
};

}  // namespace

TEST_CASE("Vector parameters are exported with as many digits as they need", "[customizer]")
{
  CHECK(encode({1, -2, 0}) == "[1, -2, 0]");
  CHECK(encode({0.1, 0.57, -2.25}) == "[0.1, 0.57, -2.25]");
  CHECK(encode({123456.75, 1234567}) == "[123456.75, 1234567]");
  CHECK(encode({0.1 + 0.2}) == "[0.30000000000000004]");
  CHECK(encode({1e-9, -1.5e30}) == "[1e-9, -1.5e+30]");
}

TEST_CASE("Exported vector parameters can be imported without loss", "[customizer]")
{
  using limits = std::numeric_limits<double>;
  const double value =
    GENERATE(0.0, -0.0, 0.1, 0.1 + 0.2, 1.0 / 3, -123456.75, 123456789.125, 1e-7, 1e21, 1e22, -1e-300,
             limits::min(), limits::denorm_min(), limits::max(), limits::lowest(), limits::epsilon());
  CAPTURE(value);
  const auto encoded = make_vector({value, 1, value}).exportValue();
  CAPTURE(encoded.data());

  VectorParameter imported = make_vector({5, 5, 5});
  REQUIRE(imported.importValue(encoded, true));
  CHECK(imported.value == std::vector<double>{value, 1, value});
  CHECK(std::signbit(imported.value[0]) == std::signbit(value));
}

TEST_CASE("Exported vector parameters don't depend on the global C++ locale", "[customizer]")
{
  const std::locale comma_locale(std::locale::classic(), new DecimalComma);
  const std::locale previous = std::locale::global(comma_locale);
  auto restore = sg::make_scope_guard([&]() { std::locale::global(previous); });

  CHECK(encode({1234.5, 0.25}) == "[1234.5, 0.25]");
}
