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

// A glass effect for the panels: "off" or "liquid".
struct GlassMode
{
    std::string id;
    std::string name;
};

// What the glass draws for a glass mode, how clear and how frosted it is set (0..1).
struct GlassLook
{
    bool on = false;
    bool throughBars = false; // content runs on under the bars and headers, which show it
    double blur = 0;          // of what shows through the bars and headers
    double pictureScale = 1;  // the size what shows through is read at (smaller when blurred anyway)
    double refraction = 0;    // the edges bend what is behind them
    double saturation = 0;    // what shows through is this much more colourful
    double outline = 0;       // a thin bright line along the bars' edges
    double barTint = 1;       // how much the bars' colour covers what shows through
    double panelTint = 1;     // the same for the panels (phone size)
    double haze = 0;          // frost: a milky white over what shows through
    double grain = 0;         // frost: a fine grain over it
    bool clearnessSlider = false; // the clearness slider applies
    bool frostSlider = false;     // the frost slider applies
};

namespace Appearance {

constexpr const char *DefaultColorTheme = "cover";
constexpr const char *DefaultGlassMode = "off";
constexpr double DefaultGlassClearness = 0.6;
constexpr double DefaultGlassFrost = 0.5;

const std::vector<ColorTheme> &colorThemes();
// The theme with this id; an unknown id gives the default one.
const ColorTheme &colorTheme(const std::string &id);
// How strongly the background takes the cover's colour under this theme.
double coverTint(const std::string &themeId, double strength);

const std::vector<GlassMode> &glassModes();
// The mode with this id; an unknown id gives "off".
const GlassMode &glassMode(const std::string &id);
// The clearness slider's value, kept within 0..1.
double glassClearness(double clearness);
// The frost slider's value, kept within 0..1.
double glassFrost(double frost);
GlassLook glassLook(const std::string &modeId, double clearness, double frost);

} // namespace Appearance
