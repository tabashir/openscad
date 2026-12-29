#include <boost/optional.hpp>
#include <catch2/catch_all.hpp>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/customizer/ParameterObject.h"
#include "core/customizer/ParameterSet.h"

namespace {

// A design with one parameter of each type, and its values changed by a set.
ParameterObjects make_parameters()
{
  const std::vector<EnumParameter::EnumItem> items = {{"One", 1.0}, {"Two", 2.0}, {"Also two", 2.0}};
  ParameterObjects parameters;
  parameters.push_back(std::make_unique<BoolParameter>("bool", "", "", false));
  parameters.push_back(std::make_unique<StringParameter>("string", "", "", "text", boost::none));
  parameters.push_back(
    std::make_unique<NumberParameter>("number", "", "", 0.3, boost::none, 50.0, boost::none));
  parameters.push_back(std::make_unique<VectorParameter>("vector", "", "", std::vector<double>{1, 2},
                                                         boost::none, boost::none, boost::none));
  parameters.push_back(std::make_unique<EnumParameter>("enum", "", "", 0, items));
  return parameters;
}

ParameterSet make_set(const std::vector<std::pair<std::string, std::string>>& values)
{
  ParameterSet set;
  for (const auto& [name, value] : values) {
    set[name].data() = value;
  }
  return set;
}

std::vector<std::string> names(const std::vector<ParameterDifference>& differences)
{
  std::vector<std::string> output;
  for (const auto& difference : differences) {
    output.push_back(difference.current->name());
  }
  return output;
}

using Names = std::vector<std::string>;

}  // namespace

TEST_CASE("Differences have the current and the other value, in design order", "[customizer]")
{
  const auto parameters = make_parameters();
  const auto differences = parameters.differences(make_set(
    {{"vector", "[1, 3]"}, {"string", "other"}, {"number", "4"}, {"enum", "2"}, {"bool", "true"}}));

  REQUIRE(names(differences) == Names{"bool", "string", "number", "vector", "enum"});
  CHECK(static_cast<const BoolParameter&>(*differences[0].other).value);
  CHECK(static_cast<const StringParameter&>(*differences[1].other).value == "other");
  CHECK(static_cast<const NumberParameter&>(*differences[2].other).value == 4);
  CHECK(static_cast<const VectorParameter&>(*differences[3].other).value == std::vector<double>{1, 3});
  CHECK(static_cast<const EnumParameter&>(*differences[4].other).valueIndex == 1);

  // The parameters themselves aren't changed.
  CHECK(static_cast<const NumberParameter&>(*parameters[2]).value == 0.3);
  CHECK(differences[2].current == parameters[2].get());
}

TEST_CASE("Values are compared instead of how they are written", "[customizer]")
{
  const auto parameters = make_parameters();
  CHECK(parameters
          .differences(
            make_set({{"number", "0.29999999999999999"}, {"vector", "[1.0,2e0]"}, {"enum", "1.0"}}))
          .empty());
  CHECK(names(parameters.differences(make_set({{"number", "0.30000000000000004"}}))) == Names{"number"});
  CHECK(names(parameters.differences(make_set({{"vector", "[1.0000001, 2]"}}))) == Names{"vector"});
}

TEST_CASE("Values are compared as they would be after loading the set", "[customizer]")
{
  auto parameters = make_parameters();
  parameters.importValues(make_set({{"number", "50"}, {"string", "changed"}, {"enum", "2"}}));

  // Missing values are the design default.
  CHECK(names(parameters.differences(ParameterSet())) == Names{"string", "number", "enum"});
  // Values are limited to the range of the parameter, and invalid values don't change anything.
  CHECK(names(parameters.differences(
          make_set({{"number", "99"}, {"string", "changed"}, {"enum", "7"}}))) == Names{});
  CHECK(names(parameters.differences(
          make_set({{"number", "x"}, {"string", "changed"}, {"enum", "2"}}))) == Names{});
  // Two items of a drop-down with the same value are the same for the design.
  static_cast<EnumParameter&>(*parameters[4]).valueIndex = 2;
  CHECK(names(parameters.differences(
          make_set({{"number", "50"}, {"string", "changed"}, {"enum", "2"}}))) == Names{});
}
