// Checks OmniVoice the way the app runs it, without the app: says each line of a file, writes the sound next to the
// file, and has the hearing model write down what it said, so the two can be compared.
//
//   cmake --build build --config Release --target cima_omni
//   cima_omni <omnivoice folder> <voices folder> <hear folder> <lines file: one "language|words" per line> [passes] [long]
//
// The voice is the one marked in use in the voices folder (in-use.txt), or the one that comes with OmniVoice.
// With CIMA_TEST_IDS set, the numbers each line is turned into are printed too (to compare with the makers' cutter).
// With CIMA_TEST_HEAR_MANY set, the hearing model with more languages writes down what was said.
#include "chatter.h"
#include "hear.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>

static std::string wavOf(const std::vector<int16_t>& pcm, int rate) {
    const uint32_t bytes = uint32_t(pcm.size() * 2);
    std::string w = "RIFF";
    auto u32 = [&](uint32_t v) { w.append(reinterpret_cast<const char*>(&v), 4); };
    auto u16 = [&](uint16_t v) { w.append(reinterpret_cast<const char*>(&v), 2); };
    u32(36 + bytes);
    w += "WAVEfmt ";
    u32(16); u16(1); u16(1); u32(uint32_t(rate)); u32(uint32_t(rate) * 2); u16(2); u16(16);
    w += "data";
    u32(bytes);
    w.append(reinterpret_cast<const char*>(pcm.data()), bytes);
    return w;
}

// CIMA_TEST_RATE: the sound files are written at this rate (the model gives 24000).
static const int kOutRate = std::getenv("CIMA_TEST_RATE") ? std::atoi(std::getenv("CIMA_TEST_RATE")) : 16000;

int main(int argc, char** argv) {
    if (argc < 5) {
        std::puts("cima_omni <omnivoice folder> <voices folder> <hear folder> <lines file> [passes]");
        return 2;
    }
    const auto log = [](const std::string& line) { std::cout << line << std::endl; };
    Hear hear(std::filesystem::u8path(argv[3]), log);
    hear.use = true;
    if (std::getenv("CIMA_TEST_HEAR_CARD")) { hear.model = kHearMany; hear.onCard = true; }  // Many languages on the graphics card
    if (std::getenv("CIMA_TEST_HEAR_MANY")) hear.model = kHearMany;  // the hearing model with more languages, to check those
    setHearEngine(&hear);
    Chatter omni(std::filesystem::u8path(argv[1]), std::filesystem::u8path(argv[2]), log);
    omni.use = true;
    // passes, and "long" as a sixth word for ten seconds of the recording instead of five
    omni.setQuality(argc > 5 ? std::atoi(argv[5]) : 12, argc > 6 && std::string(argv[6]) == "long");
    if (!omni.ready()) {
        std::puts("OmniVoice isn't in that folder (or not all of it).");
        return 1;
    }
    std::ifstream in(std::filesystem::u8path(argv[4]));
    std::string line;
    int failed = 0;
    for (int n = 0; std::getline(in, line); ++n) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t bar = line.find('|');
        if (bar == std::string::npos) continue;
        std::vector<int16_t> pcm;
        std::string err;
        const auto t0 = std::chrono::steady_clock::now();
        const bool ok = omni.say(line.substr(bar + 1), line.substr(0, bar), kOutRate, pcm, err);
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const std::string file = std::string(argv[4]) + "." + std::to_string(n) + ".wav";
        if (ok) std::ofstream(std::filesystem::u8path(file), std::ios::binary) << wavOf(pcm, kOutRate);
        else ++failed;
        char b[96];
        std::snprintf(b, sizeof(b), "%.1f s of speech in %.1f s", double(pcm.size()) / double(kOutRate), took);
        std::cout << "[" << line.substr(0, bar) << "] " << (ok ? std::string(b) + ", heard back as: " + hear.transcribeFile(std::filesystem::u8path(file), line.substr(0, bar)) : "FAILED: " + err)
                  << std::endl;
    }
    return failed ? 1 : 0;
}
