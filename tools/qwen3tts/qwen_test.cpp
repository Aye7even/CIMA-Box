// Checks Qwen3-TTS the way the app runs it, without the app: says each line of a file, writes the sound next
// to the file, and has the hearing model write down what it said, so the two can be compared.
//
//   cmake --build build --config Release --target cima_qwen
//   cima_qwen <qwen folder> <voices folder> <hear folder> <lines file: one "language|words" per line> <model id> [processor]
//
// The qwen folder holds the engine and the model files as the app downloads them; what is missing is downloaded first. The voice is the one marked
// in use in the voices folder (in-use.txt); without one the model speaks in its own voice.
// With CIMA_TEST_HEAR_CARD set, the hearing model on the graphics card writes down what was said.
#include "hear.h"
#include "qwen.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>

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

int main(int argc, char** argv) {
    if (argc < 6) {
        std::puts("cima_qwen <qwen folder> <voices folder> <hear folder> <lines file> <model id> [processor]");
        return 2;
    }
    const auto log = [](const std::string& line) { std::cout << line << std::endl; };
    Hear hear(std::filesystem::u8path(argv[3]), log);
    hear.use = true;
    if (std::getenv("CIMA_TEST_HEAR_CARD")) { hear.model = kHearMany; hear.onCard = true; }
    setHearEngine(&hear);
    QwenVoice qwen(std::filesystem::u8path(argv[1]), std::filesystem::u8path(argv[2]), log);
    // CIMA_TEST_TUNE=<folder>: a training folder is written there first. CIMA_TEST_ADD=<folder>: the trained model
    // in that folder is added first (then say it with the model id "added:<its name>").
    for (const char* step : {"CIMA_TEST_TUNE", "CIMA_TEST_ADD"}) {
        const char* folder = std::getenv(step);
        if (!folder) continue;
        if (std::string(step) == "CIMA_TEST_TUNE") qwen.writeTraining(std::filesystem::u8path(folder), QwenTune());
        else qwen.addModel(std::filesystem::u8path(folder));
        do std::this_thread::sleep_for(std::chrono::milliseconds(200)); while (qwen.state().tuneBusy);
        std::printf("%s: %s\n", qwen.state().tuneFailed ? "FAILED" : "done", qwen.state().tuneNote.c_str());
        for (const QwenModelState& m : qwen.state().added) std::printf("added model: %s\n", m.id.c_str());
    }
    qwen.want(argv[5], !(argc > 6 && std::string(argv[6]) == "processor"));
    qwen.use = true;
    if (!qwen.ready()) {
        // Whatever is missing is downloaded the way the app does it (the engine from llama.cpp's releases, the model
        // files from CIMA Box's newest release).
        std::puts("Not all of it is in that folder: downloading what is missing.");
        qwen.download(argv[5]);
        for (int waited = 0; waited < 1800 && !qwen.ready(); ++waited) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            for (const QwenModelState& m : qwen.state().models)
                if (m.id == argv[5] && m.stage == kQwenNone && !m.error.empty()) {
                    std::printf("The download failed: %s\n", m.error.c_str());
                    return 1;
                }
        }
        if (!qwen.ready()) return 1;
    }
    std::ifstream in(std::filesystem::u8path(argv[4]));
    std::string line;
    int failed = 0;
    for (int n = 0; std::getline(in, line); ++n) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t bar = line.find('|');
        if (bar == std::string::npos) continue;
        const std::string lang = line.substr(0, bar), words = line.substr(bar + 1);
        std::vector<int16_t> pcm;
        std::string err;
        const auto t0 = std::chrono::steady_clock::now();
        double firstAt = -1;
        const bool ok = qwen.say(words, lang, 16000, [&](const char* p, size_t bytes) {
            if (firstAt < 0) firstAt = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            const size_t had = pcm.size();
            pcm.resize(had + bytes / 2);
            std::memcpy(pcm.data() + had, p, bytes / 2 * 2);
        }, err);
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        if (!ok) {
            std::printf("[%s] FAILED: %s\n", lang.c_str(), err.c_str());
            ++failed;
            continue;
        }
        std::ofstream(std::string(argv[4]) + "." + std::to_string(n) + "." + lang + ".wav", std::ios::binary) << wavOf(pcm, 16000);
        std::string heard, as, hearErr;
        hear.transcribe(pcm, QwenVoice::speaks(lang) ? lang : "", heard, as, hearErr);
        std::printf("[%s] %.1f s of speech in %.2f s, first sound %.2f s\n   asked: %s\n   heard: %s\n", lang.c_str(), double(pcm.size()) / 16000.0, took,
                    firstAt, words.c_str(), heard.empty() ? hearErr.c_str() : heard.c_str());
        std::fflush(stdout);
    }
    const QwenState st = qwen.state();
    std::this_thread::sleep_for(std::chrono::seconds(6));  // (the card's memory is read every few seconds)
    std::printf("loaded: %s, %s%s, graphics memory %ld MB\n", st.loaded.c_str(), st.onCard ? "on " : "on the processor", st.device.c_str(), qwen.state().cardMb);
    return failed ? 1 : 0;
}
