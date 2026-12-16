#include "backend/systemmedia/taskbarbuttons.h"

namespace TaskbarButtons {

std::vector<TaskbarButton> buttons(bool playing, bool hasTrack)
{
    // Play also starts the Queue when nothing is loaded yet
    return {
        {TaskbarButton::Previous, U'', "Previous", hasTrack},
        {TaskbarButton::PlayPause, playing ? U'' : U'', playing ? "Pause" : "Play", true},
        {TaskbarButton::Next, U'', "Next", hasTrack},
    };
}

uint32_t iconColor(bool lightTaskbar)
{
    return lightTaskbar ? 0x1b1b1f : 0xffffff;
}

} // namespace TaskbarButtons
