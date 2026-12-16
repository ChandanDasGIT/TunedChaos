#pragma once

#include <cstdint>
#include <string>
#include <vector>

// The media buttons under the app's preview when its taskbar icon is hovered
// (Windows): Previous, Play or Pause, Next.
struct TaskbarButton
{
    enum Action { Previous, PlayPause, Next };
    Action action = PlayPause;
    char32_t glyph = 0; // in the app's icon font (Font Awesome 6 Free Solid)
    std::string tooltip;
    bool enabled = true;
};

namespace TaskbarButtons {

std::vector<TaskbarButton> buttons(bool playing, bool hasTrack);
// The icons' colour (0xRRGGBB): dark on a light taskbar, else white
uint32_t iconColor(bool lightTaskbar);

} // namespace TaskbarButtons
