// Sends text to VRChat's chatbox over OSC (UDP on this computer).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

// The raw "/chatbox/input" message: text, show immediately, with or without VRChat's notification sound.
std::string oscChatboxPacket(const std::string& text, bool sound = false);

// How messages to the chatbox are written and sent (Extra features > VRChat chatbox). Set from the settings,
// and read by everything that sends to the chatbox.
struct ChatboxStyle {
    bool sound = false;         // VRChat's notification sound with each message
    std::string before, after;  // put at the start and at the end of every message
    bool cut = false;           // a line too long for one message: only its first part (else it goes in parts)
    int partMs = 4000;          // in parts: how long each part stays up
    int port = 9000;            // VRChat's OSC input port
};
void setChatboxStyle(const ChatboxStyle& style);
ChatboxStyle chatboxStyle();
// A message with what goes before and after it, and how many of VRChat's 144 characters that leaves for the words.
std::string chatboxWrap(const std::string& text, const std::string& before, const std::string& after);
size_t chatboxRoom(const std::string& before, const std::string& after);
size_t chatboxRoom();  // with the style that is set

// At most `maxChars` characters, never cutting a UTF-8 character in half.
std::string clipUtf8(const std::string& s, size_t maxChars);

// The chatbox text for "both": the line people should read on top, the other one underneath in
// brackets, like a subtitle with its original:
//     こんにちは、元気？
//     (Hey, how are you?)
// VRChat shows 144 characters. When both don't fit, the line underneath is shortened ("...") or
// left out; the top line is only shortened when it alone is too long.
std::string chatboxPair(const std::string& top, const std::string& under, size_t maxChars = 144);

// The chatbox text for "My own": the person's layout, with {said} and {spoken} filled in.
// {language} is the language it was spoken in ("" when nothing was translated).
std::string chatboxCustom(std::string format, const std::string& said, const std::string& spoken, const std::string& language = std::string());

// Takes the next message off the front of `rest`: all of it when it fits VRChat's 144 characters,
// else as much as fits, cut between words, with "…" (the remainder stays in `rest` for the next message).
std::string chatboxPage(std::string& rest, size_t maxChars = 144);
// The same, the way the style says: in the room the style leaves, and with the rest dropped when lines are cut short.
std::string chatboxNext(std::string& rest);

class OscOut {
public:
    static constexpr int kVrchatPort = 9000;    // VRChat's default OSC input port
    static constexpr size_t kChatboxChars = 144;  // VRChat's chatbox limit

    OscOut();
    ~OscOut();
    OscOut(const OscOut&) = delete;
    OscOut& operator=(const OscOut&) = delete;

    // Sends a message the way the style says (what goes before and after it, the sound, the port).
    bool chatbox(const std::string& text);
    bool clear();           // takes the message down
    bool typing(bool on);   // the typing dots above the avatar

private:
    bool send(const std::string& packet);
    intptr_t sock_ = -1;
};
