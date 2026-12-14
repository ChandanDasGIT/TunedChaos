#pragma once

#include <cstdint>
#include <string>
#include <vector>

// A colour theme: the background and accent colours, for dark and light mode
// (0xRRGGBB). The "cover" theme also takes the playing song's cover colour.
struct ColorTheme
{
    std::string id;
    std::string name;
    uint32_t darkBackground;
    uint32_t lightBackground;
    uint32_t darkAccent;
    uint32_t lightAccent;
    bool followsCover = false;
};

namespace Appearance {

constexpr const char *DefaultColorTheme = "cover";

const std::vector<ColorTheme> &colorThemes();
// The theme with this id; an unknown id gives the default one.
const ColorTheme &colorTheme(const std::string &id);
// How strongly the background takes the cover's colour under this theme.
double coverTint(const std::string &themeId, double strength);

} // namespace Appearance
