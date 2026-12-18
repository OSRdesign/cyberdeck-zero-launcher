/*
 * SPDX-License-Identifier: MIT
 *
 * The launcher's colour theme setting (see theme_mode_model.hpp).
 */

#include "theme_mode_model.hpp"

namespace theme_mode {

bool valid(int id)
{
    return id >= kDark && id < kCount;
}

int parse_mode(const std::string &text)
{
    const std::string::size_type first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return kDark;
    const std::string::size_type last = text.find_last_not_of(" \t\r\n");
    const std::string value = text.substr(first, last - first + 1);
    if (value.size() != 1 || value[0] < '0' || value[0] > '9') return kDark;
    const int id = value[0] - '0';
    return valid(id) ? id : kDark;
}

} // namespace theme_mode
