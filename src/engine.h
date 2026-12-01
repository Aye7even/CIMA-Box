// The llama.cpp engine: getting it, and running one of its programs hidden.
//
// Local translation (localai.h) and Qwen3-TTS (qwen.h) both run a model through llama.cpp's own
// server. These are the parts they share: downloading a release of the engine from llama.cpp's
// official releases on GitHub, starting it without a window so that it can never outlive CIMA Box,
// and asking it and Windows about the graphics card. Defined in localai.cpp.
#pragma once
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#ifndef _WIN32
#include <sys/types.h>
#endif

// A program started by spawn().
struct Proc {
#ifdef _WIN32
    void* process = nullptr;  // (HANDLEs)
    void* job = nullptr;
#else
    pid_t pid = -1;
#endif
};
// Starts `exe` hidden, in `cwd`, everything it prints going to `logFile`. It ends when CIMA Box does.
bool spawn(const std::filesystem::path& exe, const std::vector<std::string>& args, const std::filesystem::path& cwd,
           const std::filesystem::path& logFile, Proc& p);
bool alive(const Proc& p);
bool waitExit(Proc& p, int ms, int& code);
void endProc(Proc& p);

// Downloads `url` to `file`, going on from what is already there. `size`: how big it should be
// (0 = unknown). "" when it's all there; otherwise why not ("cancelled" when stopped).
std::string fetchFile(const std::string& url, const std::filesystem::path& file, uint64_t size, std::atomic<bool>& cancel,
                      const std::function<void(uint64_t)>& progress);

// The engine of llama.cpp's release `tag`, downloaded and unpacked into `into` (emptied first).
// `nvidia`: NVIDIA's own build and the NVIDIA libraries it needs, instead of the standard one.
// `scratch`: a folder for the download while it runs. "" when it's there; otherwise why not.
std::string installEngine(const std::string& tag, const std::filesystem::path& scratch, const std::filesystem::path& into, bool nvidia,
                          std::atomic<bool>& cancel, const std::function<void(uint64_t done, uint64_t total)>& progress);
// The server program of an engine installed in `dir` (empty when there's none, or it isn't whole).
std::filesystem::path engineServer(const std::filesystem::path& dir);

// The graphics device to tell the engine to use, on a PC with more than one ("" = its own choice).
// `prefer`: the card's name as Windows gives it. `name`, `totalMb`, `freeMb`: the card it will run on,
// as the engine sees it (empty and 0 when it listed none).
std::string engineDevice(const std::filesystem::path& exe, const std::filesystem::path& scratch, const std::string& prefer, std::string& name,
                         long& totalMb, long& freeMb);
// Ends every engine process whose program is somewhere under `under` (the app's own folder), whoever started it:
// the ones this run started, and any left behind by an earlier one. Returns how many were ended.
int endEnginesUnder(const std::filesystem::path& under);
// Graphics memory in use on the whole card, and by one engine, in MB as Windows counts it (-1 = unknown).
long cardInUseMb();
long engineOnCardMb(const Proc& p);
