#include "appearance.h"

#include <algorithm>

namespace Appearance {

const std::vector<ColorTheme> &colorThemes()
{
    static const std::vector<ColorTheme> themes = {
        {"cover", "Cover art", 0x111116, 0xf3f3f7, 0x9b8cff, 0x6a55e0, true},
        {"violet", "Violet", 0x1a1530, 0xefeafc, 0x9b8cff, 0x6a55e0},
        {"ocean", "Ocean blue", 0x0f1a2b, 0xe8f1fb, 0x5fb0ff, 0x1f6fd1},
        {"forest", "Forest green", 0x102119, 0xe9f5ee, 0x5fd39a, 0x1e8a55},
        {"rose", "Rose", 0x2a1220, 0xfbecf2, 0xff7aa8, 0xc8346b},
        {"amber", "Amber", 0x2a1d0c, 0xfbf3e4, 0xffb547, 0xb86e00},
        {"graphite", "Graphite", 0x18181a, 0xf1f1f2, 0xc8c8d0, 0x4a4a55},
    };
    return themes;
}

const ColorTheme &colorTheme(const std::string &id)
{
    const auto &themes = colorThemes();
    const auto found = std::find_if(themes.begin(), themes.end(), [&](const ColorTheme &t) { return t.id == id; });
    return found != themes.end() ? *found : themes.front();
}

double coverTint(const std::string &themeId, double strength)
{
    return colorTheme(themeId).followsCover ? std::clamp(strength, 0.0, 1.0) : 0.0;
}

const std::vector<GlassMode> &glassModes()
{
    static const std::vector<GlassMode> modes = {
        {"off", "Off"},
        {"liquid", "Liquid glass"},
    };
    return modes;
}

const GlassMode &glassMode(const std::string &id)
{
    const auto &modes = glassModes();
    const auto found = std::find_if(modes.begin(), modes.end(), [&](const GlassMode &m) { return m.id == id; });
    return found != modes.end() ? *found : modes.front();
}

double glassAmount(double amount)
{
    return std::clamp(amount, 0.0, 1.0);
}

GlassLook glassLook(const std::string &modeId, double liquidAmount)
{
    if (glassMode(modeId).id == "liquid") {
        // Clear glass: a light frost, the edges bend the picture, a bright rim.
        const double amount = glassAmount(liquidAmount);
        return {true, 0.1 + 0.2 * amount, amount, 0.3 + 0.5 * amount, 0.55, true};
    }
    return {};
}

} // namespace Appearance
