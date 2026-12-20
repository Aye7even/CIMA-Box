// The pictures for "how do I get this key?", built into the program (see tools/guide).
#pragma once
#include <cstdint>
#include <vector>

int guidePicCount();
// A provider's logo (ProviderLogo in app.h; `small`: the size for lists) as RGBA pixels.
bool decodeProviderLogo(int logo, bool little, std::vector<uint8_t>& rgba, int& width, int& height);
// The picture as RGBA pixels. False if it couldn't be read.
bool decodeGuidePic(int index, std::vector<uint8_t>& rgba, int& width, int& height);
// A JPEG or PNG file's bytes as RGBA (big pictures are scaled down). False if it isn't one.
bool decodePicture(const std::vector<uint8_t>& bytes, std::vector<uint8_t>& rgba, int& width, int& height);
// A GIF file's frames as RGBA, one after the other in `rgba`, and how long each shows (ms). Scaled down
// until all of it fits in `budgetBytes`. False if it isn't a GIF or is too big.
bool decodeAnimation(const std::vector<uint8_t>& bytes, std::vector<uint8_t>& rgba, std::vector<int>& delaysMs, int& width, int& height, size_t budgetBytes);
