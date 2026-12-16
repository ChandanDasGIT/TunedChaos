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

// What the panels draw for a glass mode and its strength (0..1).
struct GlassLook
{
    bool backdrop = false; // the playing song's cover behind the panels
    double blur = 0;       // of what shows through a panel
    double refraction = 0; // a panel's edges bend what is behind them
    double rim = 0;        // light along a panel's edges
    double tint = 1;       // how much the cover-coloured background covers the cover
    bool liquidSlider = false; // the strength slider applies
};

namespace Appearance {

constexpr const char *DefaultColorTheme = "cover";
constexpr const char *DefaultGlassMode = "off";
constexpr double DefaultGlassAmount = 0.6;

const std::vector<ColorTheme> &colorThemes();
// The theme with this id; an unknown id gives the default one.
const ColorTheme &colorTheme(const std::string &id);
// How strongly the background takes the cover's colour under this theme.
double coverTint(const std::string &themeId, double strength);

const std::vector<GlassMode> &glassModes();
// The mode with this id; an unknown id gives "off".
const GlassMode &glassMode(const std::string &id);
// The strength slider's value, kept within 0..1.
double glassAmount(double amount);
GlassLook glassLook(const std::string &modeId, double liquidAmount);

} // namespace Appearance
