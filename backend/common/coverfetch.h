#pragma once

#include "backend/network/httpclient/httpclient.h"

#include <string>

// Downloads an online cover. YouTube sends some thumbnails (those of songs read
// from playlist links) as WebP, which the app's image readers can't open: for
// those it gets the same video's JPEG thumbnail instead.
class CoverFetch
{
public:
    static HttpResponse get(const std::string &url, long timeoutMs);
};
