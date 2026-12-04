#include "text.h"

#include <cctype>
#include <algorithm>

namespace nano_edr {

namespace {

char ToLowerChar(char c) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
}

}  // namespace


bool EqualsIgnoreCase(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) {
        return false;
    }
    return std::ranges::equal(a, b, [](char x, char y) {
        return ToLowerChar(x) == ToLowerChar(y);
    });
}


bool ContainsIgnoreCase(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) {
        return true;
    }
    if (needle.size() > haystack.size()) {
        return false;
    }
    auto result = std::ranges::search(haystack, needle, [](char x, char y) {
        return ToLowerChar(x) == ToLowerChar(y);
    });
    return !result.empty();
}


bool EndsWithIgnoreCase(const std::string& s, const std::string& suffix) {
    if (suffix.size() > s.size()) {
        return false;
    }
    return std::equal(suffix.rbegin(), suffix.rend(), s.rbegin(), [](char x, char y) {
        return ToLowerChar(x) == ToLowerChar(y);});
}

}  // namespace nano_edr