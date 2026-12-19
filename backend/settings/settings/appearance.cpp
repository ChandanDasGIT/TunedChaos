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

double glassClearness(double clearness)
{
    return std::clamp(clearness, 0.0, 1.0);
}

double glassFrost(double frost)
{
    return std::clamp(frost, 0.0, 1.0);
}

GlassLook glassLook(const std::string &modeId, double clearness, double frost)
{
    if (glassMode(modeId).id == "liquid") {
        // What scrolls under the bars shows through, softly blurred and a little
        // more colourful; the edges bend it. Clearness is how much shows through
        // the bars' and panels' colour: 0 none, 1 all.
        // Frost: blurred, milky and grainy; none of it at 0 (sharp, read at full size).
        const double clear = glassClearness(clearness);
        const double frosted = glassFrost(frost);
        GlassLook look;
        look.on = true;
        look.throughBars = true;
        look.blur = 2.4 * frosted;
        look.pictureScale = frosted > 0 ? 0.5 : 1;
        look.refraction = 1;
        look.saturation = 0.6;
        look.outline = 0.35;
        look.barTint = 1 - clear;
        look.panelTint = 1 - clear;
        look.haze = 0.45 * frosted;
        look.grain = 0.16 * frosted;
        look.clearnessSlider = true;
        look.frostSlider = true;
        return look;
    }
    return {};
}

} // namespace Appearance
