#include "backend/common/coverfetch.h"

namespace {

bool isWebp(const std::string &bytes)
{
    return bytes.size() > 12 && bytes.compare(0, 4, "RIFF") == 0 && bytes.compare(8, 4, "WEBP") == 0;
}

// "https://i.ytimg.com/vi/<id>/..." -> <id>; anything else -> ""
std::string ytimgVideoId(const std::string &url)
{
    static const std::string prefix = "https://i.ytimg.com/vi/";
    if (url.rfind(prefix, 0) != 0)
        return {};
    const size_t end = url.find('/', prefix.size());
    return end == std::string::npos ? std::string() : url.substr(prefix.size(), end - prefix.size());
}

} // namespace

HttpResponse CoverFetch::get(const std::string &url, long timeoutMs, bool large)
{
    const std::string id = ytimgVideoId(url);
    const auto video = [&](const char *name) {
        return HttpClient::get("https://i.ytimg.com/vi/" + id + "/" + name + ".jpg", {}, timeoutMs);
    };
    // The player's covers: the video's 1280x720 cover (no black bars) when it has one
    bool triedLarge = false;
    if (large && !id.empty()) {
        HttpResponse big = video("hq720");
        if (big.ok())
            return big;
        triedLarge = true;
    }

    HttpResponse response = HttpClient::get(url, {}, timeoutMs);
    if (!response.ok() || !isWebp(response.body) || id.empty())
        return response;
    // WebP: 1280x720; some older videos lack it: then 320x180, there for every video
    for (const char *name : {"hq720", "mqdefault"}) {
        if (triedLarge && std::string(name) == "hq720")
            continue;
        HttpResponse jpeg = video(name);
        if (jpeg.ok())
            return jpeg;
    }
    return response;
}
