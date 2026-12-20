#include "guidepics.h"

#include <algorithm>
#include <cstring>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_ONLY_GIF
#define STBI_NO_STDIO
#include "third_party/stb_image.h"

#include "guide_data.h"
#include "provider_logos.h"

// (The textures of the logos, for the window: see app.h. Here because this file is in no namespace of its own.)
uint64_t gProviderLogoTex[sizeof(kProviderLogos) / sizeof(kProviderLogos[0])][2] = {};

int guidePicCount() { return int(sizeof(kGuidePics) / sizeof(kGuidePics[0])); }

bool decodeGuidePic(int index, std::vector<uint8_t>& rgba, int& width, int& height) {
    if (index < 0 || index >= guidePicCount()) return false;
    int channels = 0;
    unsigned char* px = stbi_load_from_memory(kGuidePics[index].jpg, int(kGuidePics[index].size), &width, &height, &channels, 4);
    if (!px) return false;
    rgba.assign(px, px + size_t(width) * size_t(height) * 4);
    stbi_image_free(px);
    return true;
}

bool decodeProviderLogo(int logo, bool little, std::vector<uint8_t>& rgba, int& width, int& height) {
    if (logo < 0 || logo >= int(sizeof(kProviderLogos) / sizeof(kProviderLogos[0]))) return false;
    const ProviderLogoData& d = kProviderLogos[logo][little ? 1 : 0];
    int channels = 0;
    unsigned char* px = stbi_load_from_memory(d.png, int(d.size), &width, &height, &channels, 4);
    if (!px) return false;
    rgba.assign(px, px + size_t(width) * size_t(height) * 4);
    stbi_image_free(px);
    return true;
}

bool decodePicture(const std::vector<uint8_t>& bytes, std::vector<uint8_t>& rgba, int& width, int& height) {
    int channels = 0;
    if (bytes.empty() || bytes.size() > size_t(64) << 20) return false;
    unsigned char* px = stbi_load_from_memory(bytes.data(), int(bytes.size()), &width, &height, &channels, 4);
    if (!px) return false;
    // Big photos: every other pixel until it's at most 2560 wide, plenty for a window background.
    int step = 1;
    while (width / step > 2560 || height / step > 2560) step *= 2;
    const int w = width / step, h = height / step;
    rgba.resize(size_t(w) * size_t(h) * 4);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            std::memcpy(&rgba[(size_t(y) * size_t(w) + size_t(x)) * 4],
                        px + ((size_t(y) * size_t(step)) * size_t(width) + size_t(x) * size_t(step)) * 4, 4);
    stbi_image_free(px);
    width = w;
    height = h;
    return true;
}

bool decodeAnimation(const std::vector<uint8_t>& bytes, std::vector<uint8_t>& rgba, std::vector<int>& delaysMs, int& width, int& height, size_t budgetBytes) {
    // shortcut: the whole GIF is unpacked in memory at once (width x height x 4 x frames), so the file is held to 24 MB
    // and 16 million pixels a frame; decode frame by frame if bigger ones are wanted.
    if (bytes.size() < 6 || bytes.size() > size_t(24) << 20 || std::memcmp(bytes.data(), "GIF8", 4) != 0) return false;
    int channels = 0, count = 0, *delays = nullptr;
    if (!stbi_info_from_memory(bytes.data(), int(bytes.size()), &width, &height, &channels) || width <= 0 || height <= 0 ||
        size_t(width) * size_t(height) > size_t(16) << 20)
        return false;
    unsigned char* px = stbi_load_gif_from_memory(bytes.data(), int(bytes.size()), &delays, &width, &height, &count, &channels, 4);
    if (!px || count <= 0) {
        stbi_image_free(px);
        stbi_image_free(delays);
        return false;
    }
    count = std::min(count, 600);
    int step = 1;
    while (width / step > 1920 || height / step > 1920 ||
           size_t(width / step) * size_t(height / step) * 4 * size_t(count) > budgetBytes)
        step *= 2;
    const int w = width / step, h = height / step;
    if (w < 1 || h < 1) {
        stbi_image_free(px);
        stbi_image_free(delays);
        return false;
    }
    rgba.resize(size_t(w) * size_t(h) * 4 * size_t(count));
    delaysMs.resize(size_t(count));
    for (int f = 0; f < count; ++f) {
        const unsigned char* from = px + size_t(f) * size_t(width) * size_t(height) * 4;
        uint8_t* to = &rgba[size_t(f) * size_t(w) * size_t(h) * 4];
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                std::memcpy(to + (size_t(y) * size_t(w) + size_t(x)) * 4,
                            from + ((size_t(y) * size_t(step)) * size_t(width) + size_t(x) * size_t(step)) * 4, 4);
        const int d = delays ? delays[f] : 100;
        delaysMs[size_t(f)] = d < 20 ? 100 : d;  // 0 or next to it means "as fast as you can": browsers show those at 10 a second
    }
    stbi_image_free(px);
    stbi_image_free(delays);
    width = w;
    height = h;
    return true;
}
