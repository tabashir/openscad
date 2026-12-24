#pragma once

#include <boost/property_tree/ptree.hpp>
#include <map>
#include <string>
#include <vector>

#include "core/str_utf8_wrapper.h"

// Encoded parameter values by parameter name.
using ParameterValues = std::map<std::string, boost::property_tree::ptree>;

class ParameterSet : public ParameterValues
{
public:
  [[nodiscard]] const std::string& name() const { return _name; }
  // Normalised here rather than at the call sites, so that a name is in NFC no
  // matter whether it came from a parameter set file or from the customizer.
  void setName(const std::string& name) { _name = normalize_utf8_nfc(name); }

  // The values to go back to when changes to the set are undone: those last read
  // from or written to a parameter set file, or those the set was created with.
  [[nodiscard]] const ParameterValues& baseline() const { return _baseline; }
  void setBaseline() { _baseline = *this; }
  void revertToBaseline() { ParameterValues::operator=(_baseline); }

private:
  std::string _name;
  ParameterValues _baseline;
};

class ParameterSets : public std::vector<ParameterSet>
{
public:
  bool readFile(const std::string& filename);
  // Returns false if the file could not be written.
  bool writeFile(const std::string& filename) const;
  static void removeFile(const std::string& filename);
};
