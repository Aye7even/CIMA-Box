#include "osc.h"

#include <mutex>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {

// OSC strings end with a zero and are padded with zeros to a multiple of four bytes.
void oscString(std::string& out, const std::string& s) {
    out += s;
    out.append(4 - s.size() % 4, '\0');
}

}  // namespace

std::string clipUtf8(const std::string& s, size_t maxChars) {
    size_t chars = 0, i = 0;
    while (i < s.size()) {
        if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80 && chars++ == maxChars) break;  // start of a character
        ++i;
    }
    return s.substr(0, i);
}

namespace {
size_t utf8Chars(const std::string& s) {
    size_t n = 0;
    for (unsigned char c : s) n += (c & 0xC0) != 0x80;
    return n;
}
// One tidy line: no line breaks or doubled spaces, nothing at the ends.
std::string oneLine(const std::string& s) {
    std::string o;
    for (char c : s) {
        const bool space = c == ' ' || c == '\n' || c == '\r' || c == '\t';
        if (space && (o.empty() || o.back() == ' ')) continue;
        o += space ? ' ' : c;
    }
    while (!o.empty() && o.back() == ' ') o.pop_back();
    return o;
}
std::string shortened(const std::string& s, size_t maxChars) {  // with "..." when cut
    if (utf8Chars(s) <= maxChars) return s;
    if (maxChars < 2) return std::string();
    std::string cut = clipUtf8(s, maxChars - 1);
    while (!cut.empty() && cut.back() == ' ') cut.pop_back();
    return cut + "\xE2\x80\xA6";
}
}  // namespace

std::string chatboxPair(const std::string& topIn, const std::string& underIn, size_t maxChars) {
    const std::string top = oneLine(topIn), under = oneLine(underIn);
    if (top.empty()) return shortened(under, maxChars);
    if (under.empty() || under == top) return shortened(top, maxChars);
    const size_t topN = utf8Chars(top);
    if (topN >= maxChars) return shortened(top, maxChars);
    const size_t room = maxChars - topN;  // for: line break, "(", the words, ")"
    if (room < 3 + 12) return top;       // a few letters in brackets would only be clutter
    return top + "\n(" + shortened(under, room - 3) + ")";
}

namespace {
std::mutex gStyleMutex;
ChatboxStyle gStyle;
}  // namespace

void setChatboxStyle(const ChatboxStyle& style) {
    std::lock_guard<std::mutex> lk(gStyleMutex);
    gStyle = style;
}
ChatboxStyle chatboxStyle() {
    std::lock_guard<std::mutex> lk(gStyleMutex);
    return gStyle;
}
std::string chatboxWrap(const std::string& text, const std::string& before, const std::string& after) {
    return (before.empty() ? std::string() : before + " ") + text + (after.empty() ? std::string() : " " + after);
}
size_t chatboxRoom(const std::string& before, const std::string& after) {
    const size_t taken = (before.empty() ? 0 : utf8Chars(before) + 1) + (after.empty() ? 0 : utf8Chars(after) + 1);
    return taken + 24 > OscOut::kChatboxChars ? 24 : OscOut::kChatboxChars - taken;  // (always room for a few words)
}
size_t chatboxRoom() {
    const ChatboxStyle s = chatboxStyle();
    return chatboxRoom(s.before, s.after);
}
std::string chatboxNext(std::string& rest) {
    const ChatboxStyle s = chatboxStyle();
    std::string page = chatboxPage(rest, chatboxRoom(s.before, s.after));
    if (s.cut) rest.clear();
    return page;
}

std::string chatboxCustom(std::string format, const std::string& said, const std::string& spoken, const std::string& language) {
    auto fill = [&](const std::string& mark, const std::string& with) {
        for (size_t at = format.find(mark); at != std::string::npos; at = format.find(mark, at + with.size()))
            format.replace(at, mark.size(), with);
    };
    fill("{said}", said);
    fill("{spoken}", spoken);
    fill("{language}", language);
    return format;
}

std::string chatboxPage(std::string& rest, size_t maxChars) {
    std::string page;
    if (utf8Chars(rest) <= maxChars) {
        page.swap(rest);
        return page;
    }
    page = clipUtf8(rest, maxChars - 1);
    const size_t gap = page.find_last_of(" \n");
    if (gap != std::string::npos && gap > page.size() / 2) page.resize(gap);  // between words, when that isn't far back
    rest.erase(0, page.size());
    rest.erase(0, rest.find_first_not_of(" \n"));
    return page + "\xE2\x80\xA6";
}

std::string oscChatboxPacket(const std::string& text, bool sound) {
    std::string p;
    oscString(p, "/chatbox/input");
    oscString(p, sound ? ",sTT" : ",sTF");  // string, true (send now, don't open the keyboard), then the notification sound or not
    oscString(p, text);
    return p;
}

OscOut::OscOut() {
#ifdef _WIN32
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);
#endif
    sock_ = intptr_t(socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP));
}

OscOut::~OscOut() {
#ifdef _WIN32
    if (sock_ != intptr_t(INVALID_SOCKET)) closesocket(SOCKET(sock_));
    WSACleanup();
#else
    if (sock_ >= 0) close(int(sock_));
#endif
}

bool OscOut::chatbox(const std::string& text) {
    const ChatboxStyle s = chatboxStyle();
    return send(oscChatboxPacket(clipUtf8(chatboxWrap(text, s.before, s.after), kChatboxChars), s.sound));
}

bool OscOut::clear() { return send(oscChatboxPacket(std::string(), false)); }

bool OscOut::typing(bool on) {
    std::string p;
    oscString(p, "/chatbox/typing");
    oscString(p, on ? ",T" : ",F");
    return send(p);
}

bool OscOut::send(const std::string& packet) {
#ifdef _WIN32
    if (sock_ == intptr_t(INVALID_SOCKET)) return false;
#else
    if (sock_ < 0) return false;
#endif
    const int port = chatboxStyle().port;
    sockaddr_in to = {};
    to.sin_family = AF_INET;
    to.sin_port = htons(static_cast<unsigned short>(port > 0 && port < 65536 ? port : kVrchatPort));
    to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
#ifdef _WIN32
    return sendto(SOCKET(sock_), packet.data(), int(packet.size()), 0, reinterpret_cast<const sockaddr*>(&to), int(sizeof(to))) >= 0;
#else
    return sendto(int(sock_), packet.data(), packet.size(), 0, reinterpret_cast<const sockaddr*>(&to), sizeof(to)) >= 0;
#endif
}
