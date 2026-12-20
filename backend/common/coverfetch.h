#pragma once

#include "backend/network/httpclient/httpclient.h"

#include <string>

// Downloads an online cover. YouTube sends some thumbnails (those of songs read
// from playlist links) as WebP, which the app's image readers can't open: for
// those it gets the same video's JPEG thumbnail instead. `large` (the player's
// covers): a YouTube video's 1280x720 cover when it has one.
class CoverFetch
{
public:
    static HttpResponse get(const std::string &url, long timeoutMs, bool large = false);
};
