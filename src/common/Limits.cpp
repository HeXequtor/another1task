#include "Limits.h"

#include <fstream>
#include <optional>
#include <regex>
#include <sstream>
#include <stdexcept>

namespace testquest {

namespace {

double toDouble(const std::string& s) {
  try {
    size_t idx = 0;
    double v = std::stod(s, &idx);
    if (idx != s.size()) throw std::runtime_error("bad number");
    return v;
  } catch (...) {
    throw std::runtime_error("Failed to parse number: " + s);
  }
}

std::optional<std::pair<double, double>> extractMinMax(
    const std::string& content,
    const std::string& key) {
  // Форма 1: "KEY": {"min": 0, "max": 63}
  {
    // допускаем любые символы кроме "}" между мини/макси.
    const std::string keyEsc = std::regex_replace(key, std::regex(R"([.^$|()\\+?*[\]{}])"), R"(\\$&)");
    const std::string num = R"(([-+]?(?:\d+(?:\.\d+)?|\.\d+)(?:[eE][-+]?\d+)?))";
    const std::string pat = "\"" + keyEsc + R"("\s*:\s*\{[^}]*?"min"\s*:\s*)" + num +
                            R"(\s*,\s*"max"\s*:\s*)" + num;
    const std::regex re(pat, std::regex::ECMAScript | std::regex::optimize);
    std::smatch m;
    if (std::regex_search(content, m, re) && m.size() == 3) {
      return std::make_pair(toDouble(m[1].str()), toDouble(m[2].str()));
    }
  }

  // Форма 2: "KEY": [min, max]
  {
    const std::string keyEsc = std::regex_replace(key, std::regex(R"([.^$|()\\+?*[\]{}])"), R"(\\$&)");
    const std::string num = R"(([-+]?(?:\d+(?:\.\d+)?|\.\d+)(?:[eE][-+]?\d+)?))";
    const std::string pat = "\"" + keyEsc + R"("\s*:\s*\[\s*)" + num + R"(\s*,\s*)" + num + R"(\s*\])";
    const std::regex re(pat, std::regex::ECMAScript | std::regex::optimize);
    std::smatch m;
    if (std::regex_search(content, m, re) && m.size() == 3) {
      return std::make_pair(toDouble(m[1].str()), toDouble(m[2].str()));
    }
  }

  return std::nullopt;
}

} // namespace

Limits loadLimitsJson(const std::string& path) {
  std::ifstream in(path);
  if (!in) {
    throw std::runtime_error("Cannot open limits file: " + path);
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  std::string content = ss.str();

  auto get = [&](const std::string& key) -> FieldLimit {
    auto mm = extractMinMax(content, key);
    if (!mm) {
      throw std::runtime_error("limits.json missing or invalid field: " + key);
    }
    FieldLimit out;
    out.min = mm->first;
    out.max = mm->second;
    if (out.min > out.max) {
      throw std::runtime_error("limits.json invalid range for key " + key);
    }
    return out;
  };

  Limits limits{
      .x = get("X"),
      .y = get("Y"),
      .v = get("V"),
      .m = get("M"),
      .s = get("S"),
      .a = get("A"),
      .p = get("P"),
  };
  return limits;
}

} // namespace testquest

