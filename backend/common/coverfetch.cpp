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

HttpResponse CoverFetch::get(const std::string &url, long timeoutMs)
{
    HttpResponse response = HttpClient::get(url, {}, timeoutMs);
    if (!response.ok() || !isWebp(response.body))
        return response;
    const std::string id = ytimgVideoId(url);
    if (id.empty())
        return response;
    // 1280x720 without black bars; some older videos lack it: then 320x180, there for every video
    for (const char *name : {"hq720", "mqdefault"}) {
        HttpResponse jpeg = HttpClient::get("https://i.ytimg.com/vi/" + id + "/" + name + ".jpg", {}, timeoutMs);
        if (jpeg.ok())
            return jpeg;
    }
    return response;
}
