#include "ui.h"
#include "bidi.h"
#include "screen.h"

#ifndef CIMA_VERSION
#define CIMA_VERSION "2.6"  // normally set by CMakeLists.txt
#endif

#include <algorithm>
#include <map>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <future>
#include <memory>

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include "emotion.h"
#include "hotkey.h"
#include "i18n.h"
#include "osc.h"
#include "changelog.h"
#include "translate.h"

void errorFixButtons(UiModel& m, UiActions& act, const std::string& e);  // (with the other pages, further down)

namespace {

// ---------------------------------------------------------------- palette

ImVec4 rgb(unsigned v, float a = 1.f) {
    return ImVec4(((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f, a);
}
// Kept calm on purpose: text that isn't pure white, panels told apart by their shade instead of
// outlines, and one accent colour used only for what is live or selected. These are the original
// look; Settings > Look can change them (applyLook), so they aren't constants.
ImVec4 kBg = rgb(0x14171E);          // window
ImVec4 kPanel = rgb(0x1C212B);       // the three stages and the status strip
ImVec4 kField = rgb(0x272D3A);       // inputs, buttons
ImVec4 kFieldHover = rgb(0x303747);
ImVec4 kFieldActive = rgb(0x394154);
ImVec4 kLine = rgb(0x2B3240);
ImVec4 kText = rgb(0xDDE2EB);
ImVec4 kMuted = rgb(0x8D98AD);
ImVec4 kLabel = kMuted;              // names of settings, above their control
ImVec4 kSignal = rgb(0xE8B05E);      // amber = live signal: meter, switches, the selected option
ImVec4 kSignalHover = rgb(0xF0C07A);
ImVec4 kSignalDown = rgb(0xCF9A48);
ImVec4 kOnSignal = rgb(0x1E1707);    // text on amber
ImVec4 kPopup = rgb(0x222834);
const ImVec4 kBusy = rgb(0x8FB2F2);
const ImVec4 kDanger = rgb(0xF08484);
ImVec4 kVoices[] = {kSignal, kBusy, rgb(0x7FD6A4), rgb(0xE59AD0)};  // speakers inside one caption
// The same person keeps the same colour across captions (Features > Same voice, same color).
const ImVec4 kPeople[] = {rgb(0x7FD6A4), rgb(0xE59AD0), rgb(0x8EC5FF), kBusy, rgb(0xB9A3FF), rgb(0xFF9E8A), rgb(0xD7E37A), rgb(0x6FD3D0),
                           rgb(0xF2C078), rgb(0xA8E6FF), rgb(0xFFB3C7), rgb(0xC3F0B0)};  // twelve, for voice fingerprints
float gPanelAlpha = 1.f;             // below 1 when a background picture shows through the panels

ImFont* gSemibold = nullptr;

void guideLink(UiModel& m, int which);

ImU32 col(const ImVec4& c) { return ImGui::GetColorU32(c); }  // applies the disabled alpha
ImVec4 mix(const ImVec4& a, const ImVec4& b, float t) {
    return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
}
float clamp01(float v) { return v < 0.f ? 0.f : v > 1.f ? 1.f : v; }
float em() { return ImGui::GetFontSize(); }

// ---------------------------------------------------------------- fonts

bool fileExists(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return bool(f);
}

// (ascent - descent) / unitsPerEm from the font file's own tables, 0 if unreadable.
// Fonts disagree on this, so it is used to give merged fonts the same letter size as the main one.
float lineHeightEm(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    auto u16 = [&](std::streamoff off) -> int {
        unsigned char b[2] = {};
        f.seekg(off);
        f.read(reinterpret_cast<char*>(b), 2);
        return f ? (b[0] << 8) | b[1] : -1;
    };
    auto u32 = [&](std::streamoff off) -> std::streamoff {
        const int hi = u16(off), lo = u16(off + 2);
        return hi < 0 || lo < 0 ? 0 : (std::streamoff(hi) << 16) | lo;
    };
    auto tagAt = [&](std::streamoff off, const char* tag) {
        char b[4] = {};
        f.seekg(off);
        f.read(b, 4);
        return f && std::memcmp(b, tag, 4) == 0;
    };
    if (!f) return 0.f;
    const std::streamoff base = tagAt(0, "ttcf") ? u32(12) : 0;  // first font of a collection
    const int tables = u16(base + 4);
    std::streamoff head = 0, hhea = 0;
    for (int i = 0; i < tables && i < 200; ++i) {
        const std::streamoff rec = base + 12 + 16 * std::streamoff(i);
        if (tagAt(rec, "head")) head = u32(rec + 8);
        else if (tagAt(rec, "hhea")) hhea = u32(rec + 8);
    }
    if (!head || !hhea) return 0.f;
    const int upem = u16(head + 18), asc = u16(hhea + 4), desc = u16(hhea + 6);
    if (upem <= 0 || asc < 0 || desc < 0) return 0.f;
    return float(int16_t(asc) - int16_t(desc)) / float(upem);
}

const float kFontRefSize = 16.0f;

// Adds the first font of the list that exists. A merged font is scaled to match `baseLineEm`.
ImFont* addFirstFont(const std::vector<std::string>& candidates, bool merge, float* lineEm, float baseLineEm = 0.f) {
    for (const std::string& path : candidates) {
        if (!fileExists(path)) continue;
        const float mine = lineHeightEm(path);
        if (lineEm) *lineEm = mine;
        ImFontConfig cfg;
        cfg.MergeMode = merge;
        cfg.SizePixels = kFontRefSize;
        if (merge && mine > 0.f && baseLineEm > 0.f) cfg.SizePixels = kFontRefSize * mine / baseLineEm;
        return ImGui::GetIO().Fonts->AddFontFromFileTTF(path.c_str(), cfg.SizePixels, &cfg);
    }
    return nullptr;
}

// System UI font, with fonts for other writing systems merged in so translated text shows up.
// Glyphs are rasterised on demand, so the big CJK fonts cost nothing until they are used.
void loadFonts() {
    using List = std::vector<std::string>;
#if defined(_WIN32)
    const char* windir = std::getenv("WINDIR");
    const std::string d = std::string(windir ? windir : "C:\\Windows") + "\\Fonts\\";
    const List regular = {d + "segoeui.ttf", d + "arial.ttf"};
    const List bold = {d + "seguisb.ttf", d + "segoeuib.ttf", d + "arialbd.ttf"};
    // Segoe UI already covers Latin, Greek, Cyrillic, Armenian, Georgian, Hebrew and Arabic letters.
    const std::vector<List> extra = {{d + "YuGothM.ttc", d + "meiryo.ttc", d + "msgothic.ttc"},
                                     {d + "malgun.ttf"},
                                     {d + "msyh.ttc", d + "simsun.ttc"},
                                     // Traditional Chinese and Cantonese: the characters the Simplified font above
                                     // doesn't have (Hong Kong ones especially) come from this one.
                                     {d + "msjh.ttc", d + "mingliub.ttc"},
                                     // Hindi, Bengali, Tamil, Telugu, Gujarati... Newer Windows 11 ships Nirmala UI as a
                                     // collection (Nirmala.ttc), older ones as Nirmala.ttf; Mangal (Hindi only) is the
                                     // font from before either. Without one of them Hindi shows as boxes.
                                     {d + "Nirmala.ttc", d + "Nirmala.ttf", d + "NirmalaS.ttf", d + "mangal.ttf"},
                                     {d + "LeelawUI.ttf"},   // Thai, Lao
                                     {d + "ebrima.ttf"},     // Amharic (Ethiopic)
                                     {d + "mmrtext.ttf"}};   // Burmese
#elif defined(__APPLE__)
    const std::string d = "/System/Library/Fonts/";
    const List regular = {d + "SFNS.ttf", d + "Helvetica.ttc", d + "Supplemental/Arial.ttf"};
    const List bold = {d + "Supplemental/Arial Bold.ttf"};
    const std::vector<List> extra = {{d + "Hiragino Sans GB.ttc"}, {d + "AppleSDGothicNeo.ttc"}, {d + "PingFang.ttc"}};
#else
    const List regular = {"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/TTF/DejaVuSans.ttf",
                          "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf"};
    const List bold = {"/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
                       "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf"};
    const std::vector<List> extra = {{"/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
                                      "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
                                      "/usr/share/fonts/opentype/noto/NotoSerifCJK-Regular.ttc"}};
#endif
    float baseEm = 0.f;
    if (!addFirstFont(regular, false, &baseEm)) {
        ImGui::GetIO().Fonts->AddFontDefault();
        return;
    }
    for (const List& e : extra) addFirstFont(e, true, nullptr, baseEm);
    float boldEm = 0.f;
    gSemibold = addFirstFont(bold, false, &boldEm);
    if (gSemibold)  // headings in Japanese, Korean, Chinese, Hindi... need the same extra fonts
        for (const List& e : extra) addFirstFont(e, true, nullptr, boldEm > 0.f ? boldEm : baseEm);
}

// ---------------------------------------------------------------- small widgets

void gap(float ems) { ImGui::Dummy(ImVec2(0, em() * ems)); }

// The visible part of a translated "Label##id".
std::string shown(const char* label) {
    const char* t = T(label);
    const char* hash = std::strstr(t, "##");
    return hash ? std::string(t, size_t(hash - t)) : std::string(t);
}

// ---------------------------------------------------------------- finding a setting
// "Find a setting" (the magnifier, or Ctrl+F) switches to the right page, then the row with that
// label scrolls into view as it is drawn and glows for a moment. Any fieldLabel, toggleRow,
// subheading or feature card can be found this way: they all call jumpAnchor() with their label.
struct JumpState {
    std::string want;      // label to scroll to (English, as written in the code)
    int framesLeft = 0;    // give up if it isn't drawn within a few frames (hidden by another choice)
    int hits = 0;
    std::string glow;      // label glowing now
    double glowUntil = 0;
};
JumpState gJump;

// Call right before drawing the row with this label. Returns true while it should glow.
bool jumpAnchor(const char* label) {
    if (!gJump.want.empty() && gJump.want == label) {
        // A page that hasn't been shown yet doesn't know how tall it is on its first frame, so the
        // scroll can't reach far down yet: keep scrolling for a few frames.
        ImGui::SetScrollHereY(0.25f);
        if (gJump.glow != label || gJump.glowUntil < ImGui::GetTime()) {
            gJump.glow = label;
            gJump.glowUntil = ImGui::GetTime() + 2.0;
        }
        if (++gJump.hits >= 3) gJump.want.clear();
    }
    return gJump.glowUntil > ImGui::GetTime() && gJump.glow == label;
}

// A soft amber wash behind a row that was just found, fading out.
void jumpGlow(ImVec2 a, ImVec2 b) {
    const float t = float(std::max(0.0, gJump.glowUntil - ImGui::GetTime()) / 2.0);
    const float pad = em() * 0.35f;
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(a.x - pad, a.y - pad * 0.5f), ImVec2(b.x + pad, b.y + pad * 0.5f),
                                              ImGui::GetColorU32(ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.22f * std::min(1.f, t * 2.f))),
                                              em() * 0.35f);
}

void fieldLabel(const char* text) {
    gap(0.22f);
    const bool glow = jumpAnchor(text);
    ImGui::TextColored(kLabel, "%s", shown(text).c_str());
    if (glow) jumpGlow(ImGui::GetItemRectMin(), ImVec2(ImGui::GetItemRectMin().x + ImGui::GetContentRegionAvail().x,
                                                     ImGui::GetItemRectMax().y + ImGui::GetFrameHeight()));
}

void voicePackRows(UiModel& m, UiActions& act);
void runOnThisPc(UiModel& m, UiActions& act, int part);

// CIMA Box's Discord server: questions, tips, and news about updates ("Join our Discord" in the
// sidebar and in Settings > About).
const char* const kDiscordUrl = "https://discord.gg/QMM6tASKwc";
void subheading(const char* text);

extern UiModel* gUi;  // the page state, set each frame (defined further down)
// Small muted help text. Translated when the whole text is a known one.
void note(const std::string& text, const ImVec4& color = kMuted) {
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.9f);
    ImGui::PushStyleColor(ImGuiCol_Text, color);
    ImGui::PushTextWrapPos(0.0f);
    // Ordinary help text is kept short: its first sentence in the Simple view, its first two with everything shown.
    // The whole of it is a hover away. Warnings and status lines (any other colour) are never cut.
    std::string shown = T(text);
    bool wasCut = false;
    // A long opening has a shorter line written for it (briefs.inl), shown in the Simple view while the app is in English.
    static const std::map<std::string, const char*> kBriefs = {
#include "briefs.inl"
    };
    const auto brief = gUi && !gUi->cfg.showAll && shown == text ? kBriefs.find(text) : kBriefs.end();
    if (brief != kBriefs.end() && color.x == kMuted.x && color.y == kMuted.y && color.z == kMuted.z) {
        shown = brief->second;
        wasCut = true;
    } else if (gUi && color.x == kMuted.x && color.y == kMuted.y && color.z == kMuted.z) {
        size_t from = 0, cutAt = std::string::npos;
        for (int left = gUi->cfg.showAll ? 2 : 1; left > 0; --left) {
            size_t next = std::string::npos;
            for (const char* stop : {". ", "\xE3\x80\x82"}) {
                const size_t at = shown.find(stop, from);
                if (at != std::string::npos && at > from + 12) next = std::min(next, at + (stop[0] == '\xE3' ? 3 : 1));
            }
            if (next == std::string::npos) { cutAt = std::string::npos; break; }
            cutAt = next;
            from = next;
        }
        if (cutAt != std::string::npos && cutAt + 1 < shown.size()) {
            shown.resize(cutAt);
            wasCut = true;
        }
    }
    ImGui::TextUnformatted(shown.c_str());
    if (wasCut && ImGui::IsItemHovered()) {
        ImGui::PopFont();
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(em() * 26.f);
        ImGui::TextUnformatted(T(text));
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.9f);
    }
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

void heading(const char* text, float scale) {
    ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * scale);
    ImGui::TextUnformatted(T(text));
    ImGui::PopFont();
}

// The title of a card or page section: larger than the text around it, with a short bar in the
// accent colour before it, so the eye finds where each part starts.
void cardTitle(const char* text, float scale = 1.3f) {
    const float size = ImGui::GetStyle().FontSizeBase * scale;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float barW = std::max(3.f, em() * 0.22f), barGap = em() * 0.5f;
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y + size * 0.16f), ImVec2(p.x + barW, p.y + size * 1.02f),
                                              col(kSignal), barW * 0.5f);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + barW + barGap);
    heading(text, scale);
}

bool button(const char* label, bool primary = false, float width = -FLT_MIN) {
    if (primary) {
        ImGui::PushStyleColor(ImGuiCol_Button, kSignal);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kSignalHover);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, kSignalDown);
        ImGui::PushStyleColor(ImGuiCol_Text, kOnSignal);
    }
    const bool pressed = ImGui::Button(T(label), ImVec2(width, 0));
    if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    if (primary) ImGui::PopStyleColor(4);
    return pressed;
}

void drawSwitch(ImVec2 pos, float h, bool on, bool hovered, ImGuiID animId) {
    float* t = ImGui::GetStateStorage()->GetFloatRef(animId, on ? 1.f : 0.f);
    const float step = ImGui::GetIO().DeltaTime * 10.f;
    *t = on ? std::min(1.f, *t + step) : std::max(0.f, *t - step);
    const float w = h * 1.8f, r = h * 0.5f;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec4 track = mix(hovered ? kFieldActive : kFieldHover, hovered ? kSignalHover : kSignal, *t);
    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), col(track), r);
    dl->AddCircleFilled(ImVec2(pos.x + r + (w - h) * *t, pos.y + r), r - std::max(2.f, h * 0.16f),
                        col(mix(kMuted, kOnSignal, *t)), 24);
}

// A label on the left, a switch on the right; the whole row is clickable.
// Fish Audio mode: the settings that are ElevenLabs' own, and so aren't shown. (Fish Audio has no live
// transcription or voice changer, and its voices have no stability, similarity or style to set.)
bool hiddenWithFish(const char* label) {
    if (!gUi || gUi->cfg.runMode != kModeFish) return false;
    static const char* const k[] = {"Live transcription", "Say each sentence as soon as it's finished", "Start translating before I finish talking",
                                    "Speaker boost", "Remove background noise", "Set clone strength", "Stability", "Similarity", "Style"};
    for (const char* one : k)
        if (std::strcmp(one, label) == 0) return true;
    return false;
}

bool toggleRow(const char* label, bool* v) {
    if (hiddenWithFish(label)) return false;
    const bool glow = jumpAnchor(label);
    ImGui::PushID(label);
    const float w = ImGui::GetContentRegionAvail().x;
    const float sh = std::floor(em() * 1.2f);
    // A label too long for the row goes onto a second line (never cut off): the row grows with it.
    const std::string text = shown(label);
    const float room = std::max(em() * 4.f, w - sh * 2.4f);
    const ImVec2 ts = ImGui::CalcTextSize(text.c_str(), nullptr, false, room);
    const float h = std::max(ImGui::GetFrameHeight(), ts.y + ImGui::GetStyle().FramePadding.y * 2.f);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    if (glow) jumpGlow(p, ImVec2(p.x + w, p.y + h));
    const bool pressed = ImGui::InvisibleButton("##row", ImVec2(w, h));
    if (pressed) *v = !*v;
    if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(p.x, p.y + (h - ts.y) * 0.5f), col(kText), text.c_str(), nullptr, room);
    drawSwitch(ImVec2(p.x + w - sh * 1.8f, p.y + (h - sh) * 0.5f), sh, *v, ImGui::IsItemHovered(), ImGui::GetID("##anim"));
    ImGui::PopID();
    return pressed;
}

// One choice out of a few, shown side by side.
bool segmented(const char* id, const char* const* labels, int count, int* value, float width = 0.f) {
    ImGui::PushID(id);
    const float rowH = ImGui::GetFrameHeight(), w = width > 0.f ? width : ImGui::GetContentRegionAvail().x;
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const float r = ImGui::GetStyle().FrameRounding;
    const float pad = std::floor(rowH * 0.1f);
    // Side by side when every word fits (a little smaller is fine); otherwise on two or more rows,
    // so nothing is cut off in a narrow column or a wordy language.
    float widest = 0.f;
    for (int i = 0; i < count; ++i) widest = std::max(widest, ImGui::CalcTextSize(shown(labels[i]).c_str()).x);
    int perRow = count;
    while (perRow > 1 && widest * 0.88f > (w - pad * 2) / perRow - pad * 2) perRow = (perRow + 1) / 2;
    const int rows = (count + perRow - 1) / perRow;
    const float segW = (w - pad * 2) / perRow, h = rowH;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p0, ImVec2(p0.x + w, p0.y + rowH * rows), col(kField), r);
    bool changed = false;
    for (int i = 0; i < count; ++i) {
        const ImVec2 p(p0.x, p0.y + rowH * float(i / perRow));
        const ImVec2 a(p.x + pad + segW * float(i % perRow), p.y + pad), b(a.x + segW, p.y + h - pad);
        ImGui::SetCursorScreenPos(ImVec2(a.x, p.y));
        if (ImGui::InvisibleButton(labels[i], ImVec2(segW, h)) && *value != i) {
            *value = i;
            changed = true;
        }
        const bool selected = *value == i, hovered = ImGui::IsItemHovered();
        if (hovered && !selected) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (selected) dl->AddRectFilled(a, b, col(kSignal), r - 1);
        else if (hovered) dl->AddRectFilled(a, b, col(kFieldHover), r - 1);
        const std::string text = shown(labels[i]);
        ImVec2 ts = ImGui::CalcTextSize(text.c_str());
        // Longer words (German, Russian...) shrink a little to fit rather than being cut off.
        const float room = segW - pad * 2, fit = ts.x > room ? std::max(0.74f, room / ts.x) : 1.f;
        if (fit < 1.f) {
            ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * fit);
            ts = ImGui::CalcTextSize(text.c_str());
        }
        dl->PushClipRect(a, b, true);
        dl->AddText(ImVec2(a.x + std::max(0.f, (segW - ts.x) * 0.5f), p.y + (h - ts.y) * 0.5f),
                    col(selected ? kOnSignal : hovered ? kText : kMuted), text.c_str());
        if (fit < 1.f) ImGui::PopFont();
        if (hovered && ts.x > segW - 2) ImGui::SetTooltip("%s", text.c_str());  // still cut off: show it whole
        dl->PopClipRect();
    }
    ImGui::SetCursorScreenPos(p0);
    ImGui::Dummy(ImVec2(w, rowH * rows));
    ImGui::PopID();
    return changed;
}

void sliderHeader(const char* label, const char* valueText) {
    gap(0.1f);
    const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    ImGui::TextColored(kLabel, "%s", shown(label).c_str());
    ImGui::SameLine();
    ImGui::SetCursorScreenPos(ImVec2(right - ImGui::CalcTextSize(valueText).x, ImGui::GetCursorScreenPos().y));
    ImGui::TextUnformatted(valueText);
}

void hideSliderParts() {
    const ImVec4 none(0, 0, 0, 0);
    for (ImGuiCol c : {ImGuiCol_FrameBg, ImGuiCol_FrameBgHovered, ImGuiCol_FrameBgActive, ImGuiCol_SliderGrab,
                       ImGuiCol_SliderGrabActive})
        ImGui::PushStyleColor(c, none);
}

// Draws a thin track and a round knob over the (invisible) slider that was just submitted.
void sliderOverlay(float t) {
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    const bool hot = ImGui::IsItemActive() || ImGui::IsItemHovered();
    const float cy = std::floor((a.y + b.y) * 0.5f), r = (b.y - a.y) * 0.27f;
    const float th = std::max(3.f, std::floor((b.y - a.y) * 0.14f));
    const float x0 = a.x + r, x1 = b.x - r, x = x0 + (x1 - x0) * clamp01(t);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(ImVec2(x0, cy - th * 0.5f), ImVec2(x1, cy + th * 0.5f), col(kFieldActive), th * 0.5f);
    dl->AddRectFilled(ImVec2(x0, cy - th * 0.5f), ImVec2(x, cy + th * 0.5f), col(kSignal), th * 0.5f);
    dl->AddCircleFilled(ImVec2(x, cy), ImGui::IsItemActive() ? r * 1.15f : r, col(hot ? kSignalHover : kText), 24);
}

bool sliderF(const char* label, float* v, float lo, float hi, const char* fmt, float shownScale = 1.f) {
    if (hiddenWithFish(label)) return false;
    char buf[64];
    std::snprintf(buf, sizeof(buf), TF(fmt), *v * shownScale);
    const bool glow = jumpAnchor(label);
    const ImVec2 top(ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().y + em() * 0.1f);
    const float rowW = ImGui::GetContentRegionAvail().x;
    sliderHeader(label, buf);
    if (glow) jumpGlow(top, ImVec2(top.x + rowW, ImGui::GetItemRectMax().y + ImGui::GetFrameHeight()));
    ImGui::PushID(label);
    hideSliderParts();
    ImGui::SetNextItemWidth(-FLT_MIN);
    const bool changed = ImGui::SliderFloat("##s", v, lo, hi, "");
    ImGui::PopStyleColor(5);
    sliderOverlay((*v - lo) / (hi - lo));
    ImGui::PopID();
    return changed;
}

bool sliderI(const char* label, int* v, int lo, int hi, const char* fmt) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), TF(fmt), *v);
    const bool glow = jumpAnchor(label);
    const ImVec2 top(ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().y + em() * 0.1f);
    const float rowW = ImGui::GetContentRegionAvail().x;
    sliderHeader(label, buf);
    if (glow) jumpGlow(top, ImVec2(top.x + rowW, ImGui::GetItemRectMax().y + ImGui::GetFrameHeight()));
    ImGui::PushID(label);
    hideSliderParts();
    ImGui::SetNextItemWidth(-FLT_MIN);
    const bool changed = ImGui::SliderInt("##s", v, lo, hi, "");
    ImGui::PopStyleColor(5);
    sliderOverlay(float(*v - lo) / float(hi - lo));
    ImGui::PopID();
    return changed;
}

bool containsNoCase(const std::string& hay, const std::string& needle) {
    auto it = std::search(hay.begin(), hay.end(), needle.begin(), needle.end(),
                          [](char x, char y) { return std::tolower((unsigned char)x) == std::tolower((unsigned char)y); });
    return it != hay.end();
}

bool deviceCombo(const char* id, const std::vector<std::string>& list, std::string& selected) {
    bool changed = false;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo(id, selected.empty() ? T("System default") : selected.c_str())) {
        if (ImGui::Selectable(T("System default"), selected.empty())) { selected.clear(); changed = true; }
        for (size_t i = 0; i < list.size(); ++i) {
            ImGui::PushID(int(i));
            if (ImGui::Selectable(list[i].c_str(), selected == list[i])) { selected = list[i]; changed = true; }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    return changed;
}

// Whether the voice in use can clone a voice in this language. (Only Qwen3-TTS, on Local Voice, is limited: to ten.)
bool clonedHere(const char* languageCode) {
    return !gUi || gUi->cfg.runMode != kModeLocal || gUi->cfg.localEngine != 5 || QwenVoice::speaks(languageCode);
}

// Language picker with a search box. With `model`, languages that model can't speak are marked.
void languageCombo(const char* id, std::string& code, bool allowAuto, const std::string& model = std::string()) {
    static std::map<std::string, std::string> filters;  // one search per picker
    std::string& filter = filters[id];
    const Language* cur = findLanguage(code);
    // The language you are translated into, while Qwen3-TTS is the voice: only the ten it clones a voice in.
    const bool qwenOnly = gUi && &code == &gUi->cfg.targetLang && gUi->cfg.runMode == kModeLocal && gUi->cfg.localEngine == 5;
    const bool onlyV3V4 = !qwenOnly && !model.empty() && !modelTakesTags(model);  // v3/v4 speak them all; others ~32
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo(id, cur ? cur->name : allowAuto ? T("Detect automatically") : T("Pick a language"), ImGuiComboFlags_HeightLarge)) {
        if (ImGui::IsWindowAppearing()) {
            filter.clear();
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputTextWithHint("##search", T("Search languages"), &filter);
        if (allowAuto && filter.empty() && ImGui::Selectable(T("Detect automatically"), cur == nullptr)) code.clear();
        int shown = 0;
        for (const Language& l : languages()) {
            if (!languageMatches(l, filter) || (qwenOnly && !QwenVoice::speaks(l.code))) continue;
            ++shown;
            ImGui::PushID(l.code);
            if (ImGui::Selectable(l.name, cur == &l)) code = l.code;
            if (onlyV3V4 && !l.everyModel) {
                ImGui::SameLine();
                ImGui::TextColored(kMuted, "%s", T("v3 / v4 only"));
            }
            ImGui::PopID();
        }
        if (shown == 0) ImGui::TextColored(kMuted, TF("No language matches \"%s\"."), filter.c_str());
        else if (qwenOnly && filter.empty()) ImGui::TextColored(kMuted, "%s", T("The languages Qwen3-TTS clones a voice in."));
        ImGui::EndCombo();
    }
    if (qwenOnly && cur && !QwenVoice::speaks(cur->code)) {
        char b[256];
        std::snprintf(b, sizeof(b), TF(gUi->omniPack.stage == kChatterInstalled ? "%s is spoken by OmniVoice. Qwen3-TTS clones a voice in the languages listed here."
                                                                                : "Qwen3-TTS can't speak %s. Pick one of the languages listed here."), cur->name);
        note(b, kBusy);
    }
    if (onlyV3V4 && cur && !cur->everyModel) {
        char b[256];
        std::snprintf(b, sizeof(b), TF("%s is only spoken by Eleven v3 and v4. Pick one of those models."), cur->name);
        note(b, kBusy);
    }
}

// A small play button for a voice's free sample, in your headphones (a square while it plays).
bool sampleButton(const char* id, const Voice& v, const UiModel& m, float size) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool pressed = ImGui::InvisibleButton(id, ImVec2(size, size));
    const bool hot = ImGui::IsItemHovered(), playing = m.previewing == v.id;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + size, p.y + size), col(hot ? kFieldHover : kField), size * 0.25f);
    const ImVec2 c(p.x + size * 0.5f, p.y + size * 0.5f);
    const float r = size * 0.2f;
    if (playing) dl->AddRectFilled(ImVec2(c.x - r * 0.8f, c.y - r * 0.8f), ImVec2(c.x + r * 0.8f, c.y + r * 0.8f), col(kSignal), 1.5f);
    else dl->AddTriangleFilled(ImVec2(c.x - r * 0.7f, c.y - r), ImVec2(c.x - r * 0.7f, c.y + r), ImVec2(c.x + r, c.y), col(hot ? kSignal : kMuted));
    if (hot) ImGui::SetTooltip("%s", T(playing ? "Stop the sample" : "Hear a sample (free, only in your headphones)"));
    return pressed;
}

// Local Voice's ten voices, in the model's own order. Told apart by measuring each one's pitch: the
// first five are women's voices (190 to 220 Hz), the last five men's (100 to 155 Hz).
const char* const kLocalVoices[Speak::kVoices] = {"Female 1 (highest)", "Female 2", "Female 3", "Female 4", "Female 5 (lowest)",
                                                  "Male 1 (highest)",   "Male 2",   "Male 3",   "Male 4",   "Male 5 (deepest)"};

extern UiActions* gAct;  // this frame's actions (defined further down)
void voiceCombo(UiModel& m);
void voiceCombo(UiModel& m) {
    Settings& c = m.cfg;
    if (c.runMode == kModeLocal && clonesVoice(c.localEngine)) {  // a cloning model: the voice that comes with it, or one of your recordings
        const MatchState& vm = m.matchPack;
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        if (ImGui::BeginCombo("##chattervoice", vm.voiceName.empty() ? T("The voice that comes with it") : vm.voiceName.c_str(), ImGuiComboFlags_HeightLarge)) {
            if (ImGui::Selectable(T("The voice that comes with it"), vm.voiceName.empty()) && gAct) gAct->useVoiceSample = "\x01";
            if (!vm.voices.empty()) ImGui::TextDisabled("%s", T("My recordings"));
            for (const std::string& name : vm.voices)
                if (ImGui::Selectable(name.c_str(), name == vm.voiceName) && gAct) gAct->useVoiceSample = name;
            ImGui::EndCombo();
        }
        return;
    }
    if (c.runMode == kModeLocal && c.localEngine == 1) {  // a voice program on this PC: its voice, by name
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        ImGui::InputTextWithHint("##servervoice", T("The voice's name in your voice program"), &c.localTtsVoice);
        return;
    }
    if (c.runMode == kModeLocal) {  // Local Voice has its own ten voices, not the ElevenLabs list
        const float side = ImGui::GetFrameHeight();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - side - ImGui::GetStyle().ItemSpacing.x);
        c.localVoice = std::max(0, std::min(Speak::kVoices - 1, c.localVoice));
        // A recording as the voice: the built-in voice speaks, then it's remade to sound like the recording.
        const MatchState& vm = m.matchPack;
        static const std::vector<std::string> kNone;
        const std::vector<std::string>& recordings = kCloneLocally ? vm.voices : kNone;
        const bool mine = kCloneLocally && c.localMatch && !vm.voiceName.empty();
        if (ImGui::BeginCombo("##localvoice", mine ? vm.voiceName.c_str() : T(kLocalVoices[c.localVoice]), ImGuiComboFlags_HeightLarge)) {
            if (!recordings.empty()) ImGui::TextDisabled("%s", T("My recordings"));
            for (const std::string& name : recordings)
                if (ImGui::Selectable(name.c_str(), mine && name == vm.voiceName)) {
                    c.localMatch = true;
                    if (gAct) gAct->useVoiceSample = name;
                }
            if (!recordings.empty()) ImGui::TextDisabled("%s", T("Built in"));
            for (int i = 0; i < Speak::kVoices; ++i)
                if (ImGui::Selectable(T(kLocalVoices[i]), !mine && i == c.localVoice)) {
                    c.localVoice = i;
                    c.localMatch = false;
                }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        // Hear it: a line in this voice (and in your matched voice, when that's on), in your headphones only.
        if (ImGui::ArrowButton("##hearlocal", ImGuiDir_Right)) m.previewWanted = m.previewing == "local" ? "stop" : "local";
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", T("Hear this voice"));
        return;
    }
    // Fish Audio: the voices added by their ID come first, under the names they were given.
    std::vector<Voice> withAdded;
    if (c.runMode == kModeFish && !c.fishVoices.empty()) {
        for (const auto& added : c.fishVoices) withAdded.push_back(Voice{added.first, added.second, T("added by you"), std::string()});
        for (const Voice& v : m.voices)
            if (std::none_of(c.fishVoices.begin(), c.fishVoices.end(), [&](const auto& added) { return added.first == v.id; })) withAdded.push_back(v);
    }
    const std::vector<Voice>& listed = withAdded.empty() ? m.voices : withAdded;
    std::string current = c.voiceId.empty() ? T("Pick a voice") : c.voiceId;
    const Voice* picked = nullptr;
    for (const Voice& v : listed)
        if (v.id == c.voiceId) { current = v.name; picked = &v; }
    const float side = ImGui::GetFrameHeight();
    const bool canHear = picked && !picked->previewUrl.empty();
    ImGui::SetNextItemWidth(canHear ? ImGui::GetContentRegionAvail().x - side - ImGui::GetStyle().ItemSpacing.x : -FLT_MIN);
    if (ImGui::BeginCombo("##voice", current.c_str(), ImGuiComboFlags_HeightLarge)) {
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputTextWithHint("##filter", T("Search voices"), &m.voiceFilter);
        const float rowH = ImGui::GetTextLineHeight();
        for (const Voice& v : listed) {
            if (!m.voiceFilter.empty() && !containsNoCase(v.name, m.voiceFilter)) continue;
            ImGui::PushID(v.id.c_str());
            const float w = ImGui::GetContentRegionAvail().x - (v.previewUrl.empty() ? 0.f : rowH + ImGui::GetStyle().ItemSpacing.x);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            if (ImGui::Selectable("##pick", v.id == c.voiceId, 0, ImVec2(w, 0))) c.voiceId = v.id;
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddText(at, col(kText), v.name.c_str());
            if (!v.category.empty())
                dl->AddText(ImVec2(at.x + ImGui::CalcTextSize(v.name.c_str()).x + em() * 0.6f, at.y), col(kMuted), v.category.c_str());
            if (!v.previewUrl.empty()) {
                ImGui::SameLine();
                if (sampleButton("##sample", v, m, rowH)) m.previewWanted = m.previewing == v.id ? std::string("stop") : v.id;
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    if (canHear) {
        ImGui::SameLine();
        if (sampleButton("##samplepicked", *picked, m, side)) m.previewWanted = m.previewing == picked->id ? std::string("stop") : picked->id;
    }
}

bool removableRow(const std::string& text, int i);
bool section(const char* id, const char* title, const char* inside);

// The ID in what was pasted: the ID itself, or the last part of a voice's address on fish.audio.
std::string fishVoiceIdIn(std::string text) {
    const auto strip = [](std::string& s) {
        while (!s.empty() && std::strchr(" \t\r\n/", s.back())) s.pop_back();
        while (!s.empty() && std::strchr(" \t\r\n", s.front())) s.erase(s.begin());
    };
    strip(text);
    for (const char stop : {'?', '#'})
        if (const size_t at = text.find(stop); at != std::string::npos) text.resize(at);
    strip(text);
    if (const size_t slash = text.rfind('/'); slash != std::string::npos) text.erase(0, slash + 1);
    if (text.size() < 16 || text.size() > 64) return std::string();
    for (const char ch : text)
        if (!std::isalnum(static_cast<unsigned char>(ch)) && ch != '-' && ch != '_') return std::string();
    return text;
}

// Fish Audio: any voice on fish.audio can be used by its ID. Added here with a name of your own, it stays in the list.
void fishVoiceAdder(UiModel& m) {
    Settings& c = m.cfg;
    if (!section("##fishadd", "Add a voice by its ID", "Use any voice on fish.audio, under a name you give it")) return;
    static std::string pasted, name;
    static bool refused = false;
    note("Open the voice on fish.audio and copy its address, or the long code at the end of it. Use your own voices, or ones you have permission to use.");
    fieldLabel("Voice ID or its address");
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputTextWithHint("##fishaddid", T("Paste it here"), &pasted)) refused = false;
    fieldLabel("Name it");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##fishaddname", T("What to call it in your list"), &name);
    const std::string id = fishVoiceIdIn(pasted);
    ImGui::BeginDisabled(pasted.find_first_not_of(" \t\r\n") == std::string::npos);
    if (button("Add this voice", true)) {
        if (id.empty()) {
            refused = true;
        } else {
            std::string called = name;
            while (!called.empty() && called.back() == ' ') called.pop_back();
            if (called.empty()) called = id;
            const auto same = std::find_if(c.fishVoices.begin(), c.fishVoices.end(), [&](const auto& v) { return v.first == id; });
            if (same != c.fishVoices.end()) same->second = called;  // already added: this renames it
            else c.fishVoices.push_back({id, called});
            c.voiceId = id;  // and it is the voice in use
            pasted.clear();
            name.clear();
        }
    }
    ImGui::EndDisabled();
    if (refused) note("That isn't a voice ID. It is the long code at the end of the voice's address on fish.audio.", kDanger);
    if (!c.fishVoices.empty()) {
        fieldLabel("Added voices");
        for (size_t i = 0; i < c.fishVoices.size(); ++i)
            if (removableRow(c.fishVoices[i].second, int(i) + 5000)) {
                if (c.voiceId == c.fishVoices[i].first) c.voiceId.clear();
                c.fishVoices.erase(c.fishVoices.begin() + long(i));
                break;
            }
        note("To rename one, add its ID again with the new name.");
    }
}

void modelCombo(const std::vector<Model>& models, bool wantSts, std::string& selected) {
    std::string current = selected;
    for (const Model& mo : models)
        if (mo.id == selected) current = mo.name;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##model", current.c_str())) {
        for (const Model& mo : models) {
            if (wantSts ? !mo.voiceConversion : !mo.textToSpeech) continue;
            ImGui::PushID(mo.id.c_str());
            if (ImGui::Selectable(mo.name.c_str(), selected == mo.id)) selected = mo.id;
            ImGui::SameLine();
            ImGui::TextColored(kMuted, "%s", mo.id.c_str());
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
}

// Sound level with the opening threshold marked on it.
void meter(float levelDb, float& shownDb, float thresholdDb, bool open, bool showThreshold) {
    shownDb = std::max(levelDb, shownDb - 45.f * ImGui::GetIO().DeltaTime);  // jumps up, falls smoothly
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.0f dB", std::max(-99.f, shownDb));
    sliderHeader("Level", buf);  // (the meter)

    const float w = ImGui::GetContentRegionAvail().x, h = std::floor(em() * 0.7f), over = std::floor(em() * 0.25f);
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(w, h + over * 2));
    p.y += over;
    auto xAt = [&](float db) { return p.x + w * clamp01((db + 70.f) / 70.f); };
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), col(kField), h * 0.5f);
    const bool live = open || (showThreshold && shownDb > thresholdDb);
    const float x = xAt(shownDb);
    if (x > p.x + h) dl->AddRectFilled(p, ImVec2(x, p.y + h), col(live ? kSignal : kMuted), h * 0.5f);
    if (showThreshold) {
        const float tx = std::floor(xAt(thresholdDb));
        dl->AddRectFilled(ImVec2(tx - 1, p.y - over), ImVec2(tx + 1, p.y + h + over), col(kText), 1.f);
    }
}

// The model manager for the translation service "Local" (defined further down, where the model
// and the actions are known).
void localModels(Settings& c);

// Which service turns text into the other language. My voice and Text share one; Listen (captions,
// and screen translation) uses the same one unless a different one is picked there, so what others
// say can go to a cheaper service than your own voice (or the other way round).
extern UiModel* gUi;  // the frame's model (set in uiDraw)
bool moreRow(const char* id, const char* label, const char* inside);
void keyBox(UiModel& m, UiActions& act, int which, std::string& key, const char* id);
// More AI translation services, for where Claude, Gemini and OpenAI can't be reached (mainland China, for
// example). Each is picked by name and needs only its key: its address and a quick model come with it.
// (Addresses and model names are from each provider's own API pages.)
struct OtherAiPreset { const char* name; const char* url; const char* model; const char* what; const char* site; };
static const OtherAiPreset kOtherAiPresets[] = {
    {"GLM (Zhipu)", "https://open.bigmodel.cn/api/paas/v4", "glm-4.7-flash", "Has free models, such as glm-4.7-flash. Its newer ones are paid.", "bigmodel.cn"},
    {"DeepSeek", "https://api.deepseek.com", "deepseek-flash", "Paid, at a low price. deepseek-flash is its quick model.", "platform.deepseek.com"},
    {"Qwen (Alibaba Cloud)", "https://dashscope.aliyuncs.com/compatible-mode/v1", "qwen3.8-flash", "Paid, at a low price. qwen3.8-flash is its quick model.", "bailian.console.aliyun.com"},
    {"SiliconFlow", "https://api.siliconflow.cn/v1", "deepseek-ai/DeepSeek-V3.2", "Models from many makers under one key.", "cloud.siliconflow.cn"},
    {"Kimi (Moonshot)", "https://api.moonshot.cn/v1", "kimi-k3", "Paid. Its current models think before they answer, so a line can take longer than the time limit.", "platform.kimi.com"},
};
const OtherAiPreset* otherAiPreset(const Settings& c) {
    for (const OtherAiPreset& p : kOtherAiPresets)
        if (c.otherProvider == p.name) return &p;
    return nullptr;
}
// Picking one: its address and its quick model come with it. nullptr: a service of your own, by its address.
void otherAiUse(Settings& c, const OtherAiPreset* p) {
    const std::string id = p ? p->name : "custom";
    if (c.otherProvider == id) return;
    c.otherProvider = id;
    c.otherUrl = p ? p->url : "";
    c.otherModel = p ? p->model : "";
}

// The key check and the model list run in the background; what they found is kept here.
struct OtherAiJob {
    std::future<std::pair<bool, std::string>> job;
    std::shared_ptr<std::vector<std::string>> found = std::make_shared<std::vector<std::string>>();
    std::vector<std::string> models;
    std::string result, forProvider;
    bool good = false;
};
static OtherAiJob gOtherAi;
std::string dots();

// "Check key" and what it found, for the service in use.
void otherAiCheck(Settings& c) {
    OtherAiJob& o = gOtherAi;
    if (o.forProvider != c.otherProvider && !o.job.valid()) {  // another service: what the last check found isn't about this one
        o.forProvider = c.otherProvider;
        o.result.clear();
        o.models.clear();
    }
    if (o.job.valid() && o.job.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const auto r = o.job.get();
        o.good = r.first;
        o.result = r.second;
        if (!o.found->empty()) o.models = *o.found;
    }
    const std::string key = c.otherKey();
    ImGui::PushID("othercheck");
    ImGui::BeginDisabled(o.job.valid() || c.otherUrl.empty() || c.otherModel.empty() || key.find_first_not_of(" \t\r\n") == std::string::npos);
    if (button("Check key", true)) {
        o.found->clear();
        o.job = std::async(std::launch::async, [url = c.otherUrl, key, model = c.otherModel] {
            std::string msg;
            const bool ok = checkOtherAi(url, key, model, msg);
            return std::make_pair(ok, msg);
        });
    }
    ImGui::EndDisabled();
    ImGui::PopID();
    if (o.job.valid()) note(std::string(T("Checking")) + dots(), kBusy);
    else if (!o.result.empty()) note(T(o.result), o.good ? kVoices[2] : kDanger);
}

// The parts most people never touch: the address, the key again (to replace it), and the model.
void otherAiAdvanced(Settings& c, bool show) {
    OtherAiJob& o = gOtherAi;
    ImGui::PushID("otheradv");
    fieldLabel("Address");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##otherurl", "https://", &c.otherUrl);
    if (c.otherProvider.rfind("Qwen", 0) == 0)
        note("Alibaba Cloud gives newer accounts an address of their own, and a key only works in the region it was made in. If "
             "this one is refused, paste the address from your Model Studio page instead.");
    fieldLabel("Other AI key");
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputTextWithHint("##otherkey", T("Paste it here"), &c.otherKeys[c.otherProvider], show ? 0 : ImGuiInputTextFlags_Password)) o.result.clear();
    fieldLabel("Other AI model");
    const float loadW = std::max(em() * 7.f, ImGui::CalcTextSize(T("Load models")).x + em() * 1.6f);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - loadW - ImGui::GetStyle().ItemSpacing.x);
    if (o.models.empty()) {
        ImGui::InputTextWithHint("##othermodel", T("Its name, as the service writes it"), &c.otherModel);
    } else if (ImGui::BeginCombo("##othermodelpick", c.otherModel.empty() ? T("Pick a model") : c.otherModel.c_str())) {
        for (const std::string& id : o.models)
            if (ImGui::Selectable(id.c_str(), id == c.otherModel)) c.otherModel = id;
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(o.job.valid() || c.otherUrl.empty() || c.otherKey().find_first_not_of(" \t\r\n") == std::string::npos);
    if (button("Load models", false, loadW)) {
        o.found->clear();
        o.job = std::async(std::launch::async, [url = c.otherUrl, key = c.otherKey(), into = o.found] {
            std::string msg;
            const bool ok = otherAiModels(url, key, *into, msg);
            return std::make_pair(ok, msg);
        });
    }
    ImGui::EndDisabled();
    note("Pick a quick model, not a reasoning one: a model that thinks first takes longer than the time limit, and the line then "
         "goes to your backup translator.");
    ImGui::PopID();
}

// Where a provider's key comes from, in one line.
void otherAiWhere(const OtherAiPreset& p) {
    char b[240];
    std::snprintf(b, sizeof(b), TF("Make a key at %s, then paste it here."), p.site);
    note(b);
}

// The setup's version: pick a provider, paste its key, check it.
bool providerLogo(ImDrawList* dl, int logo, ImVec2 c, float size);
void otherAiSimple(Settings& c, bool show) {
    if (!otherAiPreset(c)) otherAiUse(c, &kOtherAiPresets[0]);
    const OtherAiPreset& p = *otherAiPreset(c);
    ImGui::PushID("othersimple");
    fieldLabel("Provider");
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##otherpreset", p.name, ImGuiComboFlags_HeightLarge)) {
        static const int kPresetLogo[] = {kLogoGlm, kLogoDeepSeek, kLogoQwen, kLogoSiliconFlow, kLogoKimi};
        for (const OtherAiPreset& q : kOtherAiPresets) {
            const ImVec2 at = ImGui::GetCursorScreenPos();
            const size_t n = size_t(&q - kOtherAiPresets);
            const float side = ImGui::GetTextLineHeight();
            const bool logo = n < 5 && providerLogo(ImGui::GetWindowDrawList(), kPresetLogo[n], ImVec2(at.x + side * 0.5f, at.y + side * 0.5f), side);
            if (ImGui::Selectable(((logo ? "      " : "") + std::string(q.name) + "###" + q.name).c_str(), &q == &p)) otherAiUse(c, &q);
            ImGui::SameLine();
            ImGui::TextColored(kMuted, "  %s", T(q.what));
        }
        ImGui::EndCombo();
    }
    note(p.what);
    char label[120];
    std::snprintf(label, sizeof(label), TF("%s API key"), p.name);
    fieldLabel(label);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputTextWithHint("##key", T("Paste it here"), &c.otherKeys[c.otherProvider], show ? 0 : ImGuiInputTextFlags_Password)) gOtherAi.result.clear();
    otherAiWhere(p);
    ImGui::PopID();
    otherAiCheck(c);
}

void translationService(Settings& c, bool forCaptions) {
    fieldLabel("Translation service");
    // On Listen, -1 is "the same as My voice and Text".
    int& pick = forCaptions ? c.listenService : c.translateService;
    {   // A dropdown: each service with one line on what it is and what it needs.
        struct Choice { int service; const char* name; const char* what; };
        static const Choice kChoices[] = {
            {-1, "Same as My voice and Text", "One service for everything."},
            {kMyMemory, "Free", "No sign-up. Rough wording, small daily limit."},
            {kDeepL, "DeepL", "Accurate, textbook wording. Free key."},
            {kMicrosoft, "Microsoft", "Accurate, 100+ languages. Free Azure key."},
            {kClaude, "Claude", "AI: natural wording and slang. Paid key."},
            {kGemini, "Gemini", "AI: natural wording and slang. Has a free plan."},
            {kOpenAI, "OpenAI", "AI: natural wording and slang. Paid key."},
            {kLocal, "Local", "AI on this PC: free, private, no key."},
        };
        const Choice* first = forCaptions ? &kChoices[0] : &kChoices[1];
        const Choice* end = kChoices + sizeof(kChoices) / sizeof(*kChoices);
        const Choice* cur = first;
        for (const Choice* ch = first; ch != end; ++ch)
            if (ch->service == pick) cur = ch;
        // (The services below the list's own: each by its name, or "Another AI service" for an address of your own.)
        const OtherAiPreset* preset = otherAiPreset(c);
        const std::string otherName = preset ? preset->name : T("Another AI service");
        std::string shown = pick == kOtherAi ? otherName : T(cur->name);
        if (pick < 0) {  // "Same as My voice and Text (Claude)"
            for (const Choice* ch = kChoices + 1; ch != end; ++ch)
                if (ch->service == c.translateService) shown += std::string(" (") + T(ch->name) + ")";
            if (c.translateService == kOtherAi) shown += " (" + otherName + ")";
        }
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::BeginCombo("##service", shown.c_str(), ImGuiComboFlags_HeightLarge)) {
            const float rowH = ImGui::GetTextLineHeight() * 2.f + em() * 0.45f;
            for (const Choice* ch = first; ch != end; ++ch) {
                ImGui::PushID(ch->service + 1);
                const ImVec2 at = ImGui::GetCursorScreenPos();
                if (ImGui::Selectable("##pick", ch->service == pick, 0, ImVec2(0, rowH))) pick = ch->service;
                ImDrawList* dl = ImGui::GetWindowDrawList();
                dl->AddText(ImVec2(at.x + em() * 0.3f, at.y + em() * 0.1f), col(ch->service == pick ? kSignal : kText), T(ch->name));
                dl->AddText(ImVec2(at.x + em() * 0.3f, at.y + em() * 0.15f + ImGui::GetTextLineHeight()), col(kMuted), T(ch->what));
                ImGui::PopID();
            }
            // More AI services, each by its name: for where the ones above can't be reached. Last, an address of your own.
            const int presets = int(sizeof(kOtherAiPresets) / sizeof(*kOtherAiPresets));
            for (int i = 0; i <= presets; ++i) {
                const OtherAiPreset* p = i < presets ? &kOtherAiPresets[i] : nullptr;
                const bool sel = pick == kOtherAi && (p ? preset == p : c.otherProvider == "custom");
                ImGui::PushID(100 + i);
                const ImVec2 at = ImGui::GetCursorScreenPos();
                if (ImGui::Selectable("##pick", sel, 0, ImVec2(0, rowH))) {
                    pick = kOtherAi;
                    otherAiUse(c, p);
                }
                ImDrawList* dl = ImGui::GetWindowDrawList();
                dl->AddText(ImVec2(at.x + em() * 0.3f, at.y + em() * 0.1f), col(sel ? kSignal : kText), p ? p->name : T("Another AI service"));
                dl->AddText(ImVec2(at.x + em() * 0.3f, at.y + em() * 0.15f + ImGui::GetTextLineHeight()), col(kMuted),
                            T(p ? p->what : "Any service with an OpenAI-style address. For advanced use."));
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        if (forCaptions && pick < 0)
            note("Captions can have a service of their own: a cheaper one for what others say, for example, and the best one for your voice.");
    }
    // The service this page actually uses.
    const int svc = forCaptions ? c.captionService() : c.translateService;
    const bool ai = isAiService(svc);
    // The key can be pasted right here the first time; after that it lives in Settings.
    std::string* key = svc == kDeepL    ? &c.deeplKey
                     : svc == kMicrosoft ? &c.msKey
                     : svc == kClaude ? &c.claudeKey
                     : svc == kGemini ? &c.geminiKey
                     : svc == kOpenAI ? &c.openaiKey
                     : svc == kOtherAi && otherAiPreset(c) ? &c.otherKeys[c.otherProvider]
                                                     : nullptr;
    if (key && key->empty()) {
        // One field per service: with a shared ID, a key being typed when the service changed could
        // land in the wrong service's key.
        ImGui::PushID(svc);
        ImGui::SetNextItemWidth(-FLT_MIN);
        char otherHint[200] = "";
        if (svc == kOtherAi) std::snprintf(otherHint, sizeof(otherHint), TF("Paste your %s API key (%s)"), otherAiPreset(c)->name, otherAiPreset(c)->site);
        ImGui::InputTextWithHint("##servicekey", svc == kOtherAi  ? otherHint
                                                 : svc == kDeepL    ? T("Paste your DeepL API key")
                                                 : svc == kMicrosoft ? T("Paste your Microsoft Translator key (Azure)")
                                                 : svc == kClaude ? T("Paste your Claude API key (console.anthropic.com)")
                                                 : svc == kOpenAI ? T("Paste your OpenAI API key (platform.openai.com)")
                                                                                 : T("Paste your Gemini API key (aistudio.google.com)"),
                                 key, ImGuiInputTextFlags_Password);
        ImGui::PopID();
    }
    if (svc == kMyMemory)
        note(forCaptions ? "MyMemory, no sign-up. Its 5,000 characters a day last only minutes of steady captions."
                         : "MyMemory, no sign-up. About 5,000 characters a day, and rougher wording.");
    else if (svc == kDeepL)
        note("Accurate, textbook wording. A free DeepL API key covers 500,000 characters a month.");
    else if (svc == kMicrosoft) {
        note("Accurate, textbook wording in 100+ languages. A free Azure key covers 2 million characters a month.");
        if (!c.msKey.empty()) {
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::InputTextWithHint("##msregion2", T("Region, only if Azure shows one (like westus)"), &c.msRegion);
        }
    } else if (svc == kOtherAi) {
        if (const OtherAiPreset* p = otherAiPreset(c)) {  // its key, and that's it: the address and the model come with it
            note(p->what);
            otherAiCheck(c);
            if (moreRow("##otheradv", "Model and address", "Change the model, or use the address your account was given")) otherAiAdvanced(c, gUi && gUi->showKey);
        } else {
            if (c.otherProvider != "custom") otherAiUse(c, nullptr);
            note("Any AI service with an OpenAI-style address. Fill in its address, key and model.");
            otherAiAdvanced(c, gUi && gUi->showKey);
            otherAiCheck(c);
        }
        note("The service bills your own account. CIMA Box can't see its prices, so the Usage page counts its lines, not money.");
    } else if (svc == kLocal) {
        note("An AI that runs on this PC: free, private, no key, and it works offline once downloaded.");
        localModels(c);
        // Small models are at their best in the big languages. For the others, said up front.
        if (!forCaptions) {
            static const std::string kWellKnown = " en es pt fr de it nl ru uk pl cs sv da no fi el tr ar he fa hi bn ur ta te mr id ms vi th fil ja ko zh yue ro hu bg hr sr sk ca ";
            const Language* to = findLanguage(c.targetLang);
            const bool known = !to || kWellKnown.find(" " + std::string(to->code) + " ") != std::string::npos;
            if (!known) {
                char b[300];
                std::snprintf(b, sizeof(b), TF("Local models are best at widely spoken languages. %s may come out rough or wrong here; an API key does it much better."), T(to->name));
                note(b, kBusy);
            }
        }
    } else
        note(forCaptions ? "An AI that understands slang, so captions read the way people meant them."
                         : "An AI that says it the way a native speaker would, slang included. If it takes longer than the "
                           "time limit, that phrase uses DeepL (or Free) instead.");
    if (!forCaptions) {
        toggleRow("Show what my translated line means", &c.showMeaning);
        note("Under \"They heard\", the line is put back into your language by a plain translator, so you can see "
             "it says what you meant. The voice doesn't wait for it.");
        note("Uses extra translation characters: every line is translated a second time. The free translator goes first "
             "(about 5,000 characters a day), then your Microsoft or DeepL key. No AI tokens and no ElevenLabs credits.",
             c.showMeaning ? kBusy : kMuted);
    }
    if (!ai) return;

    if (ai && c.deeplKey.empty() && svc != kLocal)
        note("Tip: add a DeepL key in Settings too. It steps in when the AI is slow.");
    // A key for a second AI: it can cover the lines this one says no to or fails on.
    int otherAis = 0;
    for (int other : {kClaude, kGemini, kOpenAI})
        if (other != svc && !(other == kClaude ? c.claudeKey : other == kGemini ? c.geminiKey : c.openaiKey).empty())
            ++otherAis;
    if (otherAis > 0 && svc == kLocal) {
        toggleRow("Use my AI key as a backup", &c.aiBackup);
        note("Only for lines the local model says no to or fails on, so the key is hardly used.");
    } else if (otherAis > 0) {
        toggleRow("Use my other AI key as a backup", &c.aiBackup);
        note("Only for lines this AI says no to or fails on, never just slow ones, so no line is paid for twice.");
    }
    // A model on this PC that's downloaded can take the lines an online AI says no to.
    if (svc != kLocal && gUi) {
        bool have = false;
        for (const LocalModelState& ms : gUi->local.models) have = have || ms.stage == kModelInstalled;
        if (have) {
            toggleRow("Send lines this AI declines or is too slow for to my local model", &c.localOnDecline);
            note(c.localOnDecline ? "The local model stays loaded for this, so it uses your graphics card's memory while you play. "
                                    "If it says no or is too slow as well, DeepL, Microsoft or Free translate the line as before."
                                  : "Off: those lines go to DeepL, Microsoft or Free.");
        }
    }
    if (!forCaptions) {
        fieldLabel("How you talk");
        static const char* const kLevels[] = {"Polite", "Casual", "Very casual", "My own"};
        segmented("##level", kLevels, 4, &c.speechLevel);
        if (c.speechLevel == kLevelCustom) {
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::InputTextWithHint("##customstyle", T("Describe how you talk"), &c.customStyle);
            const bool described = c.customStyle.find_first_not_of(" \t") != std::string::npos;
            note(described ? "Said your way. Describe who you're talking to, it works best: \"like my best friend\"."
                           : "For example: laid back and a bit sarcastic, like talking to a close friend while gaming.");
        } else {
            note(c.speechLevel == kLevelPolite ? "Friendly and respectful, like with someone you just met in a lobby."
                 : c.speechLevel == kLevelCasual ? "Like talking with a friend you hang out with a lot."
                                                 : "Like your closest friend: loose, slang, swearing kept.");
        }
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputTextWithHint("##persona", T("Sound like... (optional)"), &c.persona);
        if (c.persona.empty()) note("For example: a guy in his 20s from Seoul. Region and age change the slang.");
        else note("Describe a person here, not what to do. For instructions like \"more slang\", pick My own above.");
        toggleRow("Match how they talk to me", &c.mirror);
        note(c.mirror ? "Uses the last few lines from the Listen captions to pick up their words. Your style above "
                        "stays; it only leans a little toward theirs. Needs Listen on."
                      : "Translates each phrase on its own.");
    }
    // Speed, all in one place. None of these change the instructions the AI gets: the dialect and the
    // speech level stay as they are, except where the note says otherwise.
    // Folded away like the other panels' extras: the service and how you talk are what most people set.
    if (!moreRow("##moretranslate", "More translation settings", "Faster translations, time limit, AI model")) return;
    subheading("Faster translations");
    if (!forCaptions && c.runMode == kModeEleven) {  // both lean on Live transcription, which is ElevenLabs'
        toggleRow("Say each sentence as soon as it's finished", &c.speakSentences);
        note(!c.speakSentences ? "Off: several sentences said without a pause are translated and spoken together."
             : c.liveStt       ? "When you say several sentences in a row, the first is translated and spoken while you're still on the next. "
                                 "New: if words go missing between sentences, turn it off."
                               : "Needs Live transcription (Microphone).");
        if (c.speakSentences && !c.liveStt) {
            ImGui::PushID("sentlive");
            if (button("Turn on Live transcription")) c.liveStt = true;
            ImGui::PopID();
        }
        toggleRow("Start translating before I finish talking", &c.earlyTranslate);
        note(!c.earlyTranslate ? "Off: a line is translated once you've finished it."
             : c.liveStt       ? "During the pause at the end of a sentence, the words so far are translated ahead of time. They're "
                                 "used only if you really had finished, so the voice says the same thing, sooner. If you go on "
                                 "talking, that request is thrown away: it can cost up to two extra AI requests per line. Lines that used it say "
                                 "\"Translated (early)\"."
                               : "Only helps sentences that wait for their rest right now. Turn on Live transcription (Microphone) "
                                 "for the full effect. If you go on talking, the early request is thrown away and still costs tokens.");
        if (c.earlyTranslate && !c.liveStt) {
            ImGui::PushID("earlylive");
            if (button("Turn on Live transcription")) c.liveStt = true;
            ImGui::PopID();
        }
    }
    toggleRow("Read the AI's answer as it arrives", &c.aiStream);
    note(c.aiStream ? "An answer that has begun by the time limit gets a moment more to finish, instead of being dropped for a "
                      "plain translation. Same words, same dialect, same speech level. Nothing is used before it's whole."
                    : "Off: an answer that isn't finished at the time limit is dropped.");
    if (c.translateService == kGemini || c.translateService == kOpenAI) {
        toggleRow("Faster service tier (costs more)", &c.aiPriority);
        note("Gemini and OpenAI answer sooner on their priority tier, at a higher price per token (up to double). Gemini only "
             "has it for paid projects. If your account or model doesn't have it, CIMA Box carries on without it.");
    }
    toggleRow("Remember repeated lines", &c.rememberLines);
    note("A short line this AI already translated, with the same settings, is answered at once and costs nothing. It comes out "
         "the same way every time, whatever the conversation around it. Forgotten when CIMA Box closes.");
    if (!c.deeplKey.empty() || !c.msKey.empty() || !c.niuKey.empty()) {
        toggleRow("Short lines skip the AI", &c.shortToPlain);
        note("Lines of one to three words go straight to DeepL or Microsoft: much faster, but in the standard language, without "
             "your dialect or speech level.");
    }
    float seconds = c.aiTimeoutMs / 1000.f;
    if (sliderF("Time limit", &seconds, 0.8f, 4.f, "%.1f s")) c.aiTimeoutMs = int(seconds * 1000.f + 0.5f);
    if (c.translateService == kLocal) {  // its model is picked above, by name
        note("A local model gets at least 5 seconds: its first lines are slow, then it speeds up.");
        return;
    }
    if (c.translateService == kOtherAi) return;  // its model is picked above too
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    const bool open = ImGui::TreeNodeEx(T(forCaptions ? "AI model##listenmodel" : "AI model##voicemodel"),
                                        ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth);
    ImGui::PopStyleColor(2);
    if (open) {
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (c.translateService == kClaude) ImGui::InputText("##claudemodel", &c.claudeModel);
        else if (c.translateService == kOpenAI) ImGui::InputText("##openaimodel", &c.openaiModel);
        else ImGui::InputText("##geminimodel", &c.geminiModel);
        note(c.translateService == kClaude   ? "claude-haiku-5-5 is the fastest. claude-sonnet-5-5 words things a bit better, but is slower."
             : c.translateService == kOpenAI ? "gpt-6-luna is the fastest and cheapest. gpt-6.2-sol words things a bit better, but is slower and costs more."
                                             : "gemini-3.5-flash-lite is the fastest. gemini-3.6-flash words things a bit better, but is slower.");
    }
}

// Translate to: which regional way of speaking (Mexican Spanish, Kuwaiti Arabic...).
void dialectPicker(Settings& c) {
    const std::vector<const Variety*> list = varietiesOf(c.targetLang);
    std::string& id = c.variety[c.targetLang];
    const Variety* cur = findVariety(id);
    if (cur && cur->lang != c.targetLang) cur = nullptr;
    const bool custom = id == "custom";
    fieldLabel("Dialect");
    std::string preview = custom ? T("Other (type it)") : cur ? T(cur->name) : T("Standard");
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##dialect", preview.c_str(), ImGuiComboFlags_HeightLarge)) {
        if (ImGui::Selectable(T("Standard"), !custom && !cur)) id.clear();
        for (const Variety* v : list) {
            ImGui::PushID(v->id);
            if (ImGui::Selectable(T(v->name), cur == v)) id = v->id;
            ImGui::PopID();
        }
        if (ImGui::Selectable(T("Other (type it)"), custom)) id = "custom";
        ImGui::EndCombo();
    }
    if (custom) {
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputTextWithHint("##customdialect", T("For example ar-KW, or Rioplatense"), &c.customVariety[c.targetLang]);
    }
    if (id.empty()) c.variety.erase(c.targetLang);
    const bool ai = isAiService(c.translateService);
    if (!ai && (custom || cur))
        note("Dialects need Claude, Gemini or OpenAI. DeepL and Free use the standard language (DeepL knows a few regional "
             "spellings, like Latin American Spanish or Brazilian Portuguese).", kBusy);
    else if (custom || cur)
        note("The words come out in this dialect. The accent comes from the voice: for the real thing, pick a voice "
             "from that region.");
}

const char* const kTalkingLabels[] = {"Auto (their voice)", "Don't know", "A guy", "A girl", "A group"};

// "I am" and "Talking to": for languages whose words change with gender.
void genderPicker(UiModel& m) {
    Settings& c = m.cfg;
    fieldLabel("I am");
    static const char* const kMe[] = {"Not set", "A man", "A woman", "Nonbinary"};
    segmented("##mygender", kMe, 4, &c.myGender);
    // DeepL, Microsoft and Free word a line the same way whoever says it: say so here, where it is set,
    // and not only in Settings.
    if (!isAiService(c.translateService))
        note("Only an AI translator (Claude, Gemini, OpenAI or a model on this PC) follows these two. The translation service "
             "you picked words a line the same way for everyone.", kBusy);
    fieldLabel("Talking to");
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##talkingto", T(kTalkingLabels[c.talkingTo]))) {
        for (int i = 0; i < kTalkCount; ++i)
            if (ImGui::Selectable(T(kTalkingLabels[i]), c.talkingTo == i)) c.talkingTo = i;
        ImGui::EndCombo();
    }
    if (c.talkingTo == kTalkAuto) {
        if (m.talkingGuessed)
            note(m.talkingResolved == kListenerMan ? "Right now: a guy, guessed from the last voice Listen heard."
                                                   : "Right now: a girl, guessed from the last voice Listen heard.", kSignal);
        else
            note("Can't tell yet: it goes by the last voice Listen heard, so turn Listen on. Until then, wording that "
                 "fits anyone.");
    }
    char b[400];
    std::snprintf(b, sizeof(b), TF("Switch it fast with your hotkey (%s) or from the CIMA Box tab in the SteamVR menu."),
                  c.talkKey ? keyName(c.talkKey).c_str() : T("set one in Settings"));
    note(b);
}

// A button that waits for the next key press. `which` tells two binders apart.
void keyBinder(UiModel& m, int which, int& key) {
    const bool mine = m.binding && m.bindingWhich == which;
    const float clearW = em() * 4.2f;
    const std::string label = mine ? std::string(T("Press a key or mouse button")) : key ? keyName(key) : std::string(T("Not set"));
    ImGui::PushID(which);
    if (button((label + "##bind").c_str(), false, ImGui::GetContentRegionAvail().x - clearW - ImGui::GetStyle().ItemSpacing.x)) {
        m.binding = true;
        m.bindArmed = false;
        m.bindingWhich = which;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(key == 0 && !mine);
    if (button(mine ? "Cancel" : "Clear", false, clearW)) {
        if (!mine) key = 0;
        m.binding = false;
    }
    ImGui::EndDisabled();
    ImGui::PopID();
    if (mine) {
        const int k = scanKey();
        if (!m.bindArmed) m.bindArmed = (k == 0);  // wait until whatever was held is released
        else if (k != 0) { key = k; m.binding = false; }
    }
}

void beginPanel(const char* id, ImVec2 size, const char* title, bool fitHeight = false) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(em() * 1.05f, em() * 0.9f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));  // its shade sets it apart; no outline needed
    ImGui::BeginChild(id, fitHeight ? ImVec2(size.x, 0) : size, ImGuiChildFlags_Borders | (fitHeight ? ImGuiChildFlags_AutoResizeY : 0));
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    const bool glow = jumpAnchor(title);
    cardTitle(title);
    if (glow) jumpGlow(ImGui::GetItemRectMin(), ImVec2(ImGui::GetItemRectMin().x + ImGui::GetContentRegionAvail().x, ImGui::GetItemRectMax().y));
    gap(0.4f);
}

// "Chatbox only, no voice": on switches the chatbox on with it, showing the translation and your own words.
void setChatOnly(Settings& c, bool on) {
    c.chatOnly = on;
    if (!on) return;
    c.chatbox = true;
    if (c.chatboxShow == kShowSaid) c.chatboxShow = kShowBoth;
}

constexpr int kIconLogo = 1000;  // a setup card's icon: kIconLogo + a ProviderLogo shows that provider's logo

// A provider's logo as a rounded square of side `size`, centred on `c`. False when it isn't there (draw a symbol instead).
bool providerLogo(ImDrawList* dl, int logo, ImVec2 c, float size) {
    if (logo < 0 || logo >= kProviderLogoCount) return false;
    const uint64_t tex = gProviderLogoTex[logo][size < em() * 1.8f ? 1 : 0];
    if (!tex) return false;
    const float h = std::floor(size * 0.5f);
    dl->AddImageRounded(ImTextureRef(ImTextureID(tex)), ImVec2(std::floor(c.x) - h, std::floor(c.y) - h), ImVec2(std::floor(c.x) + h, std::floor(c.y) + h),
                        ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, size * 0.24f);
    return true;
}

// A smaller heading inside a panel, with a little room above it.
void subheading(const char* text) {
    gap(0.75f);
    {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddLine(p, ImVec2(p.x + ImGui::GetContentRegionAvail().x, p.y), col(kLine));
    }
    gap(0.65f);
    const bool glow = jumpAnchor(text);
    heading(text, 1.12f);
    if (glow) jumpGlow(ImGui::GetItemRectMin(), ImVec2(ImGui::GetItemRectMin().x + ImGui::GetContentRegionAvail().x, ImGui::GetItemRectMax().y));
    gap(0.1f);
}

// The less-used settings of a section, folded under one row that says what's inside, so the
// everyday ones stay easy to see. Open or closed is remembered while the app runs. Finding a
// setting (search) opens it, since the setting may be in there.
bool moreRow(const char* id, const char* label, const char* inside) {
    ImGuiStorage* st = ImGui::GetStateStorage();
    const ImGuiID key = ImGui::GetID(id);
    bool open = st->GetBool(key, false);
    if (!gJump.want.empty()) open = true;
    gap(0.55f);
    const float w = ImGui::GetContentRegionAvail().x, h = em() * (open ? 2.0f : 2.9f);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::PushID(id);
    if (ImGui::InvisibleButton("##more", ImVec2(w, h))) open = !open;
    const bool hot = ImGui::IsItemHovered();
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float r = em() * 0.5f;
    dl->AddRect(p, ImVec2(p.x + w, p.y + h), col(hot ? kMuted : kLine), r, 0, 1.3f);
    const float tx = p.x + em() * 0.8f;
    ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase);
    const char* title = T(open ? "Fewer settings" : label);
    dl->AddText(ImVec2(tx, p.y + (open ? (h - em()) * 0.5f : em() * 0.45f)), col(hot ? kSignal : kText), title);
    ImGui::PopFont();
    if (!open) {
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.86f);
        dl->PushClipRect(p, ImVec2(p.x + w - em() * 2.f, p.y + h), true);
        dl->AddText(ImVec2(tx, p.y + em() * 1.55f), col(kMuted), T(inside));
        dl->PopClipRect();
        ImGui::PopFont();
    }
    // A chevron on the right: down when closed, up when open.
    const ImVec2 c(p.x + w - em() * 1.0f, p.y + h * 0.5f);
    const float s = em() * 0.3f, d = open ? -1.f : 1.f;
    dl->AddLine(ImVec2(c.x - s, c.y - s * 0.5f * d), ImVec2(c.x, c.y + s * 0.5f * d), col(hot ? kSignal : kMuted), 1.8f);
    dl->AddLine(ImVec2(c.x, c.y + s * 0.5f * d), ImVec2(c.x + s, c.y - s * 0.5f * d), col(hot ? kSignal : kMuted), 1.8f);
    st->SetBool(key, open);
    if (open) gap(0.2f);
    return open;
}

// "Unload everything and close": the way out when a local model is stuck. Pressed twice, so it isn't hit by accident.
void unloadAndCloseButton(UiActions& act, float width) {
    static double armedUntil = 0;
    const bool armed = ImGui::GetTime() < armedUntil;
    jumpAnchor("Unload everything and close");
    if (armed) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(kDanger.x, kDanger.y, kDanger.z, 0.3f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(kDanger.x, kDanger.y, kDanger.z, 0.45f));
    }
    const bool pressed = button(armed ? "Press again to close CIMA Box##unload" : "Unload everything and close##unload", false, width);
    if (armed) ImGui::PopStyleColor(2);
    if (pressed) {
        if (armed) act.unloadAndClose = true;
        else armedUntil = ImGui::GetTime() + 4.0;
    }
}

// ---------------------------------------------------------------- the three stages

// A controller button (SteamVR) as push to talk as well. Shown under My voice > Microphone and on the VR tab.
void vrPttButton(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    toggleRow("A VR controller button too", &c.vr.pttButton);
    if (!c.vr.pttButton) return;
    const VrState& v = m.vr;
    const char* state = !v.connected ? v.status.c_str() : v.button.empty() ? "Connecting to SteamVR" : v.button.c_str();
    const ImVec4 sc = !v.connected ? kMuted : v.buttonDown ? kSignal : v.buttonBound ? kText : kBusy;
    ImGui::TextColored(sc, "%s", T(state));
    ImGui::BeginDisabled(!v.connected);
    if (button("Pick the button")) act.openVrBindings = true;
    ImGui::EndDisabled();
    note(v.connected ? "Opens SteamVR's controller bindings for CIMA Box: choose \"Push to talk\" and press the button you want. "
                       "The game still gets that button too, so pick one it doesn't use much (like a thumbstick click)."
                     : "Start SteamVR, then pick the button here.");
    toggleRow("Buzz when recording starts and stops", &c.vr.buzz);
}

void inputPanel(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    fieldLabel("Microphone");
    if (deviceCombo("##mic", m.inputDevices, c.inDevice)) act.reopenInput = true;

    meter(m.levelDb, m.meterDb, c.thresholdDb, m.recording, c.activation == kVoiceActivity);

    fieldLabel("Start talking by");
    static const char* const kModes[] = {"Voice activation", "Push to talk"};
    segmented("##activation", kModes, 2, &c.activation);

    if (c.activation == kVoiceActivity) {
        sliderF("Opens above", &c.thresholdDb, -70.f, 0.f, "%.0f dB");
        note("Set the marker just right of where the meter sits when you are silent.");
    } else {
        fieldLabel("Key");
        keyBinder(m, 0, c.pttKey);
        note(kGlobalHotkey ? "Works while another window has focus. Recording runs a moment past release so the last word isn't cut."
                           : "Works while this window has focus. Recording runs a moment past release so the last word isn't cut.");
        fieldLabel("Hold or tap");
        static const char* const kHow[] = {"Hold the key", "Tap to start and stop"};
        int how = c.pttTap ? 1 : 0;
        if (segmented("##ptthow", kHow, 2, &how)) c.pttTap = how == 1;
        note(c.pttTap ? "Tap once to start recording and again to stop. Handy for long stories, or a VR button."
                      : "Records while you hold it down.");
        vrPttButton(m, act);
        fieldLabel(c.pttTap ? "While not recording" : "While not holding the key");
        static const char* const kUp[] = {"Silent", "My real voice"};
        int up = c.pttRealVoice ? 1 : 0;
        if (segmented("##pttup", kUp, 2, &up)) c.pttRealVoice = up == 1;
        note(c.pttRealVoice ? "People hear your own voice. Hold the key for a line in the new voice: your mic goes quiet from the press until that line has played."
                            : "People hear nothing until you hold the key, then only the new voice.");
    }
    if (!moreRow("##moremic", "More microphone settings",
                 c.activation == kVoiceActivity ? "Pause length, sentence wait, longest phrase, live transcription"
                                                : "Longest phrase, live transcription"))
        return;
    if (c.activation == kVoiceActivity) {
        sliderI("Pause that ends a phrase", &c.holdMs, 150, 1500, "%d ms");
        note("Shorter replies sooner, but splits sentences at small pauses.");
        sliderI("Wait for the rest of a sentence", &c.sentenceWaitMs, 0, 2000, c.sentenceWaitMs > 0 ? "%d ms" : "Off");
        note(c.sentenceWaitMs > 0
                 ? "When you pause mid-sentence (after a comma, \"and\", \"because\"...), Translate and Re-speak wait up to this long for you to go on, then say the whole sentence at once. Finished sentences never wait. Raise it if you often pause to think."
                 : "Off: a pause ends a phrase even mid-sentence. Sentences cut by a phrase that runs too long are still kept whole.");
    }
    sliderI("Longest phrase", &c.maxSeconds, 3, 30, "%d s");
    if (c.runMode == kModeEleven) {  // ElevenLabs only
    toggleRow("Live transcription", &c.liveStt);
    note(c.liveStt
             ? "Translate and Re-speak: your voice goes to ElevenLabs while you talk, so your words are ready the moment you stop, and \"You said\" fills in as you speak. If it has any problem, that phrase is uploaded the regular way. New in 3.0."
             : "Translate and Re-speak: send your voice to ElevenLabs while you talk, so the words are ready the moment you stop (a little less delay). New in 3.0.");
    }
}

void voicePanel(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    const bool local = c.runMode == kModeLocal;
    if (local) {
        static const char* const kLocalEngines[] = {"Changer", "Re-speak", "Translate"};
        if (kCloneLocally) {
            segmented("##engine", kLocalEngines, 3, &c.engine);
        } else {  // no voice changer on this PC for now
            int e = c.engine == kRespeak ? 0 : 1;
            if (segmented("##engine", kLocalEngines + 1, 2, &e) || c.engine == kVoiceChanger) c.engine = e == 0 ? kRespeak : kTranslate;
        }
        note(c.engine == kVoiceChanger ? "Your own words and timing, in the voice of one of your recordings. Made on this PC."
             : c.engine == kRespeak    ? "Writes down what you say, then a voice on this PC reads it."
                                       : "Writes down what you say, translates it, then a voice on this PC reads it.");
        const bool noHear = !m.hearPack.installed(), noSpeak = (c.localEngine == 0 && m.speakPack.stage != kSpeakInstalled) || (c.localEngine == 4 && m.omniPack.stage != kChatterInstalled) ||
                                                    (c.localEngine == 5 && std::none_of(m.qwen.models.begin(), m.qwen.models.end(), [&](const QwenModelState& s) { return s.id == m.qwenUse && s.stage == kQwenInstalled; }));
        if (noHear || noSpeak) {
            note(noHear && noSpeak ? "Not set up yet: hearing and speaking both need a download first."
                 : noHear          ? "Not set up yet: hearing needs a download first."
                                   : "Not set up yet: speaking needs a download first.", kDanger);
            if (button("Set up Local Voice", true)) c.page = kPageLocal;
        }
        fieldLabel("Voice");
        voiceCombo(m);
        const bool mine = kCloneLocally && c.localMatch && !m.matchPack.voiceName.empty();
        if (c.localEngine == 5) note(m.matchPack.voiceName.empty() ? "Qwen3-TTS's own voice. Record yours on the \"Local Voice\" page to sound like you."
                                                                   : "Qwen3-TTS, cloning your recording.");
        else if (c.localEngine == 4) note(m.matchPack.voiceName.empty() ? "OmniVoice's own voice. Record yours on the \"Local Voice\" page to sound like you."
                                                                   : "OmniVoice, cloning your recording.");
        else if (c.localEngine == 1) note("The voice comes from your voice program (set up on the \"Local Voice\" page).");
        else if (!kCloneLocally) note("One of the ten built-in voices. For a voice cloned from a recording, pick OmniVoice on the \"Local Voice\" page.");
        else if (c.engine == kVoiceChanger && !mine) note("The voice changer needs one of your recordings as the voice. Record or add one on the \"Local Voice\" page, then pick it here.", kDanger);
        else note(mine ? "One of your recordings: the voice is remade to sound like it." : "One of the ten voices on this PC. Your recordings from the \"Local Voice\" page show up here too.");
        if (c.engine == kVoiceChanger) return;  // no words involved
        fieldLabel("I speak");
        languageCombo("##spoken", c.spokenLang, true);
        if (c.engine == kRespeak) return;  // it speaks the language it heard
        fieldLabel("Translate to");
        languageCombo("##target", c.targetLang, false, c.ttsModel);
        if (Speak* sp = speakEngine(); sp && m.speakPack.stage == kSpeakInstalled && !sp->speaks(c.targetLang))
            note(c.targetLang.rfind("zh", 0) == 0 ? "Chinese needs its own voice: add it on the \"Local Voice\" page."
                                                  : "Local Voice can't speak this language yet. Pick another one, or switch to ElevenLabs.", kDanger);
        dialectPicker(c);
        translationService(c, false);
        return;
    }
    static const char* const kEngines[] = {"Changer", "Re-speak", "Translate"};
    if (c.runMode == kModeFish) {  // Fish Audio has no voice changer
        int e = c.engine == kRespeak ? 0 : 1;
        if (segmented("##engine", kEngines + 1, 2, &e) || c.engine == kVoiceChanger) c.engine = e == 0 ? kRespeak : kTranslate;
    } else {
        segmented("##engine", kEngines, 3, &c.engine);
    }
    note(c.engine == kVoiceChanger ? "Keeps your own timing and emotion. The quickest mode."
         : c.engine == kRespeak    ? "Writes down what you say, then the voice reads it."
                                   : "Writes down what you say, translates it, then the voice reads it.");
    if (c.engine == kVoiceChanger && c.runMode == kModeEleven)
        note("Costs the most: the changer is charged for every second of sound, far more than the other two modes for the same talking.", kBusy);

    fieldLabel("Voice");
    voiceCombo(m);
    if (m.voices.empty()) {
        if ((c.runMode == kModeFish ? c.fishKey : c.apiKey).empty()) {
            note(c.runMode == kModeFish ? "Add your Fish Audio API key in Settings (bottom left) to see your voices."
                                        : "Add your ElevenLabs API key in Settings (bottom left) to see your voices.");
        } else {
            ImGui::BeginDisabled(m.loading);
            if (button(m.loading ? "Loading voices" : "Load voices and models", true)) act.loadCatalog = true;
            ImGui::EndDisabled();
        }
    }
    if (c.runMode == kModeFish) fishVoiceAdder(m);
    if (c.engine != kVoiceChanger) {
        fieldLabel("I speak");
        languageCombo("##spoken", c.spokenLang, true);
    }
    if (c.engine == kTranslate) {
        fieldLabel("Translate to");
        languageCombo("##target", c.targetLang, false, c.ttsModel);
        dialectPicker(c);
        translationService(c, false);
    }
    if (c.engine != kVoiceChanger) {
        gap(0.2f);
        toggleRow("Carry my emotion", &c.emotion);
        if (c.emotion) {
            static const char* const kStrengths[] = {"Subtle", "Strong"};
            segmented("##emotionstrength", kStrengths, 2, &c.emotionStrength);
            note(c.emotionStrength == kEmotionStrong ? "Picks up smaller changes in your voice."
                                                     : "Only picks up clear changes in your voice.");
            if (modelTakesTags(c.ttsModel))
                note("Follows the words you stress, words you draw out, your pauses, laughs, and how each part of a "
                     "sentence was said: excited, whispered, shouted, hesitant, rushed, slow, sad, flat. It compares you "
                     "with your own usual voice and how much it normally varies, so it works on any mic. Adds no delay.");
            else {
                note("This model would read tags out loud and spell out capitals, so only pauses, questions and drawn-out "
                     "words carry over. Pick a v3 or v4 model for the full effect.",
                     kBusy);
                note("The model is picked under More voice settings, just below.");
            }
            // The laugh and cough recogniser gets itself; this only says so while it does, or if it couldn't.
            if (modelTakesTags(c.ttsModel) && c.liveStt) {
                if (m.soundPack.stage == kSoundIdDownloading)
                    note("Getting the laugh and cough recogniser (about 40 MB, once). Until it's here, laughs and coughs "
                         "aren't picked up while live transcription is on.", kBusy);
                else if (!m.soundPack.error.empty())
                    note("Laughs and coughs aren't picked up while live transcription is on: the recogniser couldn't be "
                         "downloaded or loaded on this PC. CIMA Box tries again the next time it starts.", kBusy);
            }
            if (!c.baseline.ready()) {
                char b[320];
                std::snprintf(b, sizeof(b), TF("Learning your usual voice. Phrases still needed (just talk normally): %d"),
                              VoiceBaseline::kReady - c.baseline.phrases);
                note(b);
            }
            if (button("Relearn my usual voice")) act.resetBaseline = true;
            note("It keeps learning as you talk, and relearns the mic part by itself when you switch microphones.");
        } else {
            note("Off: the voice reads only your words, in its own tone.");
        }
    }
    if (!moreRow("##morevoice", "More voice settings",
                 c.engine == kVoiceChanger ? "Model, fine-tuning the voice"
                 : c.engine == kTranslate  ? "Model, a voice per language, gender, fine-tuning"
                                           : "Model, fine-tuning the voice"))
        return;
    if (c.engine == kTranslate) {
        toggleRow("A voice for each language", &c.voicePerLanguage);
        if (c.voicePerLanguage) note("Picking another language brings back the voice you last used with it.");
    }

    fieldLabel("Model");
    modelCombo(m.models, c.engine == kVoiceChanger, c.engine == kVoiceChanger ? c.stsModel : c.ttsModel);
    const bool changer2 = c.engine == kVoiceChanger && c.runMode == kModeEleven && changerV2(c.stsModel);
    if (changer2)
        note("Voice Changer v2 follows your tone, rhythm and laughs more closely than v1. "
             "Each phrase takes a little under a second longer to come back.");

    if (c.engine == kTranslate) {
        if (isAiService(c.translateService)) {
            subheading("Gender");
            note("Many languages change words for who is speaking and who is listening (cansado / cansada).");
            genderPicker(m);
        }
    }
    const bool sts = c.engine == kVoiceChanger;
    const bool v4 = !sts && c.ttsModel.find("v4") != std::string::npos;
    if (changer2) {
        subheading("Voice Changer v2");
        toggleRow("Expressive", &c.vs.changerExpressive);
        if (c.vs.changerExpressive) {
            note("For singing, character voices and big performances. Follows your pitch closely and keeps your key.");
            sliderF("Pitch", &c.vs.changerPitch, -24.f, 24.f, "%+.0f");
            note("Moves the voice up or down, in semitones. 12 is one octave.");
        } else {
            note("Off: what you say is fitted into the voice's own range.");
            sliderF("Melody", &c.vs.changerMelody, 0.f, 1.f, "%.2f");
            note("0 keeps your own intonation. 1 uses the voice's.");
            sliderF("Cadence", &c.vs.changerCadence, 0.f, 1.f, "%.2f");
            note("Moves your timing toward the voice's own pace and pauses.");
            static const std::string kAccentIds[] = {"", "american", "british", "australian", "canadian", "indian", "nigerian", "scottish", "south_african"};
            static const char* const kAccentNames[] = {"No accent picked", "American", "British", "Australian", "Canadian", "Indian", "Nigerian", "Scottish", "South African"};
            int accent = 0;
            for (int k = 1; k < 9; ++k)
                if (c.vs.changerAccent == kAccentIds[k]) accent = k;
            fieldLabel("Accent");
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::BeginCombo("##changeraccent", T(kAccentNames[accent]))) {
                for (int k = 0; k < 9; ++k)
                    if (ImGui::Selectable(T(kAccentNames[k]), k == accent)) c.vs.changerAccent = kAccentIds[k];
                ImGui::EndCombo();
            }
            sliderF("Accent strength", &c.vs.changerAccentStrength, 0.f, 1.f, "%.2f");
            note("0 keeps your own accent. 1 takes on the accent in full.");
        }
        toggleRow("Remove background noise", &c.removeNoise);
        note("Audio quality is under More output settings. Best plays Voice Changer v2 at its full 48 kHz.");
    }
    gap(0.3f);
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0, 0, 0, 0));
    const bool tune = ImGui::TreeNodeEx(T("Fine-tune the voice##tune"), ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth);
    ImGui::PopStyleColor();
    if (!tune) {
        note("Stability, similarity, style, speed and more. The defaults suit most voices.");
        return;
    }
    sliderF("Stability", &c.vs.stability, 0.f, 1.f, "%.2f");
    sliderF("Similarity", &c.vs.similarity, 0.f, 1.f, "%.2f");
    ImGui::BeginDisabled(v4 || changer2);
    sliderF("Style", &c.vs.style, 0.f, 1.f, "%.2f");
    if (!sts) sliderF("Speed", &c.vs.speed, 0.7f, 1.2f, "%.2f");
    toggleRow("Speaker boost", &c.vs.speakerBoost);
    ImGui::EndDisabled();
    if (sts && !changer2) toggleRow("Remove background noise", &c.removeNoise);
    if (changer2) note("Voice Changer v2 doesn't use Style or Speaker boost.");
    if (v4) note("v4 models take stability and similarity (plus clone strength for professional clones).");

    // Clone strength: Eleven v4 with a professional voice clone only.
    bool professional = false;
    for (const Voice& v : m.voices) professional = professional || (v.id == c.voiceId && v.category == "professional");
    if (v4 && professional) {
        toggleRow("Set clone strength", &c.vs.setCloneStrength);
        if (c.vs.setCloneStrength) {
            sliderF("Clone strength", &c.vs.cloneStrength, 0.f, 1.f, "%.2f");
            note("Higher follows your training recordings more closely; lower smooths the voice and lets it act more. "
                 "ElevenLabs suggests 0 for most voices, 0.5 for strong accents or unusual voices.");
        } else {
            note("Off: uses the clone strength saved with this voice on ElevenLabs.");
        }
    }

    gap(0.2f);
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    const bool open = ImGui::TreeNodeEx(T("Voice and model IDs"), ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth);
    ImGui::PopStyleColor(2);
    if (open) {
        fieldLabel("Voice ID");
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputText("##voiceid", &c.voiceId);
        fieldLabel("Model ID");
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputText("##modelid", sts ? &c.stsModel : &c.ttsModel);
    }
}

void outputPanel(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    fieldLabel("Send the new voice to");
    if (deviceCombo("##out", m.outputDevices, c.outDevice)) act.reopenOutput = true;
    note("For Discord or a game, pick a virtual cable here and choose the same cable as the microphone there.");
    {
        const bool glow = jumpAnchor("Check my setup");
        if (button("Check my setup", false, ImGui::CalcTextSize(T("Check my setup")).x + em() * 2.4f)) act.startCheck = true;
        if (glow) jumpGlow(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        ImGui::SameLine(0, em() * 0.6f);
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(kMuted, "%s", T("A one-minute test of your mic, cable and keys."));
    }
    sliderF("Volume##outvol", &c.outVolume, 0.f, 2.f, "%.0f%%", 100.f);

    gap(0.1f);
    if (toggleRow("Hear it yourself too", &c.monitor)) act.reopenMonitor = true;
    if (c.monitor) {
        if (deviceCombo("##mon", m.outputDevices, c.monDevice)) act.reopenMonitor = true;
        sliderF("Volume##monvol", &c.monVolume, 0.f, 2.f, "%.0f%%", 100.f);
    }

    gap(0.3f);
    toggleRow("Show in VRChat chatbox", &c.chatbox);
    if (c.engine != kVoiceChanger) {  // (Changer has no text of its own: there the voice is the point)
        bool only = c.chatbox && c.chatOnly;
        if (toggleRow("Chatbox only, no voice", &only)) setChatOnly(c, only);
        note(only ? "Your words are written down, translated and shown above your avatar; the new voice stays silent, so nothing is spent on speaking. "
                    "People hear your own voice as it is."
                  : "Translate what you say into the chatbox and keep talking in your own voice.");
    }
    if (c.chatbox) {
        static const char* const kShow[] = {"What I said", "Spoken as", "Both", "My own"};
        segmented("##chatboxshow", kShow, 4, &c.chatboxShow);
        if (c.chatboxShow == kShowCustom) {
            ImGui::InputTextMultiline("##chatboxformat", &c.chatboxFormat, ImVec2(-FLT_MIN, ImGui::GetTextLineHeight() * 3.5f));
            note("Write it your way: {said} is your own words, {spoken} is what the voice said. Text too long for VRChat's 144 characters is sent in parts.");
        }
        note(c.engine == kVoiceChanger ? "Changer mode doesn't write anything down, so this also transcribes each phrase "
                                         "(at the same time as the voice, so no added delay, but it is billed)."
                                       : "Needs OSC turned on in VRChat. At most one message every 1.6 seconds.");
        note("Typing dots, a sound, text before and after, and more: Extra features > VRChat chatbox.");
    }
    if (!moreRow("##moreout", "More output settings", "Audio quality, pass my mic through, match my mic, rescan devices")) return;
    fieldLabel("Audio quality");
    static const char* const kQualities[] = {"Standard", "High", "Best"};
    segmented("##quality", kQualities, 3, &c.quality);
    note(c.quality == kQualityStandard ? "24 kHz. Smallest download and upload, so the lowest delay. Any plan."
         : c.quality == kQualityHigh   ? "44.1 kHz MP3 at 192 kbps, like the website. Needs Creator or above. Changer also "
                                         "gets your voice at full quality (a little more upload time)."
         : c.engine == kVoiceChanger && c.runMode == kModeEleven && changerV2(c.stsModel)
             ? "48 kHz uncompressed, the full quality of Voice Changer v2. Changer also gets your voice at full quality "
               "(a little more upload time)."
             : "44.1 kHz uncompressed, the best ElevenLabs sends. Needs Pro or above. Changer also "
               "gets your voice at full quality (a little more upload time).");
    if (!m.qualityNote.empty()) note(m.qualityNote, kBusy);
    toggleRow("Pass my mic through when off", &c.passthrough);
    note(c.passthrough ? "With the voice changer switched off, your own voice goes to the output instead, so other "
                         "apps can stay on this device all the time."
                       : "With the voice changer switched off, the output stays silent.");
    toggleRow("Match my mic", &c.matchMic);
    if (c.matchMic) {
        sliderF("Amount", &c.matchAmount, 0.f, 1.f, "%.2f");
        if (m.matchProgress < 1.f) {
            char b[320];
            std::snprintf(b, sizeof(b), TF("Learning how your mic and the new voice sound: %d%%. Keep talking."),
                          int(m.matchProgress * 100.f + 0.5f));
            note(b);
        } else {
            note("Gives the new voice your mic's tone and loudness, so it sounds like it came through the same mic as "
                 "your real voice. Relearns when you pick another mic. No added delay.");
        }
        if (button("Relearn my mic")) act.resetMatch = true;
    }
    gap(0.1f);
    if (button("Rescan devices")) act.rescanDevices = true;
}

// ---------------------------------------------------------------- service status

ImVec4 healthColor(int h) {
    return h == kHealthOk ? kVoices[2] : h == kHealthMinor ? kSignal : h == kHealthMajor ? kDanger
         : h == kHealthMaintenance ? kBusy : kMuted;
}

const char* healthWord(int h) {
    return h == kHealthOk ? "Working" : h == kHealthMinor ? "Some problems" : h == kHealthMajor ? "Outage"
         : h == kHealthMaintenance ? "Maintenance" : "Couldn't check";
}

// The first service in trouble that this setup actually uses (ElevenLabs always, plus the
// translation service when one is picked). Null when everything in use is fine.
// Fish Audio has no status page to read: its state is what its last answer to this PC said.
ServiceStatus fishService(const UiModel& m) {
    ServiceStatus st;
    st.name = "Fish Audio";
    st.page = "https://fish.audio";
    const int link = m.fishLink.link;
    st.health = link == fish::kConnected ? kHealthOk : link == fish::kNoKey || link == fish::kConnecting ? kHealthUnknown
                : link == fish::kBusy || link == fish::kNoCredit ? kHealthMinor : kHealthMajor;
    st.word = m.fishLink.words;
    st.detail = link == fish::kNoKey ? "Add a Fish Audio key in Settings > Accounts to use it."
              : link == fish::kBadKey ? "Fish Audio didn't accept the key. Check it in Settings > Accounts."
              : link == fish::kNoCredit ? "The Fish Audio account has no credit left for this."
              : link == fish::kBusy ? "Fish Audio is limiting how many requests this account may make at once."
              : link == fish::kUnreachable ? "Fish Audio couldn't be reached from this PC. Check the connection, VPN or firewall."
              : link == fish::kDown ? "Fish Audio's servers answered with an error of their own."
              : link == fish::kConnected ? "Fish Audio answered this PC's last request." : m.fishLink.words;
    return st;
}

const ServiceStatus* troubleInUse(const UiModel& m) {
    if (m.cfg.runMode == kModeFish) {  // (its own state, kept for the frame)
        static ServiceStatus fishNow;
        fishNow = fishService(m);
        if (fishNow.health == kHealthMinor || fishNow.health == kHealthMajor) return &fishNow;
    }
    const char* translator = m.cfg.translateService == kClaude   ? "Claude"
                           : m.cfg.translateService == kGemini   ? "Gemini"
                           : m.cfg.translateService == kOpenAI   ? "OpenAI"
                           : m.cfg.translateService == kOtherAi  ? ""
                           : !m.cfg.deeplKey.empty()             ? "DeepL"
                                                                 : "";
    for (const ServiceStatus& st : m.services)
        if (((st.name == "ElevenLabs" && m.cfg.runMode == kModeEleven) || st.name == translator) && (st.health == kHealthMinor || st.health == kHealthMajor))
            return &st;
    return nullptr;
}

// Settings > Updates and help > Connection: the proxy everything is sent through, and whether each
// service answers from this PC right now.
void connectionRows(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    static const char* const kProxy[] = {"No proxy", "Windows' proxy", "This address"};
    fieldLabel("Proxy");
    segmented("##proxy", kProxy, 3, &c.proxyMode, ImGui::GetContentRegionAvail().x);
    if (c.proxyMode == 2) {
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputTextWithHint("##proxyurl", "127.0.0.1:7890", &c.proxyUrl);
        note("The address your VPN or proxy app shows. An HTTP proxy as host:port, a SOCKS one as socks5://host:port.");
    } else if (c.proxyMode == 1) {
        if (m.proxyInUse.empty()) {
            note("Windows has no proxy switched on right now (Windows Settings > Network & internet > Proxy), so nothing goes through one.");
        } else {
            char b[300];
            std::snprintf(b, sizeof(b), TF("Going through %s, the proxy set in Windows."), m.proxyInUse.c_str());
            note(b);
        }
    } else {
        note("For where a service can't be reached directly, such as mainland China: everything CIMA Box sends then goes through your VPN or proxy app.");
    }
    gap(0.25f);
    ImGui::BeginDisabled(m.reachBusy);
    if (button(m.reachBusy ? "Checking" : "Check what works from here")) act.reachCheck = true;
    ImGui::EndDisabled();
    if (m.reach.empty()) {
        note("Asks each service whether it answers from this PC, through the proxy above. No key is sent.");
        return;
    }
    gap(0.15f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    for (const Reach& r : m.reach) {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float rowH = ImGui::GetTextLineHeight();
        dl->AddCircleFilled(ImVec2(p.x + em() * 0.3f, p.y + rowH * 0.55f), em() * 0.24f,
                            col(healthColor(r.state == kReachYes ? kHealthOk : r.state == kReachNo ? kHealthMajor : kHealthUnknown)), 16);
        dl->AddText(ImVec2(p.x + em() * 0.9f, p.y), col(kText), r.name);
        char b[80];
        if (r.state == kReachYes) std::snprintf(b, sizeof(b), TF("Answers (%d ms)"), r.ms);
        else std::snprintf(b, sizeof(b), "%s", T(r.state == kReachNo ? "No answer" : "Checking"));
        dl->AddText(ImVec2(p.x + em() * 13.f, p.y), col(r.state == kReachNo ? kDanger : kMuted), b);
        ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, rowH + em() * 0.15f));
    }
    note("GitHub is where updates and the optional downloads come from. Hugging Face is where the models for Local Voice come from.");
}

// One line per service: a dot, the name, what its status page says. Click to open the page.
void serviceRows(UiModel& m, UiActions& act) {
    std::vector<ServiceStatus> all = m.services;
    all.push_back(fishService(m));
    for (const ServiceStatus& st : all) {
        ImGui::PushID(st.name.c_str());
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float rowH = ImGui::GetTextLineHeight(), w = ImGui::GetContentRegionAvail().x;
        if (ImGui::InvisibleButton("##row", ImVec2(w, rowH + em() * 0.15f))) act.openUrl = st.page;
        const bool hot = ImGui::IsItemHovered();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddCircleFilled(ImVec2(p.x + em() * 0.3f, p.y + rowH * 0.55f), em() * 0.24f, col(healthColor(st.health)), 16);
        const float nameX = p.x + em() * 0.9f;
        dl->AddText(ImVec2(nameX, p.y), col(hot ? kSignal : kText), st.name.c_str());
        const std::string what = T(st.word.empty() ? healthWord(st.health) : st.word.c_str());
        const float whatX = nameX + em() * 5.4f;
        dl->PushClipRect(ImVec2(whatX, p.y), ImVec2(p.x + w, p.y + rowH + 2), true);
        dl->AddText(ImVec2(whatX, p.y), col(healthColor(st.health)), what.c_str());
        dl->PopClipRect();
        if (hot) {
            ImGui::BeginTooltip();
            ImGui::PushTextWrapPos(em() * 26.f);
            ImGui::TextUnformatted(T(st.detail));
            ImGui::TextColored(kMuted, "%s", T("Click to open the status page"));
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
        ImGui::PopID();
    }
}

// ---------------------------------------------------------------- what's left (bottom of every page)

// ---------------------------------------------------------------- spending limit notice

// A thin amber bar under the header, on every page, until it's acknowledged.
void spendBanner(UiModel& m, UiActions& act) {
    const float w = ImGui::GetContentRegionAvail().x, h = ImGui::GetFrameHeight() + em() * 0.7f;
    const ImVec2 a = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float r = ImGui::GetStyle().FrameRounding;
    const ImVec4 c = m.spendStopped ? kDanger : kSignal;
    dl->AddRectFilled(a, ImVec2(a.x + w, a.y + h), col(ImVec4(c.x, c.y, c.z, 0.12f)), r);
    dl->AddRect(a, ImVec2(a.x + w, a.y + h), col(ImVec4(c.x, c.y, c.z, 0.7f)), r);
    std::string text = m.spendAlert;
    if (m.spendStopped) text += std::string(" ") + T("Talking and listening were switched off.");
    const float okW = em() * 5.f, setW = ImGui::CalcTextSize(T("Change limit")).x + em() * 1.6f;
    const float textW = w - okW - setW - em() * 2.4f;
    ImGui::PushClipRect(a, ImVec2(a.x + em() + textW, a.y + h), true);
    dl->AddText(ImVec2(a.x + em() * 0.9f, a.y + (h - ImGui::GetTextLineHeight()) * 0.5f), col(kText), text.c_str());
    ImGui::PopClipRect();
    if (ImGui::CalcTextSize(text.c_str()).x > textW) {  // cut off: the whole of it on hover
        ImGui::SetCursorScreenPos(ImVec2(a.x, a.y));
        ImGui::InvisibleButton("##spendtext", ImVec2(textW, h));
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", text.c_str());
    }
    const float by = a.y + (h - ImGui::GetFrameHeight()) * 0.5f;
    ImGui::SetCursorScreenPos(ImVec2(a.x + w - okW - setW - em() * 1.0f, by));
    if (button("Change limit", false, setW)) {
        m.cfg.page = kPageSettings;
        m.scrollToSpend = true;
    }
    ImGui::SetCursorScreenPos(ImVec2(a.x + w - okW - em() * 0.4f, by));
    if (button("OK", true, okW)) act.spendOk = true;
    ImGui::SetCursorScreenPos(ImVec2(a.x, a.y + h + em() * 0.5f));
    ImGui::Dummy(ImVec2(0, 0));
}

// ---------------------------------------------------------------- header and status strip

// ---------------------------------------------------------------- find a setting
// Every setting someone might look for, where it lives, and other words people might type for it.
// `label` must be the exact English label the page draws (it's how the row is found and glows).
// `toggle`: for simple on/off settings, the switch is right in the search results.
struct Findable {
    const char* label;
    int page;
    const char* section;   // the panel or card it's in (a label that is translated already)
    const char* words;     // more ways to say it, English, lower case
    bool* (*toggle)(Settings&);
    const char* shown = nullptr;  // what to call it in the list, when the label alone says too little ("Volume")
};
#define TOGGLE(expr) [](Settings& c) -> bool* { return &c.expr; }
const Findable kFindables[] = {
    // Home
    {"Quick toggles", kPageHome, "Home", "shortcuts tiles quick home toggles edit", nullptr},
    // My voice
    {"Microphone", kPageVoice, "Microphone", "mic input device", nullptr},
    {"Local models", kPageVoice, "Voice and language", "local offline on this pc private free no key download model gemma qwen uncensored swearing llama graphics card", nullptr},
    {"Start talking by", kPageVoice, "Microphone", "push to talk voice activation ptt", nullptr},
    {"Hold or tap", kPageVoice, "Microphone", "push to talk tap toggle hold press once start stop", nullptr},
    {"While not holding the key", kPageVoice, "Microphone", "push to talk real voice between presses passthrough", nullptr},
    {"A VR controller button too", kPageVoice, "Microphone", "vr controller button steamvr index quest touch push to talk ptt vibration buzz", TOGGLE(vr.pttButton)},
    {"A VR controller button too", kPageVR, "Placement", "vr controller button key steamvr index quest touch push to talk ptt vibration buzz", TOGGLE(vr.pttButton)},
    {"Pause that ends a phrase", kPageVoice, "Microphone", "slow faster speed silence pause hold phrase end split", nullptr},
    {"Wait for the rest of a sentence", kPageVoice, "Microphone", "slow faster speed sentence pause split broken grammar story wait join", nullptr},
    {"Longest phrase", kPageVoice, "Microphone", "long phrase max seconds split story", nullptr},
    {"Live transcription", kPageVoice, "Microphone", "slow faster speed realtime real time streaming speech to text faster delay latency scribe", TOGGLE(liveStt)},
    {"Local Voice", kPageLocal, "Hearing your words", "local offline private free without elevenlabs whisper hearing speaking voice uninstall remove download", nullptr},
    {"Match my voice", kPageLocal, "Sounding like you", "local offline clone cloning my own voice sound like me recording sample openvoice uninstall remove", TOGGLE(localMatch)},
    {"Voice", kPageVoice, "Voice and language", "voice pick choose elevenlabs", nullptr},
    {"A voice for each language", kPageVoice, "Voice and language", "remember voice per language", TOGGLE(voicePerLanguage)},
    {"Model", kPageVoice, "Voice and language", "eleven model v3 v4 flash", nullptr},
    {"Translate to", kPageVoice, "Voice and language", "target language translation output language", nullptr},
    {"I speak", kPageVoice, "Voice and language", "my language source", nullptr},
    {"Translation service", kPageVoice, "Voice and language", "claude gemini openai deepl free ai", nullptr},
    {"Translation service", kPageListen, "Translation", "captions claude gemini openai deepl microsoft free ai local cheaper different own separate", nullptr},
    {"How you talk", kPageVoice, "Voice and language", "style polite casual very casual formal slang my own", nullptr},
    {"Match how they talk to me", kPageVoice, "Voice and language", "mirror match style", TOGGLE(mirror)},
    {"Say each sentence as soon as it's finished", kPageVoice, "Voice and language", "sentence by sentence faster speed latency delay waits", TOGGLE(speakSentences)},
    {"Start translating before I finish talking", kPageVoice, "Voice and language", "slow faster speed early faster speed latency delay ahead head start pause", TOGGLE(earlyTranslate)},
    {"Dialect", kPageVoice, "Voice and language", "accent region variety kansai gulf egyptian mexican", nullptr},
    {"I am", kPageVoice, "Voice and language", "gender man woman me", nullptr},
    {"Talking to", kPageVoice, "Voice and language", "gender listener who", nullptr},
    {"Carry my emotion", kPageVoice, "Voice and language", "emotion tone feelings excited whisper", TOGGLE(emotion)},
    {"Remove background noise", kPageVoice, "Voice and language", "noise", TOGGLE(removeNoise)},
    {"Check my setup", kPageVoice, "Where it goes", "test check setup cable crackle double echo hear twice not working problem", nullptr},
    {"Send the new voice to", kPageVoice, "Where it goes", "output cable virtual device speakers", nullptr},
    {"Hear it yourself too", kPageVoice, "Where it goes", "monitor hear myself headphones", TOGGLE(monitor)},
    {"Pass my mic through when off", kPageVoice, "Where it goes", "passthrough real voice off", TOGGLE(passthrough)},
    {"Match my mic", kPageVoice, "Where it goes", "mic tone level sound like my mic", TOGGLE(matchMic)},
    {"Show in VRChat chatbox", kPageVoice, "Where it goes", "chatbox osc vrchat text bubble", TOGGLE(chatbox)},
    {"Chatbox only, no voice", kPageVoice, "Where it goes", "chatbox text only silent mute no voice translate subtitles above head save credits", TOGGLE(chatOnly)},
    // Text
    {"Say it out loud", kPageText, "Voice", "typed text speak", TOGGLE(textSpeak)},
    // Listen
    {"Listen to", kPageListen, "Source", "source app game speakers capture", nullptr},
    {"Translate into", kPageListen, "Translation", "captions language my language", nullptr},
    {"They speak", kPageListen, "Translation", "their language detect", nullptr},
    {"Only this language", kPageListen, "Translation", "only one language isolate filter ignore other languages", nullptr},
    {"Tell speakers apart", kPageListen, "Captions", "speakers who", TOGGLE(listen.tellApart)},
    {"Show the original words", kPageListen, "Captions", "original text", TOGGLE(listen.showOriginal)},
    {"Skip speech in my language", kPageListen, "Captions", "skip ignore my language", TOGGLE(listen.onlyOtherLanguages)},
    {"Skip sounds that aren't a voice", kPageListen, "Captions", "voice detection noise door music footsteps picks up too much", TOGGLE(listen.skipNoVoice)},
    {"Clean noisy phrases (trial)", kPageListen, "Captions", "noise removal denoise clean sanitize hiss fan hum", TOGGLE(listen.cleanWords)},
    {"Send to VRChat chatbox", kPageListen, "Captions", "chatbox osc captions", TOGGLE(listen.chatbox)},
    // VR
    {"Reset VR captions", kPageVR, "Placement", "vr captions stuck frozen not updating stopped reset reconnect", nullptr},
    {"Where", kPageVR, "Placement", "vr panel position head hand fixed", nullptr},
    {"What I say", kPageVR, "Placement", "vr show me", TOGGLE(vr.showMe)},
    {"CIMA Box tab in the SteamVR menu", kPageVR, "Placement", "steamvr dashboard menu tab", TOGGLE(vr.dashboard)},
    {"Text size", kPageVR, "Look", "vr font size bigger", nullptr},
    {"Glow", kPageVR, "Look", "vr glow", TOGGLE(vr.style.glow)},
    // Features
    {"Add a voice by its ID", kPageVoice, "Voice and language", "fish audio voice id add name custom link address library", nullptr},
    {"VRChat chatbox", kPageFeatures, "Talking", "chatbox osc typing dots sound prefix suffix emoji port clear parts test message", nullptr},
    {"Unload everything and close", kPageSettings, "General", "failsafe panic free memory vram unload models close quit stuck frozen", nullptr},
    {"Cancel before it's spoken", kPageFeatures, "Talking", "preview stop cancel wait", nullptr},
    {"Answer in their language", kPageFeatures, "Talking", "auto target reply their language", TOGGLE(fx.answerTheirs)},
    {"Languages", kPageFeatures, "Talking", "languages i speak around me detect", nullptr},
    {"Clean up my swearing", kPageFeatures, "Talking", "swear curse profanity bleep beep censor", nullptr},
    {"Words for DeepL", kPageFeatures, "Talking", "deepl words swear profanity slang softened refused", TOGGLE(fx.deeplWordsOn)},
    {"Best translations", kPageFeatures, "Talking", "best quality bigger model sonnet", TOGGLE(fx.best)},
    {"Try a line", kPageFeatures, "Talking", "test compare styles", nullptr},
    {"More hotkeys", kPageFeatures, "Talking", "hotkey key real voice stop speaking", nullptr},
    {"Screen translation", kPageFeatures, "Hearing and reading", "screen ocr screenshot snapshot chat box read picture", nullptr},
    {"Hear them in my ear", kPageFeatures, "Hearing and reading", "ear read aloud tts headphones", TOGGLE(fx.hearThem)},
    {"Captions while they talk", kPageFeatures, "Hearing and reading", "live captions words", TOGGLE(fx.liveCaptions)},
    {"Hide swearing (f***)", kPageFeatures, "Caption options", "mask swear captions censor", TOGGLE(fx.maskCaptions)},
    {"Sound labels ([laughs], [music])", kPageFeatures, "Caption options", "laughs music sounds", TOGGLE(fx.soundLabels)},
    {"Skip music and noise", kPageFeatures, "Caption options", "music noise ignore", TOGGLE(fx.ignoreNoise)},
    {"Big, high-contrast captions", kPageFeatures, "Caption options", "big contrast readable large", TOGGLE(fx.highContrast)},
    {"Caption options", kPageFeatures, "Hearing and reading", "captions swearing sound labels noise contrast voices gender", nullptr},
    {"Same voice, same color", kPageFeatures, "Caption options", "voice colors numbers mute person", TOGGLE(fx.voiceIds)},
    {"Download", kPageFeatures, "Caption options", "voice fingerprint speaker recognition model who is talking crowd people tell apart", nullptr, nullptr},
    {"Guess gender from their words", kPageFeatures, "Caption options", "gender", TOGGLE(fx.genderFromWords)},
    {"Caption window over the game", kPageFeatures, "Hearing and reading", "overlay window click through see-through", nullptr},
    {"Quick phrases", kPageFeatures, "Handy", "phrases buttons shortcuts", nullptr},
    {"My word list", kPageFeatures, "Handy", "names words spelling wrong", nullptr},
    {"Learning mode", kPageFeatures, "Handy", "learn romaji pinyin study replay", TOGGLE(fx.learning)},
    {"Keep a history", kPageFeatures, "Handy", "history log save conversation", TOGGLE(fx.keepHistory)},
    {"Profiles", kPageFeatures, "Handy", "profile save setup load share code", nullptr},
    // Settings
    {"App language", kPageSettings, "General", "language interface ui translate app", nullptr},
    {"Look", kPageSettings, "Look", "look theme colors colour dark design appearance background picture wallpaper font size", nullptr},
    {"Text size", kPageSettings, "Look", "font size bigger smaller text readable zoom", nullptr},
    {"Colors", kPageSettings, "Look", "theme colour accent midnight forest rose", nullptr},
    {"Background picture", kPageSettings, "Look", "wallpaper photo image background", nullptr},
    {"About", kPageSettings, "Updates and help", "version setup tutorial report problem log costs", nullptr},
    {"Accounts", kPageSettings, "Accounts", "api key elevenlabs deepl claude gemini openai", nullptr},
    {"Spending limit", kPageSettings, "Accounts", "spend money credits tokens limit cost budget", nullptr},
    {"Push to talk", kPageSettings, "Hotkeys", "hotkey key ptt", nullptr},
    {"Updates", kPageSettings, "Updates and help", "update version new", nullptr},
    {"Check when CIMA Box starts", kPageSettings, "Updates and help", "update automatically", TOGGLE(checkUpdates)},
    {"Service status", kPageSettings, "Updates and help", "status outage down working", nullptr},
    // ---- everything else with a label, so nothing is out of reach of the search
    // My voice: translation
    {"Show what my translated line means", kPageVoice, "Voice and language", "which means check back translate meaning verify they heard what did it say wrong line", TOGGLE(showMeaning)},
    {"Say each sentence as soon as it's finished", kPageVoice, "Voice and language", "sentence by sentence faster speed latency delay waits slow", TOGGLE(speakSentences)},
    {"Use my AI key as a backup", kPageVoice, "Voice and language", "backup fallback second ai key local declines fails", TOGGLE(aiBackup)},
    {"Use my other AI key as a backup", kPageVoice, "Voice and language", "backup fallback second ai key declines fails", TOGGLE(aiBackup)},
    {"Send lines this AI declines or is too slow for to my local model", kPageVoice, "Voice and language", "local model backup fallback declined refused slow gemma qwen uncensored", TOGGLE(localOnDecline)},
    {"Read the AI's answer as it arrives", kPageVoice, "Voice and language", "stream streaming speed fast slow latency delay time limit answer", TOGGLE(aiStream)},
    {"Faster service tier (costs more)", kPageVoice, "Voice and language", "priority fast mode tier speed slow latency delay gemini openai cost", TOGGLE(aiPriority)},
    {"Remember repeated lines", kPageVoice, "Voice and language", "cache memory repeat same line speed fast slow latency cost tokens", TOGGLE(rememberLines)},
    {"Short lines skip the AI", kPageVoice, "Voice and language", "short words deepl microsoft speed fast slow latency skip", TOGGLE(shortToPlain)},
    {"Time limit", kPageVoice, "Voice and language", "ai time limit timeout too slow seconds wait backup", nullptr},
    {"Use the graphics card", kPageVoice, "Voice and language", "local model gpu graphics card processor cpu vram slow", TOGGLE(localGpu)},
    {"Use NVIDIA's own engine", kPageVoice, "Voice and language", "local model nvidia cuda geforce rtx engine faster speed slow graphics card", TOGGLE(localNvidia)},
    // My voice: microphone
    {"Opens above", kPageVoice, "Microphone", "threshold sensitivity gate level loud quiet background noise db", nullptr},
    {"Key", kPageVoice, "Microphone", "push to talk key hotkey bind", nullptr, "Push to talk key"},
    {"Buzz when recording starts and stops", kPageVoice, "Microphone", "vr controller vibration haptic buzz", TOGGLE(vr.buzz)},
    // My voice: the voice
    {"Gender", kPageVoice, "Voice and language", "gender man woman male female speaker listener talking to grammar", nullptr},
    {"Stability", kPageVoice, "Voice and language", "voice settings stability expressive monotone", nullptr},
    {"Similarity", kPageVoice, "Voice and language", "voice settings similarity clone closeness", nullptr},
    {"Style", kPageVoice, "Voice and language", "voice settings style exaggeration", nullptr, "Voice style"},
    {"Speed", kPageVoice, "Voice and language", "voice speed faster slower talking speed rate", nullptr, "Voice speed"},
    {"Speaker boost", kPageVoice, "Voice and language", "voice settings speaker boost clarity", TOGGLE(vs.speakerBoost)},
    {"Set clone strength", kPageVoice, "Voice and language", "clone strength professional voice clone v4", TOGGLE(vs.setCloneStrength)},
    {"Clone strength", kPageVoice, "Voice and language", "clone strength professional voice clone v4", nullptr},
    {"Voice ID", kPageVoice, "Voice and language", "voice id paste custom voice", nullptr},
    {"Model ID", kPageVoice, "Voice and language", "model id custom elevenlabs model", nullptr},
    // My voice: output
    {"Volume##outvol", kPageVoice, "Where it goes", "volume louder quieter output others hear level", nullptr, "Volume others hear"},
    {"Volume##monvol", kPageVoice, "Where it goes", "volume monitor hear myself headphones level", nullptr, "Volume in my headphones"},
    {"Audio quality", kPageVoice, "Where it goes", "audio quality bitrate sample rate format", nullptr},
    {"Amount", kPageVoice, "Where it goes", "match my microphone amount blend room tone", nullptr, "Match my microphone: amount"},
    // Listen
    {"In a crowd, caption", kPageListen, "Captions", "crowd many people several talking at once nearby in front facing focus loudest closest everyone busy world", nullptr},
    {"Captions appear", kPageListen, "Captions", "pace sooner balanced fuller speed slow fast split sentences delay", nullptr},
    {"Caption size", kPageListen, "Captions", "caption text size bigger smaller font", nullptr},
    // VR
    {"Distance", kPageVR, "Placement", "vr captions distance far near", nullptr, "VR captions: distance"},
    {"Height", kPageVR, "Placement", "vr captions height up down", nullptr, "VR captions: height"},
    {"Sideways", kPageVR, "Placement", "vr captions left right sideways", nullptr, "VR captions: sideways"},
    {"Size", kPageVR, "Placement", "vr captions size width bigger smaller", nullptr, "VR captions: size"},
    {"Original words under translations", kPageVR, "Placement", "vr original words under translation", TOGGLE(vr.showOriginal)},
    {"Hide after", kPageVR, "Placement", "vr captions hide after seconds fade disappear", nullptr},
    {"Show who I'm talking to", kPageVR, "Placement", "vr talking to listener gender show", TOGGLE(vr.showTalkingTo)},
    {"In VR", kPageVR, "Placement", "vr steamvr dashboard menu", nullptr},
    {"Lines", kPageVR, "Look", "vr captions how many lines", nullptr, "VR captions: lines"},
    {"Panel", kPageVR, "Look", "vr captions panel background opacity floating text", nullptr, "VR captions: panel"},
    {"Overall opacity", kPageVR, "Look", "vr captions opacity see through transparent", nullptr},
    // Settings
    {"Picture strength", kPageSettings, "Look", "background picture image wallpaper strength", nullptr},
    {"Save settings in", kPageSettings, "General", "settings file location folder portable appdata", nullptr},
    {"Show keys", kPageSettings, "Accounts", "show api keys reveal hide", nullptr},
    {"Turn my voice on and off", kPageSettings, "Hotkeys", "hotkey key shortcut toggle voice changer on off master switch mute", nullptr},
    {"Next language", kPageSettings, "Hotkeys", "hotkey key shortcut switch change language they hear target cycle", nullptr},
    {"Proxy", kPageSettings, "Updates and help", "proxy vpn socks http china mainland blocked firewall network connection clash v2ray", nullptr},
    {"Check what works from here", kPageSettings, "Updates and help", "reach reachable blocked china mainland test connection service answers network", nullptr},
    {"Warn me about spending", kPageSettings, "Accounts", "spending limit warn money cost credits budget", TOGGLE(spendWarn)},
    {"ElevenLabs credits per session", kPageSettings, "Accounts", "spending limit elevenlabs credits session cost", nullptr},
    {"AI translation per session (US$)", kPageSettings, "Accounts", "spending limit ai tokens dollars cost session", nullptr},
    {"Fish Audio per session (US$)", kPageSettings, "Accounts", "spending limit fish audio dollars cost session", nullptr},
    {"DeepL letters per session", kPageSettings, "Accounts", "spending limit deepl letters characters cost session", nullptr},
    {"NiuTrans API key", kPageSettings, "Accounts", "niutrans backup translator china free key deepl blocked", nullptr},
    {"Microsoft letters per session", kPageSettings, "Accounts", "spending limit microsoft azure letters characters cost session", nullptr},
    {"Stop talking and listening at the limit", kPageSettings, "Accounts", "spending limit stop cut off", TOGGLE(spendStop)},
    {"Switch Listen off when I'm away", kPageSettings, "Accounts", "still listening there away idle afk forgot left on credits save auto off", nullptr},
    {"Tell them apart on this PC", kPageListen, "Captions", "speakers who local twice credits save", TOGGLE(listen.apartHere)},
    {"Next \"Talking to\"", kPageSettings, "Hotkeys", "hotkey talking to listener gender switch key", nullptr},
    {"You", kPageSettings, "General", "your gender speaker me", nullptr},
    {"Go back to an earlier version", kPageSettings, "Updates and help", "older version downgrade revert previous roll back update broke", nullptr},
    // Text
    {"I type in", kPageText, "Voice", "typing language text page i type in", nullptr},
    // Features
    {"Wait before speaking", kPageFeatures, "Talking", "cancel before spoken preview delay wait slow latency", nullptr},
    {"Cancel key", kPageFeatures, "Talking", "cancel key hotkey stop line", nullptr},
    {"Languages I speak", kPageFeatures, "Talking", "my languages misheard wrong language detect", nullptr},
    {"Languages around me", kPageFeatures, "Talking", "their languages misheard wrong language detect listen", nullptr},
    {"Hold for my real voice", kPageFeatures, "Talking", "hotkey real voice bypass hold key", nullptr},
    {"Stop speaking", kPageFeatures, "Talking", "hotkey stop speaking cancel voice key", nullptr},
    {"More AI services", kPageSettings, "Accounts", "other ai china chinese deepseek qwen alibaba glm zhipu kimi moonshot openai compatible custom address api key region blocked", nullptr},
    {"Turn Listen on and off", kPageListen, "Source", "hotkey key bind keybind toggle listen captions switch shortcut", nullptr},
    {"Watch a chat box", kPageFeatures, "Hearing and reading", "screen translation chat box watch automatic", nullptr},
    {"Watch for new lines", kPageFeatures, "Hearing and reading", "screen translation watch chat new lines automatic", TOGGLE(screen.watch)},
    {"Look every", kPageFeatures, "Hearing and reading", "screen translation how often seconds interval", nullptr},
    {"Snapshot key", kPageFeatures, "Hearing and reading", "screen translation hotkey snapshot key", nullptr},
    {"Translate without the preview", kPageFeatures, "Hearing and reading", "screen translation skip preview straight away", TOGGLE(screen.skipPreview)},
    {"Also show on the VR panel", kPageFeatures, "Hearing and reading", "screen translation vr panel show", TOGGLE(screen.toVr)},
    {"Play it on", kPageFeatures, "Hearing and reading", "hear them in my ear device headphones output", nullptr},
    {"Volume", kPageFeatures, "Hearing and reading", "hear them in my ear volume louder quieter", nullptr, "Hear them in my ear: volume"},
    {"Translate each sentence right away", kPageFeatures, "Hearing and reading", "captions while they talk sentence live translate faster speed slow delay listen", TOGGLE(fx.liveTranslate)},
    {"Clicks go through it", kPageFeatures, "Hearing and reading", "caption window overlay click through", TOGGLE(fx.clickThrough)},
    {"See-through", kPageFeatures, "Hearing and reading", "caption window overlay transparent opacity see through", nullptr},
    {"Key to switch click-through", kPageFeatures, "Hearing and reading", "caption window overlay hotkey click through key", nullptr},
    {"You type these a lot", kPageFeatures, "Handy", "quick phrases buttons text page", nullptr},
    {"Saved lines", kPageFeatures, "Handy", "learning mode saved lines study", nullptr},
    {"Share a setup", kPageFeatures, "Handy", "profiles share export import setup code", nullptr},
};
#undef TOGGLE

// Settings for things only ElevenLabs does. Local Voice doesn't draw them, so its search doesn't offer them.
bool elevenOnly(const char* label) {
    static const char* const k[] = {"Live transcription", "Carry my emotion",
                                    "Sound labels ([laughs], [music])", "Say each sentence as soon as it's finished",
                                    "Start translating before I finish talking", "A voice for each language", "Speaker boost",
                                    "Remove background noise", "Set clone strength", "Model", "Voice ID", "Model ID"};
    // (Local Voice carries emotion too once the voice is a cloned one: see voiceStudio.)
    if (gUi && clonesVoice(gUi->cfg.localEngine) && std::strcmp(label, "Carry my emotion") == 0) return false;
    for (const char* one : k)
        if (std::strcmp(one, label) == 0) return true;
    return false;
}

// A whole section of a page. Simple view folds it behind one row; with everything shown it's just the section.
bool section(const char* id, const char* title, const char* inside) {
    if (gUi && gUi->cfg.showAll) {
        subheading(title);
        return true;
    }
    return moreRow(id, title, inside);
}

// A page's groups as tabs, so one group shows at a time. "Find a setting" opens the tab its setting is on:
// a setting's group in kFindables is the name of its tab.
void pageTabs(const char* id, int page, const char* const* names, int count, int& tab, float width = 0.f) {
    static const int forTest = std::getenv("CIMA_TEST_TAB") ? std::atoi(std::getenv("CIMA_TEST_TAB")) : -1;  // (for tests: a picture of one tab)
    if (forTest >= 0 && forTest < count) tab = forTest;
    if (!gJump.want.empty())
        for (const Findable& f : kFindables)
            if (f.page == page && gJump.want == f.label)
                for (int i = 0; i < count; ++i)
                    if (std::strcmp(f.section, names[i]) == 0) tab = i;
    tab = std::max(0, std::min(count - 1, tab));
    segmented(id, names, count, &tab, width);
    gap(0.5f);
}

// Go to a setting by its label, as if picked in "Find a setting".
void findJumpTo(UiModel& m, const char* label) {
    for (const Findable& f : kFindables)
        if (std::strcmp(f.label, label) == 0) {
            m.cfg.page = f.page;
            gJump.want = f.label;
            gJump.framesLeft = 8;
            gJump.hits = 0;
            return;
        }
}

void chevron(ImDrawList* dl, ImVec2 c, float s, ImU32 color);

// "Extras for this page": the cards on the Extra features page that belong to the page you're on,
// as a list of links. One click goes to the card (it lights up for a moment). Which ones are
// switched on shows here too, so nothing that changes this page is hidden on another one.
void extrasFor(UiModel& m, std::initializer_list<const char*> labels, bool titled = true) {
    if (titled) subheading("Extras for this page");
    const float w = ImGui::GetContentRegionAvail().x, h = ImGui::GetFrameHeight();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    for (const char* label : labels) {
        const Findable* f = nullptr;
        for (const Findable& k : kFindables)
            if (k.page == kPageFeatures && std::strcmp(k.label, label) == 0) f = &k;
        if (!f) continue;
        const bool* on = f->toggle ? f->toggle(m.cfg) : nullptr;
        const std::string text = shown(label);
        const char* state = on && *on ? T("On") : nullptr;
        const float stateW = (state ? ImGui::CalcTextSize(state).x + em() * 0.6f : 0.f) + em() * 1.1f;
        const float room = std::max(em() * 4.f, w - stateW - em() * 0.6f);
        const ImVec2 ts = ImGui::CalcTextSize(text.c_str(), nullptr, false, room);
        const float rowH = std::max(h, ts.y + ImGui::GetStyle().FramePadding.y * 2.f);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::PushID(label);
        const bool pressed = ImGui::InvisibleButton("##extra", ImVec2(w, rowH));
        const bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();
        if (hovered) {
            dl->AddRectFilled(p, ImVec2(p.x + w, p.y + rowH), col(kFieldHover), ImGui::GetStyle().FrameRounding);
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(p.x + em() * 0.5f, p.y + (rowH - ts.y) * 0.5f), col(hovered ? kText : kLabel), text.c_str(), nullptr, room);
        if (state) dl->AddText(ImVec2(p.x + w - stateW, p.y + (rowH - em()) * 0.5f), col(kSignal), state);
        chevron(dl, ImVec2(p.x + w - em() * 0.6f, p.y + rowH * 0.5f), em() * 0.3f, col(hovered ? kText : kMuted));
        if (pressed) findJumpTo(m, label);
    }
}

std::string lowerFind(std::string s) {
    for (char& ch : s) ch = char(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

// The search window. Type a few letters: the closest settings show with where they are. Click one
// (or Enter) to go there; on/off settings can be switched right in the list.
void findWindow(UiModel& m) {
    std::string& query = m.findQuery;
    static int selected = 0;
    static bool shown = false;  // a click outside closes the popup: that must close the search, not reopen it
    if (!m.findOpen) shown = false;
    if (m.findOpen && !ImGui::IsPopupOpen("##find")) {
        if (shown) {
            m.findOpen = shown = false;
        } else {
            ImGui::OpenPopup("##find");
            if (!m.findKeep) query.clear();
            selected = 0;
            shown = true;
        }
    }
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x * 0.5f, vp->Pos.y + em() * 3.2f), ImGuiCond_Always, ImVec2(0.5f, 0.f));
    ImGui::SetNextWindowSize(ImVec2(std::min(em() * 30.f, vp->Size.x * 0.9f), 0.f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(em() * 0.9f, em() * 0.9f));
    if (!ImGui::BeginPopup("##find", ImGuiWindowFlags_NoMove)) {
        ImGui::PopStyleVar();
        m.findOpen = false;
        return;
    }
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##findq", T("Find a setting"), &query);
    // Score: the label (as shown, and in English) and the extra words.
    struct Hit { const Findable* f; int score; };
    std::vector<Hit> hits;
    const std::string q = lowerFind(query);
    for (const Findable& f : kFindables) {
        if (gUi && gUi->cfg.runMode == kModeLocal && elevenOnly(f.label)) continue;
        if (hiddenWithFish(f.label)) continue;
        if (gUi && gUi->cfg.runMode != kModeLocal && f.page == kPageLocal) continue;  // and the other way round
        int score = 0;
        if (q.empty()) score = 1;
        else {
            const char* name = f.shown ? f.shown : f.label;
            const std::string shownLow = lowerFind(T(name)), en = lowerFind(name), words = lowerFind(f.words);
            if (shownLow.rfind(q, 0) == 0 || en.rfind(q, 0) == 0) score = 100;
            else if (shownLow.find(q) != std::string::npos || en.find(q) != std::string::npos) score = 60;
            else if (words.find(q) != std::string::npos) score = 30;
            else if (lowerFind(T(f.section)).find(q) != std::string::npos) score = 10;
        }
        if (score > 0) hits.push_back({&f, score});
    }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.score > b.score; });
    if (hits.size() > 12) hits.resize(12);
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) selected = std::min(int(hits.size()) - 1, selected + 1);
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) selected = std::max(0, selected - 1);
    selected = std::max(0, std::min(selected, int(hits.size()) - 1));
    const bool enter = ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);
    static const char* const kPageNames[] = {"My voice", "Listen", "VR", "Settings", "Text", "Extra features", "Home", "Usage", "Local Voice"};  // in Page order
    gap(0.3f);
    if (hits.empty()) note("Nothing by that name. Try another word, like \"swear\", \"key\" or \"chatbox\".");
    for (size_t i = 0; i < hits.size(); ++i) {
        const Findable& f = *hits[i].f;
        ImGui::PushID(int(i));
        const float rowH = em() * 2.5f, w = ImGui::GetContentRegionAvail().x;
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float sh = std::floor(em() * 1.2f), sw = sh * 1.8f;
        const float rowW = f.toggle ? w - sw - em() * 0.8f : w;
        const bool go = ImGui::InvisibleButton("##go", ImVec2(rowW, rowH));
        const bool hot = ImGui::IsItemHovered();
        if (hot) selected = int(i);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (int(i) == selected) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + rowH), col(kFieldHover), em() * 0.35f);
        dl->AddText(ImVec2(p.x + em() * 0.5f, p.y + em() * 0.2f), col(kText), T(f.shown ? f.shown : f.label));
        const std::string where = std::string(T(kPageNames[f.page])) + "  ›  " + T(f.section);
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.88f);
        dl->AddText(ImVec2(p.x + em() * 0.5f, p.y + em() * 1.3f), col(kMuted), where.c_str());
        ImGui::PopFont();
        if (f.toggle) {
            bool* v = f.toggle(m.cfg);
            const ImVec2 sp(p.x + w - sw - em() * 0.4f, p.y + (rowH - sh) * 0.5f);
            ImGui::SetCursorScreenPos(sp);
            if (ImGui::InvisibleButton("##sw", ImVec2(sw, sh))) *v = !*v;
            drawSwitch(sp, sh, *v, ImGui::IsItemHovered(), ImGui::GetID("##swanim"));
            ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + rowH));
            ImGui::Dummy(ImVec2(0, 0));
        }
        if (go || (enter && int(i) == selected)) {
            m.cfg.page = f.page;
            gJump.want = f.label;
            gJump.framesLeft = 8;
            gJump.hits = 0;
            m.findOpen = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::PopID();
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) { m.findOpen = false; ImGui::CloseCurrentPopup(); }
    ImGui::EndPopup();
    ImGui::PopStyleVar();
}

std::string timingLine(const UiModel& m) {
    if (!m.cfg.enabled) return T("The voice changer is off.");
    if (m.totalMs <= 0) return T("Say something to hear the new voice.");
    char b[320];
    std::snprintf(b, sizeof(b), TF("Last phrase took %.2f s to process"), m.totalMs / 1000.0);
    std::string s = b, parts;
    auto add = [&](const char* name, int ms) {
        if (ms <= 0) return;
        std::snprintf(b, sizeof(b), "%s%s %.2f s", parts.empty() ? "" : ", ", name, ms / 1000.0);  // name: translated
        parts += b;
    };
    add(m.sttLive ? T("transcribe (live)") : T("transcribe"), m.sttMs);
    {
        const std::string tr = m.earlyUsed ? T("translate (early)") : T("translate");
        add(m.translateVia.empty() ? tr.c_str() : (tr + " (" + m.translateVia + ")").c_str(), m.translateMs);
    }
    add(T("voice"), m.voiceMs);
    if (!parts.empty() && (m.sttMs > 0 || m.translateMs > 0)) s += " (" + parts + ")";
    return s + ".";
}

// One clipped line: a muted label, then text. The full text shows on hover.
void statusLine(const char* label, const std::string& text, const ImVec4& color) {
    ImGui::TextColored(kMuted, "%s", T(label));
    ImGui::SameLine();
    ImGui::TextColored(color, "%s", text.c_str());
    if (ImGui::IsItemHovered() && ImGui::CalcTextSize(text.c_str()).x > ImGui::GetContentRegionAvail().x) {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(em() * 32.f);
        ImGui::TextUnformatted(text.c_str());
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

void chevron(ImDrawList* dl, ImVec2 c, float s, ImU32 color) {
    dl->AddTriangleFilled(ImVec2(c.x - s * 0.45f, c.y - s), ImVec2(c.x - s * 0.45f, c.y + s), ImVec2(c.x + s * 0.55f, c.y), color);
}

// ---------------------------------------------------------------- Listen: captions for other people

std::string dots() { return std::string(size_t(ImGui::GetTime() * 3.0) % 4, '.'); }

// ---- Models on this PC (translation service "Local")
// Set at the start of every frame, for panels that are only handed the settings.
UiModel* gUi = nullptr;
static UiActions* gAct = nullptr;

static std::string gigabytes(uint64_t bytes) {
    char b[32];
    std::snprintf(b, sizeof(b), "%.1f GB", double(bytes) / 1e9);
    return b;
}

// The voice fingerprint pack, under "Same voice, same color": download, progress, delete.
void voicePackRows(UiModel& m, UiActions& act) {
    const VoiceIdState& v = m.voicePack;
    const float full = ImGui::GetContentRegionAvail().x, gapX = ImGui::GetStyle().ItemSpacing.x;
    const float half = (full - gapX) * 0.5f;
    if (v.stage == kVoiceIdDownloading) {
        char label[64];
        std::snprintf(label, sizeof(label), "%.0f MB", double(v.gotBytes) / 1e6);
        const float bw = ImGui::CalcTextSize(T("Stop")).x + ImGui::GetStyle().FramePadding.x * 2.f + em();
        ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.55f));
        ImGui::ProgressBar(std::min(1.f, float(double(v.gotBytes) / 45e6)), ImVec2(full - bw - gapX, 0), label);
        ImGui::PopStyleColor();
        ImGui::SameLine();
        if (button("Stop", false, bw)) act.voicePack = 2;
    } else if (v.stage == kVoiceIdInstalled) {
        if (!v.error.empty()) note(T(v.error.c_str()), kDanger);
        else note("Voice fingerprints are on: voices are recognized by a model on this PC. Nothing extra is sent or paid.", kSignal);
        if (m.voicePackAsk) {
            note("Delete the voice fingerprint pack? Voices go back to the built-in guess.", kSignal);
            if (button("Delete", true, half)) {
                act.voicePack = 3;
                m.voicePackAsk = false;
            }
            ImGui::SameLine();
            if (button("Keep", false, half)) m.voicePackAsk = false;
        } else if (button(v.error.empty() ? "Delete voice fingerprints" : "Delete and try again later", false, full)) {
            m.voicePackAsk = true;
        }
    } else {
        note("Busy rooms: download voice fingerprints (45 MB) to tell up to 12 voices apart much more reliably. Runs on this PC, adds no delay.");
        if (!v.error.empty()) note(T(v.error.c_str()), kDanger);
        if (button("Download", true, full)) act.voicePack = 1;
    }
}

// The "Local Voice" page: everything that can do its job on the PC itself, in one place, each with
// its own way out. Optional from top to bottom: with nothing installed the app works as before.
// `part`: 0 hearing, 1 speaking, 2 sounding like you (one panel each).
// A small text action at `at`: true when clicked. `strong`: the one that matters, in the accent colour and underlined.
static bool textLink(const char* id, const char* text, ImVec2 at, bool strong) {
    const ImVec2 size = ImGui::CalcTextSize(text);
    ImGui::SetCursorScreenPos(at);
    const bool hit = ImGui::InvisibleButton(id, size);
    const bool hot = ImGui::IsItemHovered();
    const ImU32 c = col(strong ? (hot ? kSignalHover : kText) : hot ? kText : ImVec4(kMuted.x, kMuted.y, kMuted.z, 0.8f));  // (readable whatever accent colour is picked)
    ImGui::GetWindowDrawList()->AddText(at, c, text);
    if (strong) ImGui::GetWindowDrawList()->AddLine(ImVec2(at.x, at.y + size.y), ImVec2(at.x + size.x, at.y + size.y), c, 1.f);
    if (hot) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return hit;
}
// What a row says at its right when there's nothing to press: a dot and a word ("Active").
static void stateWord(const char* text, ImVec2 rightTop) {
    const ImVec2 size = ImGui::CalcTextSize(text);
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddCircleFilled(ImVec2(rightTop.x - size.x - em() * 0.55f, rightTop.y + size.y * 0.52f), em() * 0.2f, col(kSignal), 16);
    d->AddText(ImVec2(rightTop.x - size.x, rightTop.y), col(kSignal), text);
}

// ---- The voice studio (Local Voice, OmniVoice): a guided place to record the voice that gets cloned, in up to
// three moods. OmniVoice copies what it hears in a recording, tone included, so each take is a different way of
// talking; "Carry my emotion" then picks the take that matches how a line was said.
static bool gVoiceStudio = false;  // asked to open

void voiceStudio(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    struct Take { const char* mood; const char* name; const char* when; const char* how; const char* line; };
    static const Take kTakes[3] = {
        {"", "Everyday", "How you normally talk",
         "Talk the way you do with friends, at your usual distance from the mic. Don't read it like a script.",
         "Hey, it's me. I'm just talking the way I normally do, nothing special. This is how I sound most of the time when I'm hanging out with friends."},
        {"lively", "Excited", "For when you're hyped",
         "Louder, quicker and higher than usual, like something great just happened. Smile while you say it.",
         "No way, that's amazing! I can't believe that just happened! Come on, you have to see this, it's the best thing ever!"},
        {"soft", "Quiet", "For when you talk softly",
         "Soft and slow, almost a whisper but still with your voice in it. Stay close to the mic.",
         "Okay, let's keep it down for a bit. I'm speaking softly now, calm and relaxed, like it's late and everyone else is asleep."},
    };
    static int sel = 0, recFor = -1;
    static bool forTest = std::getenv("CIMA_TEST_STUDIO") != nullptr;  // (for tests: a picture of it)
    if (forTest) {
        gVoiceStudio = true;
        forTest = false;
    }
    if (gVoiceStudio) {
        ImGui::OpenPopup("##voicestudio");
        gVoiceStudio = false;
        sel = 0;
    }
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->GetWorkCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(vp->WorkSize.x - em() * 3.f, em() * 48.f), std::min(vp->WorkSize.y - em() * 3.f, em() * 36.f)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(em() * 1.6f, em() * 1.4f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, em() * 0.9f);
    const bool open = ImGui::BeginPopupModal("##voicestudio", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);
    ImGui::PopStyleVar(2);
    if (!open) return;

    const MatchState& vm = m.matchPack;
    const bool hasVoice = !vm.voiceName.empty(), recording = m.voiceRecLeft > 0;
    if (!recording && !act.recordVoiceSample) recFor = -1;
    auto done = [&](int i) {
        return i == 0 ? hasVoice : std::find(m.omniPack.moods.begin(), m.omniPack.moods.end(), kTakes[i].mood) != m.omniPack.moods.end();
    };
    auto para = [](const char* text, const ImVec4& color) {  // (whole, where note() would cut it short in Simple view)
        ImGui::PushStyleColor(ImGuiCol_Text, color);
        ImGui::PushTextWrapPos(0.f);
        ImGui::TextUnformatted(T(text));
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    };
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec4 dark(0.08f, 0.09f, 0.12f, 1.f);

    // ---- the top: what this is, whose voice, and the way out
    const float doneW = ImGui::CalcTextSize(T("Done")).x + ImGui::GetStyle().FramePadding.x * 2.f + em() * 1.5f;
    dl->AddText(gSemibold ? gSemibold : ImGui::GetFont(), em() * 1.4f, ImGui::GetCursorScreenPos(), col(kText), T("Voice studio"));
    ImGui::Dummy(ImVec2(em() * 10.f, em() * 1.7f));
    ImGui::SameLine(ImGui::GetContentRegionMax().x - doneW);
    if (button("Done", false, doneW)) {
        if (recording) act.stopVoiceRecording = true;
        ImGui::CloseCurrentPopup();
    }
    para(hasVoice ? (std::string(T("Voice")) + ": " + vm.voiceName).c_str() : c.localEngine == 5 ? "No recording yet, so the voice that comes with Qwen3-TTS is speaking." : "No recording yet, so the voice that comes with OmniVoice is speaking.", hasVoice ? kText : kMuted);
    para(c.localEngine == 5 ? "Qwen3-TTS copies what it hears in a recording: your voice, and the mood you were in. Record each one the way you'd really say it. About ten seconds is plenty."
                            : "OmniVoice copies what it hears in a recording: your voice, and the mood you were in. Record each one the way you'd really say it. About ten seconds is plenty.", kMuted);
    gap(0.6f);

    // ---- on the left: the three takes
    const float leftW = em() * 13.f, bodyH = ImGui::GetContentRegionAvail().y - em() * 5.2f;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
    ImGui::BeginChild("##takes", ImVec2(leftW, bodyH));
    for (int i = 0; i < 3; ++i) {
        const Take& t = kTakes[i];
        const ImVec2 at = ImGui::GetCursorScreenPos(), size(leftW, em() * 4.1f);
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##take", size) && !recording) sel = i;
        const bool hot = ImGui::IsItemHovered();
        ImGui::PopID();
        const ImVec2 to(at.x + size.x, at.y + size.y);
        dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(at, to, col(sel == i ? ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.16f) : hot ? ImVec4(1, 1, 1, 0.06f) : ImVec4(1, 1, 1, 0.03f)), em() * 0.6f);
        if (sel == i) dl->AddRect(at, to, col(kSignal), em() * 0.6f, 0, 1.5f);
        const bool have = done(i);
        const ImVec2 dot(at.x + em() * 1.2f, at.y + em() * 1.35f);
        if (have) dl->AddCircleFilled(dot, em() * 0.34f, col(kSignal), 24);
        else dl->AddCircle(dot, em() * 0.34f, col(kMuted), 24, 1.5f);
        dl->AddText(gSemibold ? gSemibold : ImGui::GetFont(), em(), ImVec2(at.x + em() * 2.2f, at.y + em() * 0.75f), col(kText), T(t.name));
        dl->AddText(ImVec2(at.x + em() * 2.2f, at.y + em() * 2.15f), col(have ? kSignal : kMuted), T(have ? "Recorded" : i > 0 && !hasVoice ? "After Everyday" : "Not recorded yet"));
        ImGui::Dummy(ImVec2(0, em() * 0.25f));
    }
    ImGui::EndChild();
    ImGui::SameLine(0, em() * 1.4f);

    // ---- on the right: the take that's picked
    ImGui::BeginChild("##stage", ImVec2(0, bodyH));
    {
        const Take& t = kTakes[sel];
        const float w = ImGui::GetContentRegionAvail().x;
        ImFont* bold = gSemibold ? gSemibold : ImGui::GetFont();
        const float titleW = bold->CalcTextSizeA(em() * 1.15f, FLT_MAX, 0.f, T(t.name)).x;
        ImGui::GetWindowDrawList()->AddText(bold, em() * 1.15f, ImGui::GetCursorScreenPos(), col(kText), T(t.name));
        ImGui::Dummy(ImVec2(titleW, em() * 1.4f));
        ImGui::SameLine(0, em() * 0.8f);
        ImGui::TextColored(kMuted, "%s", T(t.when));
        para(t.how, kText);
        gap(0.3f);
        ImGui::TextColored(kMuted, "%s", T("Read this out loud, or say your own words in any language"));
        {   // the lines to read, on a card of their own
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(1, 1, 1, 0.05f));
            ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, em() * 0.6f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(em() * 1.1f, em() * 0.9f));
            ImGui::BeginChild("##script", ImVec2(w, em() * 5.2f), ImGuiChildFlags_AlwaysUseWindowPadding);
            ImGui::SetWindowFontScale(1.12f);
            ImGui::PushTextWrapPos(0.f);
            ImGui::TextUnformatted(T(t.line));
            ImGui::PopTextWrapPos();
            ImGui::SetWindowFontScale(1.f);
            ImGui::EndChild();
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor();
        }
        gap(0.5f);

        // The record button: a round one in the middle, with a ring that fills as ten seconds go by.
        const bool mine = recording && recFor == sel;
        const char* blocked = !c.enabled ? "Turn on \"Your mic\" (top right of the window) to record."
                            : sel > 0 && !hasVoice ? "Record your Everyday voice first."
                            : recording && !mine ? "Another take is being recorded." : nullptr;
        const float d = em() * 4.f;
        ImGui::SetCursorPosX((w - d) * 0.5f);
        const ImVec2 at = ImGui::GetCursorScreenPos(), mid(at.x + d * 0.5f, at.y + d * 0.5f);
        ImGui::BeginDisabled(blocked != nullptr);
        const bool pressed = ImGui::InvisibleButton("##record", ImVec2(d, d));
        const bool hot = ImGui::IsItemHovered();
        ImGui::EndDisabled();
        dl = ImGui::GetWindowDrawList();
        dl->AddCircleFilled(mid, d * 0.5f, col(blocked ? ImVec4(1, 1, 1, 0.10f) : mine ? kDanger : hot ? kSignalHover : kSignal), 48);
        if (mine) {
            dl->AddRectFilled(ImVec2(mid.x - d * 0.15f, mid.y - d * 0.15f), ImVec2(mid.x + d * 0.15f, mid.y + d * 0.15f), col(dark), em() * 0.15f);
            const float part = std::min(1.f, m.voiceRecLeft / 10.f);
            dl->PathArcTo(mid, d * 0.5f + em() * 0.4f, -1.5708f, -1.5708f + 6.2832f * part, 64);
            dl->PathStroke(col(kSignal), 0, em() * 0.2f);
        } else {
            dl->AddCircleFilled(mid, d * 0.17f, col(dark), 32);
        }
        if (pressed) {
            if (!recording) {
                act.recordVoiceSample = true;
                act.recordMood = t.mood;
                recFor = sel;
            } else if (m.voiceRecLeft >= 3.f) {
                act.stopVoiceRecording = true;
            }
        }
        gap(0.5f);
        if (mine) {  // how loud the mic hears you, and how long it has been
            const float level = std::max(0.f, std::min(1.f, (m.meterDb + 60.f) / 60.f)), barW = w * 0.6f;
            const ImVec2 b(ImGui::GetCursorScreenPos().x + (w - barW) * 0.5f, ImGui::GetCursorScreenPos().y);
            dl->AddRectFilled(b, ImVec2(b.x + barW, b.y + em() * 0.35f), col(ImVec4(1, 1, 1, 0.08f)), em() * 0.2f);
            dl->AddRectFilled(b, ImVec2(b.x + barW * level, b.y + em() * 0.35f), col(kSignal), em() * 0.2f);
            ImGui::Dummy(ImVec2(0, em() * 0.6f));
        }
        char status[160];
        if (mine) std::snprintf(status, sizeof(status), T(m.voiceRecLeft < 3.f ? "%.0f seconds. Keep going." : m.voiceRecLeft < 9.f ? "%.0f seconds. Press again when you've read it." : "%.0f seconds. That's plenty: press to stop."), std::floor(m.voiceRecLeft));
        else std::snprintf(status, sizeof(status), "%s", T(blocked ? blocked : done(sel) ? (sel == 0 ? "Recorded. Recording it again starts a new voice, without the other two takes." : "Recorded. Press to record it again.") : "Press to record."));
        const float sw = std::min(w, ImGui::CalcTextSize(status, nullptr, false, w).x);
        ImGui::SetCursorPosX((w - sw) * 0.5f);
        ImGui::PushStyleColor(ImGuiCol_Text, mine ? kSignal : blocked ? kBusy : kMuted);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + sw + 1.f);
        ImGui::TextUnformatted(status);
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        if (!vm.error.empty()) para(vm.error.c_str(), kDanger);

        if (done(sel) && !recording) {
            gap(0.5f);
            const std::string file = sel == 0 ? vm.voiceName : vm.voiceName + "~" + t.mood;
            const float bw = em() * 9.f;
            ImGui::SetCursorPosX((w - (sel == 0 ? bw : bw * 2.f + ImGui::GetStyle().ItemSpacing.x)) * 0.5f);
            if (button(m.previewing == "rec:" + file ? "Stop" : "Play it back", false, bw)) act.playVoiceSample = file;
            if (sel > 0) {
                ImGui::SameLine();
                if (button("Delete this take", false, bw)) act.forgetVoiceSample = file;
            }
            if (sel == 0 && !m.omniPack.voiceText.empty()) {
                gap(0.4f);
                ImGui::TextColored(kMuted, "%s", T("What it heard you say"));
                para(("\"" + m.omniPack.voiceText + "\"").c_str(), kText);
                para("If those aren't your words, record it again a little more clearly: the clone goes by them.", kMuted);
            }
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    // ---- the bottom: what the takes are for
    gap(0.4f);
    toggleRow("Carry my emotion", &c.emotion);
    para("When this is on, a line you say loud and bright is spoken from your Excited take, a quiet one from your Quiet take, and your laughs and sighs are carried over. Without the extra takes, every line sounds like your Everyday one.", kMuted);
    ImGui::EndPopup();
}

void runOnThisPc(UiModel& m, UiActions& act, int part) {
    Settings& c = m.cfg;
    const HearState& h = m.hearPack;
    const SpeakState& sp = m.speakPack;
    const float full = ImGui::GetContentRegionAvail().x, gapX = ImGui::GetStyle().ItemSpacing.x;
    const float half = (full - gapX) * 0.5f;
    if (part == 0) {
    ImGui::PushID("hearpack");
    if (!h.error.empty()) note(T(h.error.c_str()), kDanger);
    // Every way to hear, one row each: what it is in a few words, the one button that matters now, and the rest
    // of what there is to know on hover.
    struct HearWay { int pack; const char* name; const char* brief; const char* more; double bytes; };
    static const HearWay kHearWays[] = {
        {kHearFast, "Fast", "5 languages, instant",
         "English, Korean, Japanese, Chinese and Cantonese. Runs on the processor and answers in about a third of a second.", 175e6},
        {kHearMany, "Accurate", "99 languages, a few seconds",
         "About 99 languages at the best accuracy. Runs on the processor, which takes a few seconds per phrase.", 560e6},
        {kHearCard, "Accurate Plus", "99 languages, instant, on the graphics card",
         "The same 99 languages in about a fifth of a second. Uses about 0.6 GB of the graphics card's memory. Works on NVIDIA, AMD and Intel cards.", 620e6},
        {kHearApart, "Speaker labels", "For Listen: a line per speaker",
         "When two people talk in one caption, each gets a line of their own. Needs one of the hearing models above.", 35e6},
    };
    const bool cardUsed = c.hearModel == kHearMany && c.hearOnCard && h.stage[kHearCard] == kHearInstalled;
    for (const HearWay& w : kHearWays) {
        ImGui::PushID(w.pack);
        const int stage = h.stage[w.pack];
        const bool picks = w.pack != kHearApart;  // the three models are a choice of one; speaker labels are an extra
        const bool active = stage == kHearInstalled &&
                            (w.pack == kHearFast ? c.hearModel == kHearFast : w.pack == kHearMany ? c.hearModel == kHearMany && !cardUsed : w.pack == kHearCard && cardUsed);
        const int install = w.pack == kHearFast ? 1 : w.pack == kHearMany ? 4 : w.pack == kHearCard ? 8 : 6;
        const int uninstall = w.pack == kHearFast ? 3 : w.pack == kHearMany ? 5 : w.pack == kHearCard ? 9 : 7;
        const bool asking = m.hearPackAsk == w.pack;
        // At the right: the one thing to press now (or what it is), and under it the way out.
        const char* press = stage == kHearDownloading ? "Stop" : stage != kHearInstalled ? "Install" : asking ? "Yes, uninstall" : picks && !active ? "Activate" : nullptr;
        const char* right = T(press ? press : picks ? "Active" : "Installed");
        const char* out = stage == kHearInstalled ? T(asking ? "Keep it" : "Uninstall") : "";
        const float rightW = std::max(ImGui::CalcTextSize(right).x + (press ? 0.f : em() * 0.9f), ImGui::CalcTextSize(out).x);
        const ImVec2 top = ImGui::GetCursorScreenPos();
        ImGui::BeginGroup();
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + full - rightW - gapX);
        ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase);
        ImGui::TextUnformatted(T(w.name));
        ImGui::PopFont();
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.9f);
        ImGui::TextColored(kMuted, "%s", T(w.brief));
        ImGui::PopFont();
        ImGui::PopTextWrapPos();
        ImGui::EndGroup();
        const float lineH = ImGui::GetTextLineHeight(), rowH = std::max(ImGui::GetItemRectSize().y, lineH * 2.f + em() * 0.2f);
        if (ImGui::IsItemHovered()) {
            ImGui::BeginTooltip();
            ImGui::PushTextWrapPos(em() * 24.f);
            ImGui::TextUnformatted(T(w.more));
            ImGui::TextColored(kMuted, T("A download of %.0f MB."), w.bytes / 1e6);
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
        if (!press) {
            stateWord(right, ImVec2(top.x + full, top.y));
        } else if (textLink("##press", right, ImVec2(top.x + full - ImGui::CalcTextSize(right).x, top.y), true)) {
            if (stage == kHearDownloading) act.hearPack = 2;
            else if (stage != kHearInstalled) act.hearPack = install;
            else if (asking) { act.hearPack = uninstall; m.hearPackAsk = -1; }
            else { c.hearModel = w.pack == kHearFast ? kHearFast : kHearMany; c.hearOnCard = w.pack == kHearCard; }
        }
        if (*out && textLink("##out", out, ImVec2(top.x + full - ImGui::CalcTextSize(out).x, top.y + lineH + em() * 0.2f), false)) m.hearPackAsk = asking ? -1 : w.pack;
        ImGui::SetCursorScreenPos(ImVec2(top.x, top.y + rowH));
        if (stage == kHearDownloading) {
            char label[64];
            std::snprintf(label, sizeof(label), "%.0f / %.0f MB", double(h.gotBytes) / 1e6, w.bytes / 1e6);
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.55f));
            ImGui::ProgressBar(std::min(1.f, float(double(h.gotBytes) / w.bytes)), ImVec2(full, em() * 1.1f), label);
            ImGui::PopStyleColor();
        }
        ImGui::Dummy(ImVec2(full, em() * 0.7f));
        ImGui::PopID();
    }
    ImGui::PopID();
    }
    if (part == 3) {
    ImGui::PushID("hearpack");
    if (section("##keepheard", "When it mishears", "Save what it hears, to see what went wrong")) {
        toggleRow("Save what it hears", &m.keepHeard);
        note("Saves each phrase it hears, yours and other people's, on this PC: a sound file and what was written down for it. "
             "Useful for seeing what went wrong, or for sending with a problem report. Nothing is sent anywhere by itself. "
             "It stops at 300 phrases and switches off when CIMA Box closes. Other people's voices are in these files, so delete them afterwards.", m.keepHeard ? kBusy : kMuted);
        char label[64];
        std::snprintf(label, sizeof(label), T("%d saved"), m.keptHeard);
        note(label, kText);
        if (button("Open the folder", false, half)) act.openKeptHeard = true;
        ImGui::SameLine();
        ImGui::BeginDisabled(m.keptHeard == 0);
        if (button("Delete them", false, half)) act.forgetKeptHeard = true;
        ImGui::EndDisabled();
    }
    ImGui::PopID();

    fieldLabel("Translating");
    note("Already possible: on My voice or Listen, set the translation service to Local and download a model there. With an API key instead, "
         "translating costs a fraction of a cent per line and uses no graphics memory.");
    }
    if (part == 1) {
    if (c.localEngine == 4) {
        const ChatterState& ch = m.omniPack;
        if (!ch.error.empty()) note(T(ch.error.c_str()), kDanger);
        if (ch.stage == kChatterDownloading) {
            const double total = 2900e6;
            char label[64];
            std::snprintf(label, sizeof(label), "%.0f / %.0f MB", double(ch.gotBytes) / 1e6, total / 1e6);
            const float bw = ImGui::CalcTextSize(T("Stop")).x + ImGui::GetStyle().FramePadding.x * 2.f + em();
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.55f));
            ImGui::ProgressBar(std::min(1.f, float(double(ch.gotBytes) / total)), ImVec2(full - bw - gapX, 0), label);
            ImGui::PopStyleColor();
            ImGui::SameLine();
            if (button("Stop", false, bw)) act.chatterPack = 22;
        } else if (ch.stage == kChatterInstalled) {
            if (ch.loading) note("Getting ready.", kBusy);
            else if (ch.loaded && !ch.onCard) note("It couldn't use a graphics card on this PC, so every line will take a quarter of a minute or more. Live use needs a graphics card.", kDanger);
            else if (ch.loaded) note("Ready. It runs on the graphics card.", kText);
            fieldLabel("Voice");
            voiceCombo(m);
            note("Your recordings are on the right. Reading a recording needs a hearing model installed.");
            if (button(m.previewing == "local" ? "Stop" : "Preview", true, full)) m.previewWanted = m.previewing == "local" ? "stop" : "local";
            {   // How hard it may work: a profile picked for the graphics card, or every setting by hand.
                static const char* const kProfiles[] = {"Gaming", "Balanced", "Quality", "Custom"};
                static const char* const kProfileNote[] = {
                    "Leaves the most to your game: the quickest answer and the least graphics memory.",
                    "A second or two a line on a recent graphics card.",
                    "Closest to your voice: ten seconds of your recording and more passes. About twice as slow as Balanced.",
                    "Your own settings, below.",
                };
                int profile = std::max(0, std::min(3, c.omniProfile));
                fieldLabel("Performance");
                if (segmented("##omniprofile", kProfiles, 4, &profile, full)) c.omniProfile = profile;
                note(kProfileNote[profile]);
                if (m.pc.known && profile != m.omniRecommended && profile != 3) {
                    char b[200];
                    std::snprintf(b, sizeof(b), TF("%s suits this PC's graphics card best (%s)."), T(kProfiles[m.omniRecommended]), m.pc.gpu.empty() ? T("none found") : m.pc.gpu.c_str());
                    note(b, kBusy);
                }
                if (profile == 3) {
                    sliderI("Passes per line", &c.omniPasses, 4, 32, "%d");
                    note("Each pass takes about a tenth of a second on a graphics card. More passes sound cleaner.");
                    toggleRow("Use ten seconds of my recording", &c.omniLong);
                    note("Closer to your voice than five seconds, and every pass takes about half as long again.");
                }
            }
            toggleRow("Carry my emotion", &c.emotion);
            note("Your tone picks the matching recording, and laughs and sighs carry over. A line you say loud and bright is spoken from your Excited recording, a quiet one from your Quiet recording. It learns how you usually sound from your first few lines.");
            note("Made by the k2-fsa team, with Boson AI's Higgs Audio. Clone your own voice, or one you have permission to use. How fast it talks follows the Speed setting on My voice.");
            if (m.chatterPackAsk) {
                note("Remove it from this PC? Its files are deleted. Your recordings stay.", kSignal);
                if (button("Remove", true, half)) {
                    act.chatterPack = 23;
                    m.chatterPackAsk = false;
                }
                ImGui::SameLine();
                if (button("Keep", false, half)) m.chatterPackAsk = false;
            } else {
                char label[96];
                std::snprintf(label, sizeof(label), T("Uninstall (%.0f MB)"), double(ch.diskBytes) / 1e6);
                if (button(label, false, full)) m.chatterPackAsk = true;
            }
        } else {
            note("Needs a graphics card from the last few years (NVIDIA, AMD or Intel) with about 3 GB of its memory free, and the hearing download above.");
            if (button("Install (2.9 GB)", true, full)) act.chatterPack = 21;
        }
    }
    if (c.localEngine == 1) {
        note("CIMA Box speaks through a voice-cloning program running on your PC. Install one, start its server, and put its address here. "
             "The program has to answer OpenAI-style speech requests (most have a server that does).");
        fieldLabel("Address");
        ImGui::SetNextItemWidth(full);
        ImGui::InputText("##ttsurl", &c.localTtsUrl);
        fieldLabel("Voice");
        ImGui::SetNextItemWidth(full);
        ImGui::InputText("##ttsvoice", &c.localTtsVoice);
        note("The name of the voice or recording, as it's called in that program.");
        fieldLabel("Model (if the program asks for one)");
        ImGui::SetNextItemWidth(full);
        ImGui::InputText("##ttsmodel", &c.localTtsModel);
        if (button(m.previewing == "local" ? "Stop" : "Preview", true, full)) m.previewWanted = m.previewing == "local" ? "stop" : "local";
        note("If nothing plays, the reason is in the log (Settings > About).");
    }
    if (c.localEngine == 0) {
    ImGui::PushID("speakpack");
    if (sp.stage == kSpeakDownloading) {
        const double total = 135e6;
        char label[64];
        std::snprintf(label, sizeof(label), "%.0f / %.0f MB", double(sp.gotBytes) / 1e6, total / 1e6);
        const float bw = ImGui::CalcTextSize(T("Stop")).x + ImGui::GetStyle().FramePadding.x * 2.f + em();
        ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.55f));
        ImGui::ProgressBar(std::min(1.f, float(double(sp.gotBytes) / total)), ImVec2(full - bw - gapX, 0), label);
        ImGui::PopStyleColor();
        ImGui::SameLine();
        if (button("Stop", false, bw)) act.speakPack = 2;
    } else if (sp.stage == kSpeakInstalled) {
        if (!sp.error.empty()) note(T(sp.error.c_str()), kDanger);
        else note("Installed: a voice on this PC speaks your translation, in about a second and with no graphics memory, in 31 languages.", kText);
        if (sp.chineseStage == kSpeakDownloading) {
            const double total = 160e6;
            char label[64];
            std::snprintf(label, sizeof(label), "%.0f / %.0f MB", double(sp.chineseGotBytes) / 1e6, total / 1e6);
            const float bw = ImGui::CalcTextSize(T("Stop")).x + ImGui::GetStyle().FramePadding.x * 2.f + em();
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.55f));
            ImGui::ProgressBar(std::min(1.f, float(double(sp.chineseGotBytes) / total)), ImVec2(full - bw - gapX, 0), label);
            ImGui::PopStyleColor();
            ImGui::SameLine();
            if (button("Stop", false, bw)) act.speakPack = 2;
        } else if (sp.chineseStage == kSpeakInstalled) {
            note("Chinese is added: it has one voice of its own, so the voice picker below doesn't change it.");
        } else {
            note("Chinese isn't one of the 31. It's a separate voice you can add:");
            if (button("Add the Chinese voice (160 MB)", false, full)) act.speakPack = 4;
        }
        if (sp.error.empty()) {
            fieldLabel("Voice");
            voiceCombo(m);
            note("Ten voices of its own. The arrow plays a line in your headphones.");
        }
        if (m.speakPackAsk) {
            note("Remove speaking from this PC? Its files are deleted, and Local Voice can't speak until it's downloaded again.", kSignal);
            if (button("Remove", true, half)) {
                act.speakPack = 3;
                m.speakPackAsk = false;
            }
            ImGui::SameLine();
            if (button("Keep", false, half)) m.speakPackAsk = false;
        } else {
            char label[96];
            std::snprintf(label, sizeof(label), T("Uninstall (%.0f MB)"), double(sp.diskBytes) / 1e6);
            if (button(label, false, full)) m.speakPackAsk = true;
        }
    } else {
        note("A voice on this PC reads your translation out loud: about a second per sentence, no graphics memory, 31 languages, ten voices.");
        if (!sp.error.empty()) note(T(sp.error.c_str()), kDanger);
        if (button("Install (135 MB)", true, full)) act.speakPack = 1;
    }
    ImGui::PopID();

    }
    }
    if (part == 2) {
    const MatchState& vm = m.matchPack;
    if (clonesVoice(c.localEngine) && vm.stage == kMatchInstalled) {
        if (vm.voiceName.empty()) {
            note(c.localEngine == 5 ? "Qwen3-TTS is speaking with the voice it comes with. Record yours to sound like you."
                                    : "OmniVoice is speaking with the voice it comes with. Record yours to sound like you.", kText);
        } else {
            std::string has = T("Everyday");
            for (const std::string& mood : m.omniPack.moods) has += std::string(", ") + T(mood == "lively" ? "Excited" : "Quiet");
            note(vm.voiceName + ": " + has, kText);
        }
        if (button("Open the voice studio", true, full)) gVoiceStudio = true;
        note("It shows what to read and how, for your everyday, excited and quiet voice.");
        gap(0.4f);
    }
    ImGui::PushID("matchpack");
    if (vm.stage == kMatchDownloading) {
        const double total = 130e6;
        char label[64];
        std::snprintf(label, sizeof(label), "%.0f / %.0f MB", double(vm.gotBytes) / 1e6, total / 1e6);
        const float bw = ImGui::CalcTextSize(T("Stop")).x + ImGui::GetStyle().FramePadding.x * 2.f + em();
        ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.55f));
        ImGui::ProgressBar(std::min(1.f, float(double(vm.gotBytes) / total)), ImVec2(full - bw - gapX, 0), label);
        ImGui::PopStyleColor();
        ImGui::SameLine();
        if (button("Stop", false, bw)) act.matchPack = 2;
    } else if (vm.stage == kMatchInstalled) {
        if (!vm.error.empty()) note(T(vm.error.c_str()), kDanger);
        if (m.voiceRecLeft > 0) {
            char line[96];
            std::snprintf(line, sizeof(line), T("Recording: %.0f seconds. Read anything out loud, in your normal voice."), std::floor(m.voiceRecLeft));
            note(line, kSignal);
            ImGui::ProgressBar(m.voiceRecLeft / 30.f, ImVec2(full, em() * 0.5f), "");
            ImGui::BeginDisabled(m.voiceRecLeft < 3.f);  // under three seconds says too little about a voice
            if (button("Save the recording", true, full)) act.stopVoiceRecording = true;
            ImGui::EndDisabled();
        } else if (vm.reading) {
            note("Learning your voice...", kBusy);
        } else {
            note(clonesVoice(c.localEngine) ? "Or add one quickly here. Use your own voice, or one you have permission to use."
                                    : "Record 10 to 30 seconds of a voice. Use your own, or one you have permission to use.");
            ImGui::BeginDisabled(!c.enabled);
            if (button("Record", vm.voices.empty(), half)) act.recordVoiceSample = true;
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (button("Import a file", false, half)) act.pickVoiceSample = true;
            if (!c.enabled) note("Turn on \"Your mic\" (top right of My voice) to record.", kBusy);
            if (!vm.voices.empty()) {
                fieldLabel("My recordings");
                note("Click a recording to speak with it.");
                static std::string renaming, newName;  // the recording whose name is being typed
                for (const std::string& name : vm.voices) {
                    ImGui::PushID(name.c_str());
                    const bool inUse = (c.localMatch || clonesVoice(c.localEngine)) && name == vm.voiceName;
                    const float bw = ImGui::GetFrameHeight();
                    if (renaming == name) {
                        ImGui::SetNextItemWidth(full - (ImGui::CalcTextSize(T("Save")).x + ImGui::GetStyle().FramePadding.x * 2.f + em()) - gapX);
                        const bool enter = ImGui::InputText("##newname", &newName, ImGuiInputTextFlags_EnterReturnsTrue);
                        ImGui::SameLine();
                        if (button("Save", true, ImGui::CalcTextSize(T("Save")).x + ImGui::GetStyle().FramePadding.x * 2.f + em()) || enter) {
                            if (!newName.empty() && newName != name) {
                                act.renameVoiceFrom = name;
                                act.renameVoiceTo = newName;
                            }
                            renaming.clear();
                        }
                    } else {
                        // Play, then the name (a click makes it the voice), then the two quiet ways to change it.
                        (void)bw;
                        if (ImGui::ArrowButton("##play", ImGuiDir_Right)) act.playVoiceSample = name;
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", T("Play this recording"));
                        ImGui::SameLine();
                        const char* rename = T("Rename");
                        const char* erase = T("Delete");
                        const float small = ImGui::GetFontSize() * 0.9f, rowH = ImGui::GetFrameHeight();
                        const float renameW = ImGui::GetFont()->CalcTextSizeA(small, FLT_MAX, 0.f, rename).x, eraseW = ImGui::GetFont()->CalcTextSizeA(small, FLT_MAX, 0.f, erase).x;
                        const ImVec2 at = ImGui::GetCursorScreenPos();
                        const bool rowHot = ImGui::IsMouseHoveringRect(ImVec2(at.x - rowH * 1.4f, at.y), ImVec2(at.x + ImGui::GetContentRegionAvail().x, at.y + rowH));
                        const float linksW = rowHot ? renameW + eraseW + em() * 1.3f : 0.f;
                        const float nameW = std::max(em() * 3.f, ImGui::GetContentRegionAvail().x - linksW);
                        if (ImGui::InvisibleButton("##use", ImVec2(nameW, rowH)) && !inUse) act.useVoiceSample = name;
                        const bool nameHot = ImGui::IsItemHovered();
                        if (nameHot && !inUse) ImGui::SetTooltip("%s", T("Speak with this recording"));
                        ImDrawList* d = ImGui::GetWindowDrawList();
                        const float textY = at.y + (rowH - ImGui::GetTextLineHeight()) * 0.5f;
                        float nameX = at.x;
                        if (inUse) {
                            d->AddCircleFilled(ImVec2(at.x + em() * 0.25f, at.y + rowH * 0.5f), em() * 0.2f, col(kSignal), 16);
                            nameX += em() * 0.75f;
                        }
                        d->PushClipRect(at, ImVec2(at.x + nameW - em() * 0.3f, at.y + rowH), true);
                        d->AddText(ImVec2(nameX, textY), col(inUse || nameHot ? kText : ImVec4(kText.x, kText.y, kText.z, 0.8f)), name.c_str());
                        d->PopClipRect();
                        const float smallY = at.y + (rowH - small) * 0.5f;
                        ImGui::SameLine(0, 0);
                        const ImVec2 r0(at.x + nameW + em() * 0.2f, at.y);
                        if (rowHot) {
                            ImGui::SetCursorScreenPos(r0);
                            if (ImGui::InvisibleButton("##rename", ImVec2(renameW, rowH))) {
                                renaming = name;
                                newName = name;
                            }
                            d->AddText(ImGui::GetFont(), small, ImVec2(r0.x, smallY), col(ImGui::IsItemHovered() ? kText : kMuted), rename);
                            const ImVec2 r1(r0.x + renameW + em() * 0.9f, at.y);
                            ImGui::SetCursorScreenPos(r1);
                            if (ImGui::InvisibleButton("##delete", ImVec2(eraseW, rowH))) act.forgetVoiceSample = name;
                            d->AddText(ImGui::GetFont(), small, ImVec2(r1.x, smallY), col(ImGui::IsItemHovered() ? kDanger : kMuted), erase);
                        }
                        ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + rowH));
                        ImGui::Dummy(ImVec2(0, 0));
                    }
                    ImGui::PopID();
                }
            }
        }
        if (kCloneLocally) {  // (OmniVoice is removed from its own panel)
            if (m.matchPackAsk) {
                note("Remove voice matching from this PC? Its files and all your recordings are deleted.", kSignal);
                if (button("Remove", true, half)) {
                    act.matchPack = 3;
                    m.matchPackAsk = false;
                }
                ImGui::SameLine();
                if (button("Keep", false, half)) m.matchPackAsk = false;
        }
    } else {
            char label[96];
            std::snprintf(label, sizeof(label), T("Uninstall (%.0f MB)"), double(vm.diskBytes) / 1e6);
            if (!clonesVoice(c.localEngine) && button(label, false, full)) m.matchPackAsk = true;  // (a cloning model is removed from its own panel)
        }
    } else {
        note("Makes the voice on this PC sound like a recording of you: its tone, not its accent. Adds about 1 to 2 seconds per line, with no graphics memory.");
        if (!vm.error.empty()) note(T(vm.error.c_str()), kDanger);
        if (button("Download (130 MB)", false, full)) act.matchPack = 1;
    }
    ImGui::PopID();

    }
}

void localModels(Settings& c) {
    if (!gUi || !gAct) return;
    UiModel& m = *gUi;
    UiActions& act = *gAct;
    const LocalState& ls = m.local;
    ImGui::PushID("localmodels");
    // Said plainly, before anything is downloaded.
    note("Good to know: local models work, but they run on your PC's own power, next to your game. For the best "
         "translations and speed with almost no load on your PC, an API key (Gemini, Claude or OpenAI) is the better choice.", kBusy);
    const std::vector<LocalModel>& all = localCatalog();
    // This PC, and how each model would do on it.
    const PcSpecs& pc = m.pc;
    auto fitOf = [&](const LocalModel& lm) { return rateLocalFit(pc, lm.memoryGb); };
    auto fitColor = [](int fit) { return fit == kFitGood ? kSignal : fit == kFitTight ? kBusy : kDanger; };
    auto fitWord = [](int fit) -> const char* {
        return fit == kFitGood ? "Good fit" : fit == kFitTight ? "Tight" : fit == kFitSlow ? "Slow here" : fit == kFitNo ? "Not for this PC" : "";
    };
    if (pc.known) {
        char line[300];
        if (!pc.gpu.empty())
            std::snprintf(line, sizeof(line), TF("This PC: %s with %.0f GB, and %.0f GB of memory."), pc.gpu.c_str(),
                          double(pc.gpuBytes) / 1073741824.0, double(pc.ramBytes) / 1073741824.0);
        else
            std::snprintf(line, sizeof(line), TF("This PC: no separate graphics card found, and %.0f GB of memory."),
                          double(pc.ramBytes) / 1073741824.0);
        note(line);
    }
    {   // Older models still on the disk (the ones the Uncensored models replaced): said once, up top,
        // with one button that frees all of them. Nothing is ever deleted without that click.
        uint64_t oldBytes = 0;
        for (const LocalModel& lm : all)
            if (lm.retired)
                for (const LocalModelState& s : ls.models)
                    if (s.id == lm.id) oldBytes += s.stage == kModelInstalled ? s.bytes : s.done;
        if (oldBytes > 0) {
            char line[400];
            std::snprintf(line, sizeof(line), TF("Older models are still on this PC, taking %s. The Uncensored ones below replace them: download one, then delete the old ones here."),
                          gigabytes(oldBytes).c_str());
            note(line, kBusy);
            if (button("Delete the older models", false, ImGui::GetContentRegionAvail().x)) act.localRemoveRetired = true;
            gap(0.3f);
        }
    }
    fieldLabel("Model");
    auto stateOf = [&](const std::string& id) -> const LocalModelState* {
        for (const LocalModelState& s : ls.models)
            if (s.id == id) return &s;
        return nullptr;
    };
    // The one showing: the one in use, or the first on the list until something is picked.
    // Until something is picked: the one in use, else the biggest one that's a good fit for this PC
    // (the lightest when none is). The big ones are only ever someone's own choice, and a model that
    // is no longer offered only shows where it's already downloaded (or half downloaded).
    auto offered = [&](const LocalModel& lm) {
        if (!lm.retired) return true;
        const LocalModelState* s = stateOf(lm.id);
        return s && (s->stage != kModelNone || s->done > 0);
    };
    if (!findLocalModel(m.localView) || !offered(*findLocalModel(m.localView))) {
        m.localView = all[0].id;
        for (const LocalModel& lm : all)
            if (!lm.byChoice && !lm.retired && fitOf(lm) == kFitGood) m.localView = lm.id;
        if (const LocalModel* mine = findLocalModel(c.localModel); mine && offered(*mine)) m.localView = c.localModel;
    }
    auto statusOf = [&](const LocalModel& lm) -> std::string {
        const LocalModelState* s = stateOf(lm.id);
        if (!s) return {};
        if (s->stage == kModelInstalled) return T(c.localModel == lm.id ? "Active" : "Installed");
        if (s->stage == kModelDownloading && s->total > 0) return std::to_string(int(100.0 * double(s->done) / double(s->total))) + "%";
        if (s->stage == kModelQueued || s->stage == kModelChecking || s->stage == kModelDownloading) return "...";
        return {};
    };
    auto sizeLine = [&](const LocalModel& lm) {
        const LocalModelState* s = stateOf(lm.id);
        char line[160];
        std::snprintf(line, sizeof(line), TF("%.1f GB download, needs about %d GB of memory"),
                      s && s->total > 0 ? double(s->total) / 1e9 : lm.sizeGb, lm.memoryGb);
        return std::string(line);
    };
    const LocalModel& view = *findLocalModel(m.localView);
    const std::string preview = std::string(T(view.level)) + " \xC2\xB7 " + view.name;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##localmodel", preview.c_str(), ImGuiComboFlags_HeightLarge)) {
        const float rowH = ImGui::GetTextLineHeight() * 2.f + em() * 0.45f;
        for (const LocalModel& lm : all) {
            if (!offered(lm)) continue;
            ImGui::PushID(lm.id);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            const float rowW = ImGui::GetContentRegionAvail().x;
            if (ImGui::Selectable("##pick", m.localView == lm.id, 0, ImVec2(0, rowH))) {
                m.localView = lm.id;
                m.localDeletePick.clear();
                const LocalModelState* s = stateOf(lm.id);
                if (s && s->stage == kModelInstalled) c.localModel = lm.id;  // a downloaded one: picking it uses it
            }
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const bool inUse = c.localModel == lm.id && stateOf(lm.id) && stateOf(lm.id)->stage == kModelInstalled;
            dl->AddText(ImVec2(at.x + em() * 0.3f, at.y + em() * 0.1f), col(inUse ? kSignal : kText),
                        (std::string(T(lm.level)) + " \xC2\xB7 " + lm.name).c_str());
            const std::string st = statusOf(lm);
            if (!st.empty())
                dl->AddText(ImVec2(at.x + rowW - ImGui::CalcTextSize(st.c_str()).x - em() * 0.3f, at.y + em() * 0.1f),
                            col(inUse ? kSignal : kMuted), st.c_str());
            const float y2 = at.y + em() * 0.15f + ImGui::GetTextLineHeight();
            dl->AddText(ImVec2(at.x + em() * 0.3f, y2), col(kMuted), sizeLine(lm).c_str());
            const int fit = fitOf(lm);
            if (fit != kFitUnknown) {  // how it would do on this PC
                const char* word = T(fitWord(fit));
                dl->AddText(ImVec2(at.x + rowW - ImGui::CalcTextSize(word).x - em() * 0.3f, y2), col(fitColor(fit)), word);
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    {   // The one showing: what it's for, and its one button.
        const LocalModel& lm = view;
        static const LocalModelState none;
        const LocalModelState& s = stateOf(lm.id) ? *stateOf(lm.id) : none;
        ImGui::PushID(lm.id);
        const bool installed = s.stage == kModelInstalled;
        const bool busy = s.stage == kModelQueued || s.stage == kModelDownloading || s.stage == kModelChecking;
        const float full = ImGui::GetContentRegionAvail().x, gapX = ImGui::GetStyle().ItemSpacing.x;
        note(sizeLine(lm) + ".");
        note(lm.blurb);
        if (lm.retired) note("An older model: the Uncensored ones in the list replace it. You can keep using it or delete it.", kBusy);
        const int fit = fitOf(lm);
        if (fit != kFitUnknown)
            note(fit == kFitGood    ? "On this PC: a good fit."
                 : fit == kFitTight ? "On this PC: it fits your graphics card, but it's tight while a game is running. Expect some stutter."
                 : fit == kFitSlow  ? "On this PC: too big for your graphics card. It would run on the processor: slow, and the lines come late."
                                    : "On this PC: not recommended. There isn't enough memory for it.",
                 fitColor(fit));
        if (busy) {
            const float frac = s.total > 0 ? float(double(s.done) / double(s.total)) : 0.f;
            const std::string label = s.stage == kModelChecking ? std::string(T("Checking the download")) + dots()
                                    : s.stage == kModelQueued   ? std::string(T("Waiting for the other download"))
                                                                : gigabytes(s.done) + " / " + gigabytes(s.total);
            const float bw = ImGui::CalcTextSize(T("Stop")).x + ImGui::GetStyle().FramePadding.x * 2.f + em();
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.55f));
            ImGui::ProgressBar(s.stage == kModelChecking ? 1.f : frac, ImVec2(full - bw - gapX, 0), label.c_str());
            ImGui::PopStyleColor();
            ImGui::SameLine();
            if (button("Stop", false, bw)) act.localCancel = lm.id;
        } else if (!installed) {
            if (s.stage == kModelFailed) note(T(s.message), kDanger);
            char dl[120];
            if (s.done > 0) std::snprintf(dl, sizeof(dl), TF("Continue the download (%s left)"), gigabytes(s.total > s.done ? s.total - s.done : 0).c_str());
            else std::snprintf(dl, sizeof(dl), TF("Download (%s)"), gigabytes(s.total > 0 ? s.total : uint64_t(lm.sizeGb * 1e9)).c_str());
            const bool partial = s.done > 0;
            const float half = (full - gapX) * 0.5f;
            if (button(dl, true, partial ? half : full)) act.localDownload = lm.id;
            if (partial) {
                ImGui::SameLine();
                if (button("Delete", false, half)) act.localRemove = lm.id;
            }
        } else if (m.localDeletePick == lm.id) {
            char q[160];
            std::snprintf(q, sizeof(q), TF("Delete %s? It frees %s."), lm.name, gigabytes(s.bytes).c_str());
            note(q, kSignal);
            const float half = (full - gapX) * 0.5f;
            if (button("Delete", true, half)) {
                act.localRemove = lm.id;
                m.localDeletePick.clear();
            }
            ImGui::SameLine();
            if (button("Cancel", false, half)) m.localDeletePick.clear();
        } else {
            if (button("Delete", false, full)) m.localDeletePick = lm.id;
        }
        gap(0.25f);
        ImGui::PopID();
    }
    // A download that just finished and nothing in use yet: it's used (the main loop picks it).
    // What the chosen one is doing right now.
    if (ls.engine == kEngineGetting) {
        const std::string got = ls.engineTotal > 0 ? " (" + std::to_string(int(100.0 * double(ls.engineDone) / double(ls.engineTotal))) + "%)" : std::string();
        note(std::string(T("Getting the engine that runs the models")) + got + dots(), kBusy);
    } else if (ls.engine == kEngineStarting) {
        note(std::string(T("Loading the model")) + dots(), kBusy);
    } else if (ls.engine == kEngineReady) {
        // Which graphics card it's on (any make: NVIDIA, AMD, Intel), so it's plain that it's being used.
        char on[200];
        if (!ls.engineMessage.empty()) note(T(ls.engineMessage), kBusy);
        else if (!ls.device.empty()) { std::snprintf(on, sizeof(on), TF("Ready, on %s."), ls.device.c_str()); note(on, kSignal); }
        else note(T(c.localGpu ? "Ready, on the graphics card." : "Ready, on the processor."), kSignal);
    } else if (ls.engine == kEngineFailed) {
        note(T(ls.engineMessage), kDanger);
    }
    toggleRow("Use the graphics card", &c.localGpu);
    note("Works with NVIDIA, AMD and Intel cards, and is much faster. Turn it off if your game stutters: the model then runs on the processor, slowly.");
    {   // NVIDIA's own engine: only offered where there is an NVIDIA card to use it, and only by choice.
        std::string card = pc.gpu;
        for (char& ch : card) ch = char(std::tolower(static_cast<unsigned char>(ch)));
        const bool nvidiaCard = card.find("nvidia") != std::string::npos || card.find("geforce") != std::string::npos;
        if (nvidiaCard && c.localGpu) {
            toggleRow("Use NVIDIA's own engine", &c.localNvidia);
            note(c.localNvidia ? "Made by NVIDIA for its cards, and usually faster on them. The first time, it downloads about 0.6 GB more. "
                                 "If it can't be used on this PC, CIMA Box goes back to the standard engine by itself and says so here."
                               : "Off: the standard engine, which works on every graphics card.");
        }
    }
    if (ls.diskBytes > 0) {
        char d[120];
        std::snprintf(d, sizeof(d), TF("Local models use %s on this PC. Deleting them all frees everything."), gigabytes(ls.diskBytes).c_str());
        note(d);
    }
    note("Until a model is loaded, and for lines it can't do, your backup translates (DeepL, Microsoft or Free).");
    ImGui::PopID();
}

// Listen's status names a program or device; the sentence around it is translated.
// (T("the default speakers"), T("the default input"): names Listen puts into its status.)
std::string listenStatusText(const std::string& s) {
    auto between = [&](const char* pre, const char* post, std::string& mid) {
        const size_t a = std::strlen(pre), b = std::strlen(post);
        if (s.size() < a + b || s.compare(0, a, pre) != 0 || s.compare(s.size() - b, b, post) != 0) return false;
        mid = s.substr(a, s.size() - a - b);
        return true;
    };
    std::string name;
    char out[512];
    if (between("Listening to everything playing on ", ".", name)) {
        std::snprintf(out, sizeof(out), TF("Listening to everything playing on %s."), T(name));
        return out;
    }
    if (between("Waiting for ", " to start.", name)) {
        std::snprintf(out, sizeof(out), TF("Waiting for %s to start."), name.c_str());
        return out;
    }
    if (s != "Listening to one application needs Windows." && between("Listening to ", ".", name)) {
        std::snprintf(out, sizeof(out), TF("Listening to %s."), T(name));
        return out;
    }
    return T(s);
}

void appCombo(UiModel& m, UiActions& act, std::string& app, const char* id = "##app") {
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo(id, app.empty() ? T("Pick an application") : app.c_str(), ImGuiComboFlags_HeightLarge)) {
        if (ImGui::IsWindowAppearing()) act.refreshApps = true;  // the list arrives on the next frame
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputTextWithHint("##appname", T("Or type its file name, like VRChat.exe"), &app);
        for (const AppInfo& a : m.apps) {
            ImGui::PushID(int(a.pid));
            if (ImGui::Selectable(a.exe.c_str(), a.exe == app)) app = a.exe;
            ImGui::SameLine();
            ImGui::TextColored(kMuted, "%s", a.title.c_str());
            ImGui::PopID();
        }
        if (m.apps.empty())
            ImGui::TextColored(kMuted, "%s", T(kAppCaptureSupported ? "No open programs found." : "Not available on this system."));
        ImGui::EndCombo();
    }
}
void appCombo(UiModel& m, UiActions& act) { appCombo(m, act, m.cfg.listen.app); }

void listenSourcePanel(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    ListenSettings& l = c.listen;
    static const char* const kTabs[] = {"Source", "Translation", "Captions"};
    static int tab = 0;
    pageTabs("##listentab", kPageListen, kTabs, 3, tab);

    if (tab == 0) {
    {   // Who writes down what is heard. Listen can use another service than your own voice does.
        static const char* const kWho[] = {"Same as my voice", "ElevenLabs", "Fish Audio", "This PC"};
        l.hearWith = std::max(0, std::min(3, l.hearWith));
        fieldLabel("Captions written by");
        segmented("##listenhears", kWho, 4, &l.hearWith);
        const int who = l.hearWith == 0 ? (c.runMode == kModeLocal ? 3 : c.runMode == kModeFish ? 2 : 1) : l.hearWith;
        if (who == 1 && c.apiKey.empty()) note("Needs your ElevenLabs key (Settings > Accounts).", kBusy);
        else if (who == 2 && c.fishKey.empty()) note("Needs your Fish Audio key (Settings > Accounts).", kBusy);
        else if (who == 3 && !m.hearPack.installed()) note("Needs a hearing model from the Local Voice page.", kBusy);
        else note(who == 3 ? "Written down on this PC: free, and nothing is sent anywhere."
                           : "Every phrase other people say is paid for, by the second. \"This PC\" writes them down for free.");
        gap(0.4f);
    }
    fieldLabel("Listen to");
    static const char* const kSources[] = {"App", "Speakers", "Input"};
    segmented("##source", kSources, 3, &l.source);
    if (l.source == kSrcApp) {
        appCombo(m, act);
        note(kAppCaptureSupported ? "Only this program's sound is captioned. It reconnects by itself when the program restarts."
                                  : "Needs Windows. Pick an input device on this system.");
    } else if (l.source == kSrcSpeakers) {
        deviceCombo("##listenspeakers", m.outputDevices, l.speakers);
        note("Everything playing there is captioned, including the new voice if you hear it on the same device.");
    } else {
        deviceCombo("##listeninput", m.inputDevices, l.input);
        note("For a virtual cable or a second microphone.");
    }

    meter(m.listen.levelDb, m.listenMeterDb, l.thresholdDb, m.listen.hearing, true);
    sliderF("Opens above", &l.thresholdDb, -70.f, 0.f, "%.0f dB");
    note("Set the marker above the game's background sound and below the voices.");
    fieldLabel("Turn Listen on and off");
    keyBinder(m, 15, c.fx.listenKey);
    note(kGlobalHotkey ? "A key for it: one press switches Listen on, the next switches it off. Works while a game has focus."
                       : "A key for it: one press switches Listen on, the next switches it off.");
    return;
    }
    if (tab == 1) {
    fieldLabel("They speak");
    languageCombo("##listenfrom", l.fromLang, true);
    if (!l.fromLang.empty()) {
        toggleRow("Only this language", &l.onlyFromLang);
        if (l.onlyFromLang)
            note("Speech in any other language gets no caption. Very short replies can't always be told apart, so one may slip through "
                 "now and then, or be missed.");
    }
    fieldLabel("Translate into");
    languageCombo("##listento", l.toLang, false);
    translationService(c, true);
    return;
    }
    fieldLabel("In a crowd, caption");
    static const char* const kFocus[] = {"Everyone", "Nearby", "In front"};
    segmented("##focus", kFocus, 3, &l.focus);
    note(l.focus == kFocusNear    ? "Only the loudest voices, which in VRChat are the people closest to you. The chatter further away gets no captions."
         : l.focus == kFocusFront ? "Only the voice you're facing: sound from the sides is turned down before it's written down. It can't tell in "
                                    "front from behind, and needs stereo sound (an application or your speakers)."
                                  : "Everyone it can hear. With many people talking at once, captions get mixed up: try Nearby or In front.");

    fieldLabel("Captions appear");
    static const char* const kPaces[] = {"Sooner", "Balanced", "Fuller"};
    segmented("##pace", kPaces, 3, &l.pace);
    note(l.pace == kPaceQuick  ? "Splits at short pauses. Quickest, but half sentences translate worse."
         : l.pace == kPaceFull ? "Waits for whole sentences. Best wording, a few seconds later."
                               : "Splits at natural pauses.");
    if (c.runMode != kModeLocal || m.hearPack.stage[kHearApart] == kHearInstalled) toggleRow("Tell speakers apart", &l.tellApart);  // Local Voice: once its download is there
    const bool twice = l.tellApart && c.fx.liveCaptions && (l.hearWith == 1 || (l.hearWith == 0 && c.runMode == kModeEleven));
    if (twice) {
        toggleRow("Tell them apart on this PC", &l.apartHere);
        const bool have = m.hearPack.installed() && m.hearPack.stage[kHearApart] == kHearInstalled;
        if (!l.apartHere) {
            note("Costs more with \"Captions while they talk\" on: each phrase is then sent to ElevenLabs twice, once live and once to tell who said what. "
                 "Telling them apart on this PC sends it once.", kBusy);
        } else if (have) {
            note("Each phrase is sent to ElevenLabs once, and this PC works out who said what. A phrase under 2.5 seconds counts as one speaker.");
        } else {
            note("Needs two downloads on the Local Voice page: a hearing model and \"Speaker labels\". Until they are there, ElevenLabs tells them apart as before.", kBusy);
            if (button("Open the downloads", false, em() * 14.f)) c.page = kPageLocal;
        }
    }
    toggleRow("Show the original words", &l.showOriginal);
    toggleRow("Skip speech in my language", &l.onlyOtherLanguages);
    toggleRow("Skip sounds that aren't a voice", &l.skipNoVoice);
    if (l.skipNoVoice || l.cleanWords) {  // the pack gets itself; this only says so while it does, or if it couldn't
        if (m.cleanPack.stage == kCleanSoundDownloading)
            note("Getting voice detection (about 10 MB, once). Until it's here, every sound loud enough is sent to the speech "
                 "service, as before.", kBusy);
        else if (!m.cleanPack.error.empty())
            note("Voice detection couldn't be downloaded or loaded on this PC, so every sound loud enough is sent to the speech "
                 "service, as before. CIMA Box tries again the next time it starts.", kBusy);
    }
    toggleRow("Clean noisy phrases (trial)", &l.cleanWords);
    if (l.cleanWords)
        note("A hiss, a fan or a hum is taken out from under a voice before the words are written down. Only for noisy phrases, "
             "and not for the words shown while someone is still talking. If the words get worse, turn it off.");
    toggleRow("Send to VRChat chatbox", &l.chatbox);
    if (l.chatbox) note("Shows above your avatar, so people near you can read it too. Needs OSC turned on in VRChat.");
    sliderF("Caption size", &l.textScale, 0.9f, 2.4f, "%.1fx");
}

// Text with a solid black box behind it (Features > Big, high-contrast captions).
void contrastBox(ImDrawList* dl, ImVec2 a, ImVec2 b) {
    dl->AddRectFilled(ImVec2(a.x - em() * 0.3f, a.y - em() * 0.1f), ImVec2(b.x + em() * 0.3f, b.y + em() * 0.1f),
                      IM_COL32(0, 0, 0, 235), em() * 0.25f);
}

// Right-click a line from someone: mute that voice for this session.
void muteMenu(UiModel& m, int voiceId) {
    if (voiceId < 0 || !ImGui::BeginPopupContextItem("##mutemenu")) return;
    if (ImGui::MenuItem(T("Mute this voice"))) m.mutedVoices.push_back(voiceId);
    ImGui::EndPopup();
}

// `nameIt`: say whose line it is ("Voice 2"). Off for a line right after another by the same
// voice: the coloured bar already says so, and a list of the same label over and over is noise.
void captionLine(UiModel& m, const CaptionLine& line, float fontSize, bool showOriginal, bool live = false, bool nameIt = true) {
    const bool people = m.cfg.fx.voiceIds;  // voices are followed across captions
    const bool person = line.voiceId >= 0 && people;
    if (person && std::find(m.mutedVoices.begin(), m.mutedVoices.end(), line.voiceId) != m.mutedVoices.end()) return;
    // Every line gets the same indent and a bar, so the text always starts at the same place: a
    // voice's colour when it's known, a quiet bar and no number when it isn't (too short, between
    // two voices, or only one person talking) rather than a number that would be a guess.
    const bool tagged = true;
    const bool unnamed = people ? !person : line.speaker < 0;
    const ImVec4 color = person ? kPeople[line.voiceId % 12] : unnamed ? kLine : kVoices[line.speaker % 4];
    const bool contrast = m.cfg.fx.highContrast;
    if (contrast) fontSize *= 1.2f;
    const float indent = em() * 0.9f;
    const ImVec2 start = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (contrast) dl->ChannelsSplit(2), dl->ChannelsSetCurrent(1);
    if (tagged) ImGui::Indent(indent);
    ImGui::BeginGroup();
    if (tagged && !unnamed && nameIt) {
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.85f);
        ImGui::TextColored(color, TF("Voice %d"), (person ? line.voiceId : line.speaker) + 1);
        ImGui::PopFont();
    }
    ImGui::PushFont(contrast ? gSemibold : nullptr, fontSize);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::PushStyleColor(ImGuiCol_Text, live ? kMuted : contrast ? ImVec4(1, 1, 1, 1) : kText);
    ImGui::TextUnformatted(line.text.c_str());
    ImGui::PopStyleColor();
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    if (showOriginal && !line.original.empty()) {
        ImGui::PushFont(nullptr, std::max(ImGui::GetStyle().FontSizeBase * 0.9f, fontSize * 0.72f));
        ImGui::PushStyleColor(ImGuiCol_Text, contrast ? ImVec4(0.85f, 0.85f, 0.85f, 1) : kMuted);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(line.original.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        ImGui::PopFont();
    }
    ImGui::EndGroup();
    if (contrast) {
        dl->ChannelsSetCurrent(0);
        contrastBox(dl, ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        dl->ChannelsMerge();
    }
    muteMenu(m, person ? line.voiceId : -1);
    if (tagged) {
        ImGui::Unindent(indent);
        const float bar = std::max(2.f, std::floor(em() * 0.2f));
        // The same voice going on: one unbroken bar down its lines, joined to the line above.
        const float top = nameIt ? start.y + 2 : start.y - ImGui::GetStyle().ItemSpacing.y;
        dl->AddRectFilled(ImVec2(start.x, top), ImVec2(start.x + bar, ImGui::GetItemRectMax().y - 2), col(color), bar * 0.5f);
    }
}

// The feed itself, newest at the bottom. Call inside the scrolling child.
void captionFeed(UiModel& m, float scale, const char* emptyHint) {
    const ListenSettings& l = m.cfg.listen;
    const float base = ImGui::GetStyle().FontSizeBase;
    if (m.captions.empty() && !m.listen.hearing) {
        gap(0.6f);
        note(emptyHint);
        return;
    }
    // The language and time are said once and then only when they change, and a voice is named
    // once per run of its lines: a conversation reads as a conversation, not as a list of labels.
    std::string lastHead;
    int lastVoice = -2;
    for (const Caption& c : m.captions) {
        ImGui::PushID(int(c.id & 0x7FFFFFFF));
        const std::string what = c.screen ? T("On screen") : c.pending ? T("Just heard") : c.language;
        const std::string head = what + "|" + c.time;
        if (head != lastHead) {
            if (!lastHead.empty()) gap(0.35f);
            ImGui::PushFont(nullptr, base * 0.85f);
            ImGui::TextColored(kMuted, "%s", what.c_str());
            const float timeW = ImGui::CalcTextSize(c.time.c_str()).x;
            ImGui::SameLine();
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.f, ImGui::GetContentRegionAvail().x - timeW));
            ImGui::TextColored(kMuted, "%s", c.time.c_str());
            ImGui::PopFont();
            lastHead = head;
            lastVoice = -2;
        }
        if (c.pending && !c.live) ImGui::TextColored(kBusy, TF("Translating%s"), dots().c_str());
        for (size_t i = 0; i < c.lines.size(); ++i) {
            const CaptionLine& cl = c.lines[i];
            const int voice = m.cfg.fx.voiceIds ? cl.voiceId : (cl.speaker >= 0 ? 1000 + int(c.id % 1000) * 8 + cl.speaker : -1);
            ImGui::PushID(int(i));
            captionLine(m, cl, base * scale, l.showOriginal, c.live, voice != lastVoice);
            ImGui::PopID();
            lastVoice = voice;
        }
        gap(0.45f);
        ImGui::PopID();
    }
    if (m.listen.hearing) ImGui::TextColored(kSignal, TF("Hearing speech%s"), dots().c_str());
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.f) ImGui::SetScrollHereY(1.0f);  // follow, unless scrolled up
}

void listenStatus(const UiModel& m) {
    if (!m.listen.error.empty()) {
        note(T(m.listen.error), kDanger);
        return;
    }
    std::string s = listenStatusText(m.listen.status);
    if (m.cfg.listen.on && m.listen.lastMs > 0) {
        char b[320];
        if (m.listen.sttMs > 0)
            std::snprintf(b, sizeof(b), TF(" Last caption took %.1f s (words %.1f s, translation %.1f s)."), m.listen.lastMs / 1000.0,
                          m.listen.sttMs / 1000.0, m.listen.translateMs / 1000.0);
        else
            std::snprintf(b, sizeof(b), TF(" Last caption took %.1f s."), m.listen.lastMs / 1000.0);
        s += b;
    }
    note(s);
}

void captionsPanel(UiModel& m, UiActions& act, ImVec2 size) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(em() * 1.05f, em() * 0.9f));
    ImGui::BeginChild("captions", size, ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar();

    const float onlyW = em() * 8.4f, clearW = em() * 4.4f, spacing = ImGui::GetStyle().ItemSpacing.x;
    cardTitle("Captions");
    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.f, ImGui::GetContentRegionAvail().x - onlyW - clearW - spacing));
    if (button("Captions only", false, onlyW)) act.setCaptionsOnly = 1;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", T("A small window that stays on top, to pin in VR or keep over a game"));
    ImGui::SameLine();
    if (button("Clear", false, clearW)) act.clearCaptions = true;
    listenStatus(m);
    if (!m.listen.error.empty()) errorFixButtons(m, act, m.listen.error);
    if (!m.listenPace.empty()) note(m.listenPace);
    gap(0.2f);

    ImGui::BeginChild("feed", ImVec2(0, 0), 0, ImGuiWindowFlags_NoBackground);
    captionFeed(m, m.cfg.listen.textScale,
                m.cfg.listen.on ? "Captions show up here when someone speaks."
                                : "Turn Listen on with the switch at the top right to start captioning.");
    ImGui::EndChild();
    ImGui::EndChild();
}

void listenPage(UiModel& m, UiActions& act) {
    const float gapW = em() * 1.6f;
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float colW = std::floor((avail.x - gapW * 2) / 3.f);
    const ImVec2 origin = ImGui::GetCursorScreenPos();

    beginPanel("listensource", ImVec2(colW, avail.y), "Listen settings");
    listenSourcePanel(m, act);
    extrasFor(m, {"Captions while they talk", "Caption options", "Hear them in my ear", "Caption window over the game", "Screen translation", "Languages", "Keep a history"});
    ImGui::EndChild();

    ImGui::SetCursorScreenPos(ImVec2(origin.x + colW + gapW, origin.y));
    captionsPanel(m, act, ImVec2(avail.x - colW - gapW, avail.y));

    chevron(ImGui::GetWindowDrawList(), ImVec2(origin.x + colW + gapW * 0.5f, origin.y + avail.y * 0.5f), em() * 0.42f,
            col(m.listen.hearing || m.listen.busy ? kSignal : kLine));
}

// Nothing but the captions, for a small always-on-top window.
void captionsOnlyView(UiModel& m, UiActions& act) {
    const ListenSettings& l = m.cfg.listen;
    const float backW = em() * 8.4f;
    const ImVec4 color = !l.on ? kMuted : !m.listen.error.empty() ? kDanger : m.listen.hearing ? kSignal : kText;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float rowH = ImGui::GetFrameHeight();
    ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + em() * 0.35f, p.y + rowH * 0.5f), em() * 0.26f, col(color), 16);
    ImGui::SetCursorScreenPos(ImVec2(p.x + em() * 1.0f, p.y + (rowH - em()) * 0.5f));
    const std::string line = !m.listen.error.empty() ? std::string(T(m.listen.error)) : listenStatusText(m.listen.status);
    ImGui::PushClipRect(p, ImVec2(p.x + ImGui::GetContentRegionAvail().x - backW - em() * 0.5f, p.y + rowH), true);
    ImGui::TextColored(m.listen.error.empty() ? kMuted : kDanger, "%s", line.c_str());
    ImGui::PopClipRect();
    ImGui::SetCursorScreenPos(ImVec2(p.x + ImGui::GetWindowContentRegionMax().x - ImGui::GetWindowContentRegionMin().x - backW, p.y));
    if (button("Show controls", false, backW)) act.setCaptionsOnly = 0;
    gap(0.1f);

    ImGui::BeginChild("feed", ImVec2(0, 0), 0, ImGuiWindowFlags_NoBackground);
    captionFeed(m, l.textScale * 1.15f, l.on ? "Captions show up here when someone speaks." : "Listen is off. Show the controls to turn it on.");
    ImGui::EndChild();
}

// ---------------------------------------------------------------- VR: captions inside the headset

// A colour swatch that opens a picker. Colours are stored as 0xRRGGBB.
bool colorRow(const char* label, uint32_t* c) {
    float rgb[3] = {((*c >> 16) & 0xFF) / 255.f, ((*c >> 8) & 0xFF) / 255.f, (*c & 0xFF) / 255.f};
    ImGui::PushID(label);
    const bool changed = ImGui::ColorEdit3("##c", rgb, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(T(label));
    ImGui::PopID();
    if (changed)
        *c = (uint32_t(std::lround(rgb[0] * 255.f)) << 16) | (uint32_t(std::lround(rgb[1] * 255.f)) << 8) |
             uint32_t(std::lround(rgb[2] * 255.f));
    return changed;
}

void vrPlacementPanel(UiModel& m, UiActions& act) {
    VrSettings& v = m.cfg.vr;
    if (!m.vrSupported) note("VR captions need the Windows build with SteamVR.", kDanger);
    note(v.on ? T(m.vr.status) : T("Switch it on at the top right. It only connects while SteamVR is running."));
    if (v.on) {  // when the panel stops showing new lines: start the headset side over
        const bool glow = jumpAnchor("Reset VR captions");
        if (button("Reset VR captions", false, ImGui::CalcTextSize(T("Reset VR captions")).x + em() * 2.4f)) act.resetVr = true;
        if (glow) jumpGlow(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        note("If new captions stop showing in the headset.");
        if (m.vr.recoveries > 0) {
            char b[200];
            std::snprintf(b, sizeof(b), TF("Fixed itself %d times this session (SteamVR had dropped or refused the panel)."), m.vr.recoveries);
            note(b);
        }
    }
    gap(0.3f);

    fieldLabel("Where");
    static const char* const kPlaces[] = {"Head", "Left hand", "Right hand", "Fixed"};
    segmented("##place", kPlaces, 4, &v.placement);
    if (v.placement == kVrHead) {
        note("Moves with your head, always in view.");
    } else if (v.placement == kVrFixed) {
        note("Stays in one spot in the room, like a screen.");
        if (button("Put it in front of me")) act.placeVrHere = true;
    } else {
        note("On the back of your hand: look at your wrist to read it.");
    }

    if (v.placement == kVrHead || v.placement == kVrFixed) {
        sliderF("Distance", &v.distance, 0.4f, 3.f, "%.2f m");
        sliderF("Height", &v.height, -1.f, 0.8f, "%+.2f m");
        sliderF("Sideways", &v.sideways, -1.f, 1.f, "%+.2f m");
        sliderF("Size", &v.width, 0.25f, 2.5f, "%.2f m wide");
        if (v.placement == kVrFixed) note("After changing these, press \"Put it in front of me\" again.");
    } else {
        sliderF("Size", &v.handWidth, 0.1f, 0.5f, "%.2f m wide");
    }

    gap(0.6f);
    cardTitle("Show");
    toggleRow("What I say", &v.showMe);
    toggleRow("Original words under translations", &v.showOriginal);
    sliderF("Hide after", &v.fadeSeconds, 0.f, 30.f, v.fadeSeconds <= 0.f ? "never" : "%.0f s quiet");
    note("Captions come from the Listen page, so turn Listen on too.");
    toggleRow("Show who I'm talking to", &v.showTalkingTo);
    note("A small note at the top of the panel when translations are set for a guy, a girl or a group.");

    subheading("In VR");
    toggleRow("CIMA Box tab in the SteamVR menu", &v.dashboard);
    note("Open the SteamVR menu (the system button) and pick the CIMA Box tab to switch who you're talking to "
         "with your laser pointer.");
}

void vrLookPanel(UiModel& m) {
    VrSettings& v = m.cfg.vr;
    PanelStyle& st = v.style;

    // Preview: the panel exactly as it is drawn in the headset, over a dark "world".
    const float w = ImGui::GetContentRegionAvail().x;
    const float h = m.previewW > 0 ? w * float(m.previewH) / float(m.previewW) : em() * 6.f;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilledMultiColor(p, ImVec2(p.x + w, p.y + h), col(rgb(0x2B3A52)), col(rgb(0x2B3A52)), col(rgb(0x1A2230)),
                                col(rgb(0x1A2230)));
    if (m.previewTexture != 0)
        dl->AddImage(ImTextureRef(ImTextureID(m.previewTexture)), p, ImVec2(p.x + w, p.y + h), ImVec2(0, 0), ImVec2(1, 1),
                     IM_COL32(255, 255, 255, int(255 * v.opacity)));
    ImGui::Dummy(ImVec2(w, h));
    note("Preview. It updates as you change things here.");
    gap(0.4f);

    sliderF("Text size", &st.textPx, 24.f, 64.f, "%.0f");
    sliderI("Lines", &st.maxLines, 1, 8, "%d");
    sliderF("Panel", &st.panelOpacity, 0.f, 1.f, st.panelOpacity <= 0.01f ? "none (floating text)" : "%.2f");
    sliderF("Overall opacity", &v.opacity, 0.2f, 1.f, "%.2f");
    toggleRow("Glow", &st.glow);
    gap(0.2f);
    colorRow("Text", &st.textColor);
    colorRow("Accent (edge, glow)", &st.accentColor);
    colorRow("My lines", &st.meColor);
    if (button("Default look")) {
        const PanelStyle d;
        st = d;
        v.opacity = VrSettings().opacity;
    }
}

void vrPage(UiModel& m, UiActions& act) {
    const float gapW = em() * 1.6f;
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float leftW = std::floor((avail.x - gapW) * 0.42f);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    beginPanel("vrplace", ImVec2(leftW, avail.y), "Placement");
    vrPlacementPanel(m, act);
    gap(0.4f);
    fieldLabel("Push to talk");
    ImGui::PushID("vrptt");
    vrPttButton(m, act);
    ImGui::PopID();
    if (m.cfg.vr.pttButton && m.cfg.activation != kPushToTalk)
        note("Used when \"Start talking by\" is set to Push to talk, under My voice > Microphone.");
    extrasFor(m, {"Caption options", "Captions while they talk"});
    ImGui::EndChild();
    ImGui::SetCursorScreenPos(ImVec2(origin.x + leftW + gapW, origin.y));
    beginPanel("vrlook", ImVec2(avail.x - leftW - gapW, avail.y), "Look");
    vrLookPanel(m);
    ImGui::EndChild();
}

// ---------------------------------------------------------------- What's new

// A window over everything: the changes since `since` (after an update), or every version.
void changesWindow(UiModel& m) {
    static bool all = false;
    static std::string since;
    if (m.showChanges && (m.cfg.usageNotice < kUsageNotice || m.showUsageNotice)) return;  // the notice first, then this
    if (m.showChanges) {
        all = m.showChanges == 2;
        since = m.changesSince;
        m.showChanges = 0;
        ImGui::OpenPopup("##changes");
    }
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y * 0.5f),
                            ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(vp->WorkSize.x * 0.8f, em() * 38.f), std::min(vp->WorkSize.y * 0.8f, em() * 32.f)),
                             ImGuiCond_Appearing);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(em() * 1.4f, em() * 1.1f));
    if (!ImGui::BeginPopupModal("##changes", nullptr, ImGuiWindowFlags_NoTitleBar)) {
        ImGui::PopStyleVar();
        return;
    }
    ImGui::PopStyleVar();
    char title[200];
    std::snprintf(title, sizeof(title), all ? "%s" : TF("What's new in CIMA Box %s"), all ? T("Version history") : CIMA_VERSION);
    heading(title, 1.3f);
    gap(0.3f);
    const float closeH = ImGui::GetFrameHeight() + em() * 0.6f;
    ImGui::BeginChild("list", ImVec2(0, ImGui::GetContentRegionAvail().y - closeH), 0);
    bool any = false;
    for (const ChangeEntry& e : changelog()) {
        if (!all && compareVersions(e.version, since) <= 0) continue;
        if (!all && compareVersions(e.version, CIMA_VERSION) > 0) continue;
        any = true;
        ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 1.05f);
        ImGui::TextUnformatted(e.version.c_str());
        ImGui::PopFont();
        if (!e.date.empty()) {
            ImGui::SameLine();
            ImGui::TextColored(kMuted, "%s", e.date.c_str());
        }
        for (const std::string& item : e.items) {
            const float x = ImGui::GetCursorPosX();
            ImGui::TextColored(kSignal, "%s", "\xE2\x80\xA2");  // a bullet
            ImGui::SameLine(x + em() * 1.0f);
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(item.c_str());
            ImGui::PopTextWrapPos();
        }
        gap(0.6f);
    }
    if (!any) note("No notes for this version.");
    ImGui::EndChild();
    gap(0.2f);
    if (button("Close", true) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

// ---------------------------------------------------------------- Settings (the gear)

// Two buttons side by side, or one above the other when their names don't fit (long languages).
void buttonPair(const char* left, const char* right, bool& leftClicked, bool& rightClicked) {
    const float sp = ImGui::GetStyle().ItemSpacing.x, half = (ImGui::GetContentRegionAvail().x - sp) * 0.5f;
    const float need = std::max(ImGui::CalcTextSize(T(left)).x, ImGui::CalcTextSize(T(right)).x) + ImGui::GetStyle().FramePadding.x * 2 + em() * 0.4f;
    const bool side = need <= half;
    if (button(left, false, side ? half : -FLT_MIN)) leftClicked = true;
    if (side) ImGui::SameLine();
    if (button(right, false, side ? half : -FLT_MIN)) rightClicked = true;
}

void apiKeyField(const char* label, const char* id, std::string& key, bool show, const char* where) {
    fieldLabel(label);
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint(id, T("Not added yet"), &key, show ? 0 : ImGuiInputTextFlags_Password);
    note(where);
}

void settingsPage(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    enum { kSetGeneral = 0, kSetLook, kSetAccounts, kSetHotkeys, kSetUpdates };
    static const char* const kTabs[] = {"General", "Look", "Accounts", "Hotkeys", "Updates and help"};
    static int tab = kSetGeneral;
    if (m.scrollToSpend) tab = kSetAccounts;  // came from "Change limit"
    pageTabs("##settingstab", kPageSettings, kTabs, 5, tab, std::min(ImGui::GetContentRegionAvail().x, em() * 44.f));

    const float gapW = em() * 1.6f;
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float colW = std::floor(std::min(avail.x - gapW, em() * 84.f) * 0.5f);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const auto second = [&] { ImGui::SetCursorScreenPos(ImVec2(origin.x + colW + gapW, origin.y)); };

    if (tab == kSetGeneral) {
    beginPanel("setapp", ImVec2(colW, avail.y), "App language");
    note("The language of these menus. Translations, captions and voices have their own language settings.");
    gap(0.2f);
    ImGui::BeginChild("langs", ImVec2(0, std::min(ImGui::GetContentRegionAvail().y * 0.5f, em() * 15.f)), ImGuiChildFlags_Borders);
    for (const UiLanguage& l : uiLanguages()) {
        ImGui::PushID(l.code.c_str());
        if (ImGui::Selectable(l.name.c_str(), c.uiLanguage == l.code)) {
            c.uiLanguage = l.code;
            setUiLanguage(l.code);
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
    note("Missing yours? A translation file in the \"lang\" folder next to CIMABox.exe adds it (see the Read Me).");

    subheading("View");
    {   // Simple view (the default) or everything: one choice for the whole app.
        static const char* const kViews[] = {"Simple", "Everything"};
        int v = c.showAll ? 1 : 0;
        if (segmented("##viewmode", kViews, 2, &v)) c.showAll = v == 1;
        note(c.showAll ? "Every option on every page." : "The options most people use. The rest are behind \"More\" rows and \"+\" cards.");
    }
    ImGui::EndChild();
    second();
    beginPanel("setyou", ImVec2(colW, avail.y), "You");
    fieldLabel("I am");
    static const char* const kMe[] = {"Not set", "A man", "A woman", "Nonbinary"};
    segmented("##mygender2", kMe, 4, &c.myGender);
    fieldLabel("Talking to");
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##talkingto2", T(kTalkingLabels[c.talkingTo]))) {
        for (int i = 0; i < kTalkCount; ++i)
            if (ImGui::Selectable(T(kTalkingLabels[i]), c.talkingTo == i)) c.talkingTo = i;
        ImGui::EndCombo();
    }
    note("Used by Claude, Gemini and OpenAI when translating, for languages whose words change with gender.");
    subheading("Save settings in");
    static const char* const kPlaces[] = {"Settings folder", "Documents", "With the program"};
    int place = m.settingsPlace;
    if (segmented("##settingsplace", kPlaces, 3, &place)) act.setSettingsPlace = place;
    note(m.settingsPlace == kPlaceDocuments ? "A \"CIMA Box Config\" folder in Documents: easy to find and back up."
         : m.settingsPlace == kPlaceProgram ? "Next to CIMABox.exe, so everything stays in one folder (Desktop, a USB stick...)."
                                            : "Your own settings folder, out of the way. Updates and moving the program never touch it.");
    note(m.settingsPath);
    if (!m.settingsError.empty()) note(T(m.settingsError), kDanger);
    buttonPair("Open settings folder", "Open log file", act.openSettingsFolder, act.openLog);
    unloadAndCloseButton(act, -FLT_MIN);
    note("For when a local model is stuck or won't let go of the graphics card: ends every model and engine CIMA Box runs on this PC, saves your settings, and closes. Everything loads afresh the next time you start it.");
    note("Settings save by themselves. The file holds your API keys: don't share it. The log file has no keys "
         "in it: send it to whoever helps you when something goes wrong.");
    ImGui::EndChild();
    } else if (tab == kSetLook) {
    beginPanel("setlook", ImVec2(colW, avail.y), "Look");
    LookSettings& look = c.look;
    float pct = look.textScale * 100.f;
    if (sliderF("Text size", &pct, 85.f, 130.f, "%.0f%%")) look.textScale = std::round(pct / 5.f) * 0.05f;
    fieldLabel("Colors");
    static const char* const kPresetNames[] = {"Default", "Midnight", "Forest", "Rose"};
    int preset = look.preset;
    if (segmented("##lookpreset", kPresetNames, 4, &preset)) lookPreset(look, preset);
    static const char* const kMorePresetNames[] = {"Ocean", "Sunset", "Grape", "Mono"};
    int more = look.preset - 4;
    if (segmented("##lookpreset2", kMorePresetNames, 4, &more)) lookPreset(look, more + 4);
    gap(0.2f);
    bool changed = false;
    // Two to a row where the names fit, one under the other where they don't.
    const float halfW = ImGui::GetContentRegionAvail().x * 0.5f;
    float longest = 0.f;
    for (const char* name : {"Accent", "Text", "Background", "Panels"}) longest = std::max(longest, ImGui::CalcTextSize(T(name)).x);
    const bool pairs = longest + ImGui::GetFrameHeight() + em() * 1.5f < halfW;
    changed |= colorRow("Accent", &look.accent);
    if (pairs) ImGui::SameLine(halfW);
    changed |= colorRow("Text", &look.text);
    changed |= colorRow("Background", &look.background);
    if (pairs) ImGui::SameLine(halfW);
    changed |= colorRow("Panels", &look.panel);
    if (changed) look.preset = -1;  // picked by hand: no preset is selected
    fieldLabel("Background picture");
    if (look.picture.empty()) {
        if (button("Choose a picture")) act.pickPicture = true;
        note("A JPEG, PNG or GIF. It's copied into CIMA Box's settings folder, so you can move or delete the original.");
        note("Animated GIFs work too, up to 24 MB.");
    } else {
        buttonPair("Choose another", "Remove", act.pickPicture, act.clearPicture);
        float show = look.pictureShow * 100.f;
        if (sliderF("Picture strength", &show, 10.f, 80.f, "%.0f%%")) look.pictureShow = show / 100.f;
        float see = (look.panelSee >= 0.f ? look.panelSee : std::min(0.45f, look.pictureShow * 0.6f)) * 100.f;
        if (sliderF("Panels see-through", &see, 0.f, 60.f, "%.0f%%")) look.panelSee = see / 100.f;
        if (m.pictureAnimated) {
            toggleRow("Play the animation", &look.pictureAnimate);
            note("Off shows the first frame. A long or large GIF is made smaller so it stays light on the graphics card.");
        }
    }
    {   // Pictures kept in a folder of their own: put some there, then pick one from the list.
        const std::string current = look.picture.rfind("backgrounds/", 0) == 0 ? look.picture.substr(12) : std::string();
        fieldLabel("From my pictures folder");
        const float openW = ImGui::CalcTextSize(T("Open the folder")).x + ImGui::GetStyle().FramePadding.x * 2.f + em();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - openW - ImGui::GetStyle().ItemSpacing.x);
        if (ImGui::BeginCombo("##pictures", current.empty() ? T(m.pictures.empty() ? "No pictures in it yet" : "Pick a picture") : current.c_str(), ImGuiComboFlags_HeightLarge)) {
            for (const std::string& name : m.pictures)
                if (ImGui::Selectable(name.c_str(), name == current) && name != current) act.usePicture = name;
            if (m.pictures.empty()) ImGui::TextColored(kMuted, "%s", T("No pictures in it yet"));
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (button("Open the folder", false, openW)) act.openPictures = true;
        note("Put JPEG, PNG or GIF pictures in the folder and they show up in this list.");
    }
    if (!m.pictureMsg.empty()) note(m.pictureMsg, kDanger);
    float corners = look.roundness * 100.f;
    if (sliderF("Rounded corners", &corners, 0.f, 200.f, "%.0f%%")) look.roundness = std::round(corners / 10.f) * 0.1f;
    if (button("Back to the original look")) {
        look = LookSettings();  // the original look has no picture either
        act.clearPicture = true;
    }

    ImGui::EndChild();
    } else if (tab == kSetAccounts) {
    beginPanel("setkeys", ImVec2(colW, avail.y), "Accounts");
    apiKeyField("ElevenLabs API key", "##apikey", c.apiKey, m.showKey,
                c.runMode == kModeLocal ? "Not needed while Local Voice is on. ElevenLabs mode needs it for every voice and caption."
                : c.runMode == kModeFish ? "Not used while Fish Audio is on. ElevenLabs mode needs it for every voice and caption."
                                        : "Required: every voice and caption comes from ElevenLabs.");
    guideLink(m, kGuideEleven);
    apiKeyField("Fish Audio API key", "##fishkey", c.fishKey, m.showKey,
                c.runMode == kModeFish ? "Required: every voice and caption comes from Fish Audio. Make one at fish.audio, under API keys."
                                       : "Only for the Fish Audio mode (the switch at the top left). Make one at fish.audio, under API keys.");
    ImGui::BeginDisabled(m.loading || c.runMode == kModeLocal || (c.runMode == kModeFish ? c.fishKey : c.apiKey).empty());
    if (button(m.loading ? "Loading voices" : "Load voices and models", true)) act.loadCatalog = true;
    ImGui::EndDisabled();
    if (!m.catalogMsg.empty()) note(T(m.catalogMsg));
    keyBox(m, act, kGuideDeepL, c.deeplKey, "##deeplkey");
    note("Recommended: fast translations, and the backup when the AI is slow or busy.");
    guideLink(m, kGuideDeepL);
    keyBox(m, act, kGuideClaude, c.claudeKey, "##claudekey");
    note("Recommended (or Gemini or OpenAI): natural translations with dialects and slang.");
    guideLink(m, kGuideClaude);
    keyBox(m, act, kGuideGemini, c.geminiKey, "##geminikey");
    note("Recommended (or Claude): the same, free to start.");
    guideLink(m, kGuideGemini);
    keyBox(m, act, kGuideOpenAI, c.openaiKey, "##openaikey");
    note("Another choice for the same: natural translations with dialects and slang.");
    guideLink(m, kGuideOpenAI);
    apiKeyField("Microsoft Translator key (optional)", "##mskey", c.msKey, m.showKey,
                "A free backup: 2 million characters a month and 100+ languages. Needs a Microsoft Azure account.");
    if (!c.msKey.empty()) {
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputTextWithHint("##msregion", T("Region, only if Azure shows one (like westus)"), &c.msRegion);
        ImGui::BeginDisabled(m.msCheck == kChecking);
        if (button(m.msCheck == kChecking ? "Checking" : "Check key")) act.checkMsKey = true;
        ImGui::EndDisabled();
        if (m.msCheck == kCheckGood) note(T(m.msCheckMsg), kVoices[2]);
        else if (m.msCheck == kCheckBad) note(T(m.msCheckMsg), kDanger);
    }
    keyBox(m, act, kGuideNiu, c.niuKey, "##niukey");
    note("Optional: a free backup for where DeepL can't be reached, such as mainland China. A free allowance every day.");
    guideLink(m, kGuideNiu);
    gap(0.2f);
    toggleRow("Show keys", &m.showKey);
    if (section("##otherai", "More AI services", "GLM, DeepSeek, Qwen, SiliconFlow and Kimi: for where the three above can't be reached, such as mainland China")) {
        note("Add a key for the one you use, then pick it as the \"Translation service\" on My voice or Listen.");
        for (const OtherAiPreset& p : kOtherAiPresets) {
            char label[120];
            std::snprintf(label, sizeof(label), TF("%s API key"), p.name);
            ImGui::PushID(p.name);
            apiKeyField(label, "##otherkey", c.otherKeys[p.name], m.showKey, p.what);
            otherAiWhere(p);
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    second();
    beginPanel("setspend", ImVec2(colW, avail.y), "Spending limit");
    m.scrollToSpend = false;
    note("A warning, or a stop, when a session costs too much.");
    {
        gap(0.3f);
        fieldLabel("Switch Listen off when I'm away");
        static const char* const kStill[] = {"Off", "30 min", "1 hour", "2 hours", "4 hours"};
        static const int kStillMin[] = {0, 30, 60, 120, 240};
        int pick = 0;
        for (int i = 0; i < 5; ++i)
            if (c.stillMinutes >= kStillMin[i]) pick = i;
        if (segmented("##still", kStill, 5, &pick, ImGui::GetContentRegionAvail().x)) c.stillMinutes = kStillMin[pick];
        note("With Listen on and no key, mouse, headset movement or talking from you for this long, a warning shows in the captions, and a minute "
             "later Listen switches off. Watching a film with captions? Pick a longer time, or Off.");
        gap(0.3f);
    }
    toggleRow("Warn me about spending", &c.spendWarn);
    if (c.spendWarn) {
        fieldLabel("ElevenLabs credits per session");
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputInt("##spendcredits", &c.spendCredits, 1000, 10000);
        c.spendCredits = std::max(500, c.spendCredits);
        fieldLabel("AI translation per session (US$)");
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputFloat("##spenddollars", &c.spendDollars, 0.25f, 1.f, "%.2f");
        c.spendDollars = std::max(0.05f, c.spendDollars);
        fieldLabel("Fish Audio per session (US$)");
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputFloat("##spendfish", &c.spendFish, 0.25f, 1.f, "%.2f");
        c.spendFish = std::max(0.05f, c.spendFish);
        fieldLabel("DeepL letters per session");
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputInt("##spenddeepl", &c.spendDeepl, 10000, 100000);
        c.spendDeepl = std::max(1000, c.spendDeepl);
        fieldLabel("Listen: minutes of sound sent per session (0 = no limit)");
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputInt("##spendlisten", &c.listenCapMinutes, 10, 60);
        c.listenCapMinutes = std::max(0, c.listenCapMinutes);
        fieldLabel("Microsoft letters per session");
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputInt("##spendmicrosoft", &c.spendMicrosoft, 10000, 100000);
        c.spendMicrosoft = std::max(1000, c.spendMicrosoft);
        note("Fish Audio, DeepL and Microsoft are counted by CIMA Box as they are used, at list prices. Local Voice and models on this PC are free.");
        toggleRow("Stop talking and listening at the limit", &c.spendStop);
        note(c.spendStop ? "When a limit is reached, My voice and Listen switch off until you press OK."
                         : "When a limit is reached, a notice appears at the top. Nothing stops.");
        char b[220];
        if (m.sessionCredits >= 0)
        {
            std::string d = std::to_string(m.sessionCredits), n;  // 20410 -> 20,410
            for (size_t i = 0; i < d.size(); ++i) n += (i > 0 && (d.size() - i) % 3 == 0 ? "," : "") + std::string(1, d[i]);
            std::snprintf(b, sizeof(b), TF("This session so far: %s credits and $%.2f."), n.c_str(), m.sessionDollars);
        }
        else
            std::snprintf(b, sizeof(b), TF("This session so far: $%.2f. (ElevenLabs credits can't be counted: the key can't read usage.)"),
                          m.sessionDollars);
        note(b);
        if (m.sessionFish > 0 || m.sessionDeepl > 0 || m.sessionMicrosoft > 0) {
            std::snprintf(b, sizeof(b), TF("Also: about $%.2f on Fish Audio, %lld letters to DeepL, %lld to Microsoft."), m.sessionFish, m.sessionDeepl, m.sessionMicrosoft);
            note(b);
        }
    }
    ImGui::EndChild();
    } else if (tab == kSetHotkeys) {
    beginPanel("setkeys2", ImVec2(colW, avail.y), "Hotkeys");
    fieldLabel("Push to talk");
    keyBinder(m, 0, c.pttKey);
    note("Used when My voice > Microphone is set to push to talk.");
    fieldLabel("Next \"Talking to\"");
    keyBinder(m, 1, c.talkKey);
    note(kGlobalHotkey ? "Each press steps through Auto, Don't know, A guy, A girl and A group. Works while a game has focus."
                       : "Each press steps through Auto, Don't know, A guy, A girl and A group.");
    fieldLabel("Turn Listen on and off");
    keyBinder(m, 16, c.fx.listenKey);
    note(kGlobalHotkey ? "One press switches Listen on, the next switches it off. Works while a game has focus."
                       : "One press switches Listen on, the next switches it off.");
    fieldLabel("Turn my voice on and off");
    keyBinder(m, 17, c.fx.onKey);
    note("The same as the switch at the top right: off, nothing you say is changed, translated or sent.");
    fieldLabel("Next language");
    keyBinder(m, 18, c.fx.langKey);
    note("Each press makes them hear the next of the languages you used lately.");
    gap(0.3f);
    note("More keys sit with what they belong to, on Extra features: Stop speaking and Real voice (More hotkeys), the Cancel key "
         "(Cancel before it's spoken), and the keys for the caption window and screen translation.");
    ImGui::EndChild();
    } else {
    beginPanel("setupdates", ImVec2(colW, avail.y), "Updates");
    if (m.updatesConfigured) {  // beta access: a key from CIMA Box's maker, for test versions before everyone gets them
        fieldLabel("Beta access key");
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        ImGui::InputTextWithHint("##betakey", T("Only if you were given one"), &c.betaKey, ImGuiInputTextFlags_Password);
        if (!c.betaKey.empty()) note(m.betaNote.empty() ? "Checking the key..." : m.betaNote, m.betaNote.rfind("Beta access is on", 0) == 0 ? kText : kBusy);
        else note("With a key, updates and downloads come from the beta versions. Without one, nothing changes.");
    }
    if (!m.updatesConfigured) {
        note("This copy can't update itself. Download CIMA Box from its GitHub page to get automatic updates.");
    } else {
        const UpdateState& u = m.update;
        toggleRow("Check when CIMA Box starts", &c.checkUpdates);
        const bool working = u.stage == kUpdateChecking || u.stage == kUpdateDownloading || u.stage == kUpdateReady;
        if (u.stage == kUpdateAvailable) {
            char line[320];
            std::snprintf(line, sizeof(line), TF("CIMA Box %s is available."), u.latest.c_str());
            note(line, kSignal);
            if (!u.notes.empty()) {
                ImGui::BeginChild("notes", ImVec2(0, em() * 5.5f), ImGuiChildFlags_Borders);
                note(u.notes);
                ImGui::EndChild();
            }
            if (button("Update and restart", true)) act.installUpdate = true;
            note("Downloads the new version, checks its signature and restarts. Your settings and keys stay.");
        } else if (u.stage != kUpdateIdle) {
            note(std::string(T(u.message)) + (working ? dots() : std::string()), u.stage == kUpdateFailed ? kDanger : kMuted);
        }
        ImGui::BeginDisabled(working);
        if (u.stage != kUpdateAvailable && button("Check for updates")) act.checkUpdates = true;
        ImGui::EndDisabled();

        // Going back: in case a new version breaks something for you.
        gap(0.2f);
        if (!m.olderOpen) {
            ImGui::BeginDisabled(working);
            if (button("Go back to an earlier version")) {
                m.olderOpen = true;
                m.olderPick.clear();
                act.listOlder = true;
            }
            ImGui::EndDisabled();
        } else {
            fieldLabel("Go back to an earlier version");
            note("Only versions that can update themselves are listed, so you can always come back.");
            if (u.olderStage == kOlderLoading || u.olderStage == kOlderNone) {
                note(std::string(T("Looking for earlier versions")) + dots());
            } else if (u.olderStage == kOlderFailed) {
                note(T(u.olderMessage), kDanger);
                if (button("Try again")) act.listOlder = true;
            } else if (u.older.empty()) {
                note("No earlier versions to go back to.");
            } else if (!m.olderPick.empty()) {
                char line[200];
                std::snprintf(line, sizeof(line), TF("Go back to %s and restart? Your settings and keys stay."), m.olderPick.c_str());
                note(line, kSignal);
                ImGui::BeginDisabled(working);
                const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
                if (button("Go back", true, half)) act.installOlder = m.olderPick;
                ImGui::SameLine();
                if (button("Cancel", false, half)) m.olderPick.clear();
                ImGui::EndDisabled();
            } else {
                size_t shown = 0;
                for (const ReleaseInfo& r : u.older) {
                    if (++shown > 6) break;  // the six most recent are plenty
                    ImGui::PushID(r.version.c_str());
                    std::string summary = r.notes;
                    // The first real line of its notes, without the markdown dash.
                    {
                        size_t a = 0;
                        while (a < summary.size()) {
                            size_t b = summary.find('\n', a);
                            if (b == std::string::npos) b = summary.size();
                            std::string ln = summary.substr(a, b - a);
                            while (!ln.empty() && (ln[0] == '-' || ln[0] == '*' || ln[0] == '#' || ln[0] == ' ')) ln.erase(ln.begin());
                            while (!ln.empty() && (ln.back() == '\r' || ln.back() == ' ')) ln.pop_back();
                            const bool heading = ln == r.version || ln == "v" + r.version || ln == "CIMA Box " + r.version;
                            if (!ln.empty() && !heading) { summary = ln; break; }
                            a = b + 1;
                        }
                        if (a >= summary.size()) summary.clear();
                        if (summary.size() > 90) summary = summary.substr(0, 87) + "...";
                    }
                    const float bw = ImGui::CalcTextSize(T("Go back")).x + ImGui::GetStyle().FramePadding.x * 2.f;
                    const float rowRight = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextUnformatted(("CIMA Box " + r.version).c_str());
                    ImGui::SameLine(rowRight - bw);
                    ImGui::BeginDisabled(working);
                    if (button("Go back", false, bw)) m.olderPick = r.version;
                    ImGui::EndDisabled();
                    if (!r.date.empty()) ImGui::TextColored(kMuted, "%s", r.date.c_str());
                    if (!summary.empty()) {
                        ImGui::PushTextWrapPos(0.f);
                        ImGui::TextColored(kMuted, "%s", summary.c_str());
                        ImGui::PopTextWrapPos();
                    }
                    gap(0.15f);
                    ImGui::Separator();
                    gap(0.15f);
                    ImGui::PopID();
                }
            }
            if (m.olderPick.empty() && button("Hide")) m.olderOpen = false;
        }
    }
    subheading("Service status");
    note("Checked every few minutes. If something breaks while a service shows problems, it's on their side.");
    gap(0.15f);
    serviceRows(m, act);
    subheading("Connection");
    connectionRows(m, act);
    ImGui::EndChild();
    second();
    beginPanel("setabout", ImVec2(colW, avail.y), "About");
    {
    char b[320];
    std::snprintf(b, sizeof(b), TF("CIMA Box %s"), CIMA_VERSION);
    ImGui::TextUnformatted(b);
    {
        bool a = false, b = false;
        buttonPair("Version history", "Run setup again", a, b);
        if (a) m.showChanges = 2;
        if (b) m.setupStep = 0;
    }
    if (button("About costs and your keys")) m.showUsageNotice = true;
    gap(0.2f);
    if (button("Join our Discord", true)) act.openUrl = kDiscordUrl;
    note("Questions, tips and news about updates, with other people who use CIMA Box. Opens in your browser.");
    gap(0.2f);
    if (button("Report a problem")) act.reportProblem = true;
    note(m.reportPath.empty() ? "Opens a new report on CIMA Box's GitHub page with the basics filled in, and puts a file on your Desktop to drag into it. No keys, nothing anyone said. Needs a free GitHub account; reports there are public."
                              : "Say what happened on the page that opened, drag \"CIMA Box problem report.txt\" from your Desktop into it, and press Submit.");
    }
    ImGui::EndChild();
    }
}

// ---------------------------------------------------------------- Text: type instead of talking

void textVoicePanel(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    static const char* const kModes[] = {"As typed", "Translate"};
    int mode = c.textTranslate ? 1 : 0;
    if (segmented("##textmode", kModes, 2, &mode)) c.textTranslate = mode == 1;
    note(c.textTranslate ? "Translates what you type, then the voice reads it." : "The voice reads what you type.");
    const bool local = c.runMode == kModeLocal;
    if (local && !c.textTranslate) note("Local Voice has to know the language: set \"I speak\" on My voice to the language you type in.", kBusy);

    fieldLabel("Voice");
    voiceCombo(m);
    if (!local && m.voices.empty()) {
        if ((c.runMode == kModeFish ? c.fishKey : c.apiKey).empty()) {
            note(c.runMode == kModeFish ? "Add your Fish Audio API key in Settings (bottom left) to see your voices."
                                        : "Add your ElevenLabs API key in Settings (bottom left) to see your voices.");
        } else {
            ImGui::BeginDisabled(m.loading);
            if (button(m.loading ? "Loading voices" : "Load voices and models", true)) act.loadCatalog = true;
            ImGui::EndDisabled();
        }
    }
    if (!local) {
        fieldLabel("Model");
        modelCombo(m.models, false, c.ttsModel);
    }
    if (c.textTranslate) {
        fieldLabel("I type in");
        languageCombo("##typedin", c.spokenLang, true);
        fieldLabel("Translate to");
        languageCombo("##texttarget", c.targetLang, false, c.ttsModel);
        dialectPicker(c);
        translationService(c, false);
        if (isAiService(c.translateService)) {
            subheading("Gender");
            genderPicker(m);
        }
    }
    gap(0.3f);
    toggleRow("Say it out loud", &c.textSpeak);
    note(c.textSpeak ? "Plays through the output picked on My voice, so others hear it in the game or call."
                     : "Off: only shows in the conversation and the chatbox.");
    toggleRow("Show in VRChat chatbox", &c.chatbox);
    note("These settings are shared with My voice.");
}

// One line of the conversation. Yours get an amber bar, other people's the color of their voice.
void chatLine(UiModel& m, UiActions& act, const ChatLine& l, float fontSize, bool showOriginal) {
    // The same rule as the captions on the Listen page: with voices followed across captions, a line
    // gets a number only when the voice was recognized. The speech service's own numbers start again
    // with every caption, so showing those here would call two different people "Voice 1".
    const bool people = m.cfg.fx.voiceIds;
    const bool person = !l.me && l.voiceId >= 0 && people;
    const bool unnamed = people ? !person : l.speaker < 0;
    const ImVec4 color = l.me ? kSignal : person ? kPeople[l.voiceId % 12] : unnamed ? kLine : kVoices[l.speaker % 4];
    const bool contrast = m.cfg.fx.highContrast && !l.me;
    if (contrast) fontSize *= 1.2f;
    const float indent = em() * 0.9f;
    const ImVec2 start = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (contrast) dl->ChannelsSplit(2), dl->ChannelsSetCurrent(1);
    ImGui::Indent(indent);
    ImGui::BeginGroup();
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.85f);
    if (l.me) ImGui::TextColored(kSignal, "%s", T(l.typed ? "You (typed)" : "You"));
    else if (l.screen) ImGui::TextColored(kMuted, "%s", T("On screen"));
    else if (!unnamed) ImGui::TextColored(color, TF("Voice %d"), (person ? l.voiceId : l.speaker) + 1);
    else ImGui::TextColored(kMuted, "%s", l.language.empty() ? T("Them") : l.language.c_str());
    ImGui::PopFont();
    ImGui::PushFont(contrast ? gSemibold : nullptr, fontSize);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::PushStyleColor(ImGuiCol_Text, contrast ? ImVec4(1, 1, 1, 1) : kText);
    ImGui::TextUnformatted(l.text.c_str());
    ImGui::PopStyleColor();
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    if (showOriginal && !l.original.empty()) {
        ImGui::PushFont(nullptr, std::max(ImGui::GetStyle().FontSizeBase * 0.9f, fontSize * 0.72f));
        ImGui::PushStyleColor(ImGuiCol_Text, contrast ? ImVec4(0.85f, 0.85f, 0.85f, 1) : kMuted);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(l.original.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        ImGui::PopFont();
    }
    if (m.cfg.fx.learning && !l.roman.empty()) {  // how to read it
        ImGui::PushStyleColor(ImGuiCol_Text, kBusy);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(l.roman.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    }
    ImGui::EndGroup();
    if (contrast) {
        dl->ChannelsSetCurrent(0);
        contrastBox(dl, ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        dl->ChannelsMerge();
    }
    muteMenu(m, person ? l.voiceId : -1);
    if (m.cfg.fx.learning) {  // learning mode: read it, hear it again, keep it
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.85f);
        const std::string foreign = l.me ? l.text : (l.original.empty() ? l.text : l.original);
        // Only scripts that aren't Latin letters need a reading (Greek, Cyrillic and up).
        bool nonLatin = false;
        for (unsigned char ch : foreign) nonLatin = nonLatin || ch >= 0xCE;
        if (nonLatin && l.roman.empty() && ImGui::SmallButton(T("How to read it"))) act.romanize = l.key;
        if (nonLatin && l.roman.empty()) ImGui::SameLine();
        if (ImGui::SmallButton(T("Replay"))) {  // the words in their own language
            act.replayText = foreign;
            act.replayLang = l.me ? m.cfg.targetLang : !l.original.empty() ? l.code : m.cfg.listen.toLang;
        }
        ImGui::SameLine();
        const std::string saved = foreign + (l.text != foreign ? "  =  " + l.text : std::string()) + (l.roman.empty() ? std::string() : "  (" + l.roman + ")");
        const bool have = std::find(m.cfg.fx.savedLines.begin(), m.cfg.fx.savedLines.end(), saved) != m.cfg.fx.savedLines.end();
        ImGui::BeginDisabled(have);
        if (ImGui::SmallButton(T(have ? "Saved" : "Save"))) m.cfg.fx.savedLines.push_back(saved);
        ImGui::EndDisabled();
        ImGui::PopFont();
    }
    ImGui::Unindent(indent);
    const float bar = std::max(2.f, std::floor(em() * 0.2f));
    dl->AddRectFilled(ImVec2(start.x, start.y + 2), ImVec2(start.x + bar, ImGui::GetItemRectMax().y - 2), col(color), bar * 0.5f);
}

// "About to say" with a Cancel button, while the voice waits (Features > Cancel before it's spoken).
void pendingBar(UiModel& m, UiActions& act) {
    const float cancelW = em() * 6.f;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x, h = ImGui::GetFrameHeight();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), col(ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.12f)), ImGui::GetStyle().FrameRounding);
    // how long is left, as a thin bar along the bottom
    const float total = std::max(0.5f, m.cfg.fx.previewMs / 1000.f);
    dl->AddRectFilled(ImVec2(p.x, p.y + h - 2), ImVec2(p.x + w * clamp01(m.pendingLeft / total), p.y + h), col(kSignal));
    char label[64];
    std::snprintf(label, sizeof(label), "%s ", T("About to say:"));
    ImGui::SetCursorScreenPos(ImVec2(p.x + em() * 0.5f, p.y + (h - em()) * 0.5f));
    ImGui::PushClipRect(p, ImVec2(p.x + w - cancelW - em() * 0.6f, p.y + h), true);
    ImGui::TextColored(kSignal, "%s", label);
    ImGui::SameLine(0, 0);
    ImGui::TextUnformatted(m.pendingSay.c_str());
    ImGui::PopClipRect();
    ImGui::SetCursorScreenPos(ImVec2(p.x + w - cancelW, p.y));
    if (button("Cancel##pending", true, cancelW)) act.cancelPending = true;
    gap(0.3f);
}

void conversationPanel(UiModel& m, UiActions& act, ImVec2 size) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(em() * 1.05f, em() * 0.9f));
    ImGui::BeginChild("conversation", size, ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar();
    ListenSettings& l = m.cfg.listen;

    const float listenW = em() * 9.f;
    cardTitle("Conversation");
    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.f, ImGui::GetContentRegionAvail().x - listenW));
    if (button(l.on ? "Stop listening" : "Start listening", !l.on, listenW)) l.on = !l.on;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", T("Other people's words come from Listen. Pick what to listen to on the Listen page."));
    listenStatus(m);
    gap(0.2f);

    const float rowH = ImGui::GetFrameHeight();
    const bool problem = !m.lastError.empty();
    const ServiceStatus* bad = problem ? troubleInUse(m) : nullptr;
    const float footH = rowH + ImGui::GetStyle().ItemSpacing.y +
                        ImGui::GetTextLineHeightWithSpacing() * ((problem ? 1.f : 0.f) + (bad ? 1.f : 0.f)) +
                        (m.cfg.fx.quickPhrases.empty() ? 0.f : ImGui::GetFrameHeightWithSpacing()) +
                        (m.pendingSay.empty() ? 0.f : ImGui::GetFrameHeightWithSpacing() + em() * 0.3f);
    ImGui::BeginChild("chatfeed", ImVec2(0, std::max(em() * 4.f, ImGui::GetContentRegionAvail().y - footH)), 0,
                      ImGuiWindowFlags_NoBackground);
    const float fontSize = ImGui::GetStyle().FontSizeBase * l.textScale;
    if (m.chat.empty() && !m.listen.hearing) {
        gap(0.6f);
        note(l.on ? "Type below to talk. What other people say shows up here, translated."
                  : "Type below to talk. Turn on Listen to see what other people say here, translated.");
    }
    for (size_t i = 0; i < m.chat.size(); ++i) {
        ImGui::PushID(int(i));
        chatLine(m, act, m.chat[i], fontSize, l.showOriginal);
        gap(0.45f);
        ImGui::PopID();
    }
    bool pending = false;
    for (const Caption& c : m.captions) {
        pending = pending || c.pending;
        if (c.pending && c.live)  // words while they're still talking
            for (const CaptionLine& cl : c.lines) {
                ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextUnformatted(cl.text.c_str());
                ImGui::PopTextWrapPos();
                ImGui::PopStyleColor();
            }
    }
    if (l.on && m.listen.hearing) ImGui::TextColored(kSignal, TF("Hearing speech%s"), dots().c_str());
    else if (l.on && pending) ImGui::TextColored(kBusy, TF("Translating%s"), dots().c_str());
    if (m.busy || m.queued > 0) ImGui::TextColored(kMuted, TF("Sending%s"), dots().c_str());
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.f) ImGui::SetScrollHereY(1.0f);  // follow, unless scrolled up
    ImGui::EndChild();

    if (problem) statusLine("Problem", T(m.lastError), kDanger);
    if (bad) {
        char b[400];
        std::snprintf(b, sizeof(b), TF("%s's status page reports: %s"), bad->name.c_str(), bad->detail.c_str());
        statusLine("Not the app", b, healthColor(bad->health));
    }
    if (!m.pendingSay.empty()) pendingBar(m, act);
    if (!m.cfg.fx.quickPhrases.empty()) {  // quick phrases: one click to say
        const float maxX = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
        for (size_t i = 0; i < m.cfg.fx.quickPhrases.size(); ++i) {
            const std::string& q = m.cfg.fx.quickPhrases[i];
            const float w = ImGui::CalcTextSize(q.c_str()).x + ImGui::GetStyle().FramePadding.x * 2;
            if (i > 0) {
                if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + w < maxX) ImGui::SameLine();
                else break;  // one row only
            }
            ImGui::PushID(int(i));
            if (ImGui::SmallButton(q.c_str())) act.sendText = q;
            ImGui::PopID();
        }
    }
    const float sendW = em() * 5.f;
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - sendW - ImGui::GetStyle().ItemSpacing.x);
    const bool enter = ImGui::InputTextWithHint("##type", T("Type a message, then press Enter"), &m.textDraft,
                                                ImGuiInputTextFlags_EnterReturnsTrue);
    if (enter) ImGui::SetKeyboardFocusHere(-1);  // keep typing
    ImGui::SameLine();
    const bool clicked = button("Send", true, sendW);
    if ((enter || clicked) && m.textDraft.find_first_not_of(" \t\r\n") != std::string::npos) {
        act.sendText = m.textDraft;
        m.textDraft.clear();
    }
    ImGui::EndChild();
}

void textPage(UiModel& m, UiActions& act) {
    const float gapW = em() * 1.6f;
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float colW = std::floor((avail.x - gapW * 2) / 3.f);
    const ImVec2 origin = ImGui::GetCursorScreenPos();

    beginPanel("textvoice", ImVec2(colW, avail.y), "Voice");
    textVoicePanel(m, act);
    extrasFor(m, {"Quick phrases", "Learning mode", "My word list", "Keep a history"});
    ImGui::EndChild();

    ImGui::SetCursorScreenPos(ImVec2(origin.x + colW + gapW, origin.y));
    conversationPanel(m, act, ImVec2(avail.x - colW - gapW, avail.y));

    chevron(ImGui::GetWindowDrawList(), ImVec2(origin.x + colW + gapW * 0.5f, origin.y + avail.y * 0.5f), em() * 0.42f,
            col(m.busy ? kSignal : kLine));
}

// ---------------------------------------------------------------- My voice: the three stages

// ---------------------------------------------------------------- setup walkthrough
// Language first (before a single other word), then one question per screen.

// (kStepKey is the voice service's own screen: the ElevenLabs key, the Fish Audio key, or Local Voice's downloads.)
enum SetupScreen { kStepLanguage = 0, kStepWelcome, kStepService, kStepKey, kStepDeepL, kStepAi, kStepUse, kStepVoice, kStepRoute, kStepRead, kStepDone, kStepCount };

void setupLocalModel(UiModel& m, UiActions& act);  // (with the Local Voice page, further down)
void voiceStudio(UiModel& m, UiActions& act);

bool setupShows(const UiModel& m, int step) {
    const bool speaks = (m.setupUse & (kUseVoice | kUseText)) != 0;
    if (step == kStepVoice || step == kStepRoute) return speaks;
    if (step == kStepRead) return (m.setupUse & kUseRead) != 0;
    return true;
}

int setupNext(const UiModel& m, int step, int dir) {
    for (int s = step + dir; s >= 0 && s < kStepCount; s += dir)
        if (setupShows(m, s)) return s;
    return step;
}

enum SetupIcon { kIconMic, kIconKeys, kIconBubbles, kIconHeadphones, kIconGame, kIconSliders, kIconSpark, kIconBolt };

// Small line drawings for the choice cards.
void setupIcon(ImDrawList* dl, int icon, ImVec2 c, float s, ImU32 color) {
    const float t = std::max(1.5f, s * 0.085f);
    switch (icon) {
    case kIconMic:
        dl->AddRect(ImVec2(c.x - s * 0.17f, c.y - s * 0.46f), ImVec2(c.x + s * 0.17f, c.y + s * 0.08f), color, s * 0.17f, 0, t);
        dl->PathArcTo(ImVec2(c.x, c.y - s * 0.06f), s * 0.3f, 0.f, 3.14159f, 16);
        dl->PathStroke(color, 0, t);
        dl->AddLine(ImVec2(c.x, c.y + s * 0.24f), ImVec2(c.x, c.y + s * 0.42f), color, t);
        dl->AddLine(ImVec2(c.x - s * 0.16f, c.y + s * 0.42f), ImVec2(c.x + s * 0.16f, c.y + s * 0.42f), color, t);
        break;
    case kIconKeys: {
        dl->AddRect(ImVec2(c.x - s * 0.46f, c.y - s * 0.28f), ImVec2(c.x + s * 0.46f, c.y + s * 0.28f), color, s * 0.08f, 0, t);
        for (int r = 0; r < 2; ++r)
            for (int k = 0; k < 5; ++k)
                dl->AddCircleFilled(ImVec2(c.x - s * 0.3f + k * s * 0.15f, c.y - s * 0.1f + r * s * 0.15f), t * 0.7f, color, 8);
        dl->AddLine(ImVec2(c.x - s * 0.2f, c.y + s * 0.16f), ImVec2(c.x + s * 0.2f, c.y + s * 0.16f), color, t);
        break;
    }
    case kIconBubbles:
        dl->AddRect(ImVec2(c.x - s * 0.46f, c.y - s * 0.4f), ImVec2(c.x + s * 0.18f, c.y - s * 0.02f), color, s * 0.1f, 0, t);
        dl->AddRect(ImVec2(c.x - s * 0.14f, c.y + s * 0.06f), ImVec2(c.x + s * 0.46f, c.y + s * 0.4f), color, s * 0.1f, 0, t);
        dl->AddLine(ImVec2(c.x - s * 0.33f, c.y - s * 0.21f), ImVec2(c.x + s * 0.05f, c.y - s * 0.21f), color, t);
        dl->AddLine(ImVec2(c.x - s * 0.01f, c.y + s * 0.23f), ImVec2(c.x + s * 0.33f, c.y + s * 0.23f), color, t);
        break;
    case kIconHeadphones:
        dl->PathArcTo(ImVec2(c.x, c.y + s * 0.05f), s * 0.38f, 3.14159f, 6.28318f, 20);
        dl->PathStroke(color, 0, t);
        dl->AddRectFilled(ImVec2(c.x - s * 0.44f, c.y + s * 0.02f), ImVec2(c.x - s * 0.24f, c.y + s * 0.4f), color, s * 0.06f);
        dl->AddRectFilled(ImVec2(c.x + s * 0.24f, c.y + s * 0.02f), ImVec2(c.x + s * 0.44f, c.y + s * 0.4f), color, s * 0.06f);
        break;
    case kIconGame:
        dl->AddRect(ImVec2(c.x - s * 0.46f, c.y - s * 0.24f), ImVec2(c.x + s * 0.46f, c.y + s * 0.26f), color, s * 0.24f, 0, t);
        dl->AddLine(ImVec2(c.x - s * 0.3f, c.y), ImVec2(c.x - s * 0.1f, c.y), color, t);
        dl->AddLine(ImVec2(c.x - s * 0.2f, c.y - s * 0.1f), ImVec2(c.x - s * 0.2f, c.y + s * 0.1f), color, t);
        dl->AddCircleFilled(ImVec2(c.x + s * 0.18f, c.y - s * 0.03f), t * 0.9f, color, 10);
        dl->AddCircleFilled(ImVec2(c.x + s * 0.29f, c.y + s * 0.07f), t * 0.9f, color, 10);
        break;
    case kIconSpark: {  // a four-pointed star
        const float o = s * 0.46f, i = s * 0.12f;
        const ImVec2 pts[8] = {{c.x, c.y - o}, {c.x + i, c.y - i}, {c.x + o, c.y}, {c.x + i, c.y + i},
                               {c.x, c.y + o}, {c.x - i, c.y + i}, {c.x - o, c.y}, {c.x - i, c.y - i}};
        dl->AddPolyline(pts, 8, color, ImDrawFlags_Closed, t);
        break;
    }
    case kIconBolt: {  // a lightning bolt
        const ImVec2 pts[6] = {{c.x + s * 0.08f, c.y - s * 0.46f}, {c.x - s * 0.26f, c.y + s * 0.06f},
                               {c.x - s * 0.01f, c.y + s * 0.06f}, {c.x - s * 0.08f, c.y + s * 0.46f},
                               {c.x + s * 0.26f, c.y - s * 0.06f}, {c.x + s * 0.01f, c.y - s * 0.06f}};
        dl->AddPolyline(pts, 6, color, ImDrawFlags_Closed, t);
        break;
    }
    default:  // sliders
        for (int i = 0; i < 3; ++i) {
            const float y = c.y - s * 0.3f + i * s * 0.3f, kx = c.x + (i == 1 ? s * 0.18f : -s * 0.14f);
            dl->AddLine(ImVec2(c.x - s * 0.44f, y), ImVec2(c.x + s * 0.44f, y), color, t);
            dl->AddCircleFilled(ImVec2(kx, y), s * 0.09f, color, 12);
        }
    }
}

// A big selectable card: icon, title, one line under it. Returns true when clicked.
bool setupCard(const char* id, int icon, const char* title, const char* desc, bool selected, bool multi) {
    const float w = ImGui::GetContentRegionAvail().x, pad = em() * 1.0f, iconBox = em() * 2.6f;
    const float textW = w - pad * 3 - iconBox - em() * 1.6f;
    ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 1.08f);
    const ImVec2 ts = ImGui::CalcTextSize(T(title), nullptr, false, textW);
    ImGui::PopFont();
    const ImVec2 ds = ImGui::CalcTextSize(T(desc), nullptr, false, textW);
    const float h = std::max(iconBox + pad * 1.2f, ts.y + ds.y + pad * 2.f + em() * 0.15f);
    const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + w, a.y + h);
    const bool clicked = ImGui::InvisibleButton(id, ImVec2(w, h));
    const bool hot = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float r = em() * 0.55f;
    dl->AddRectFilled(a, b, col(selected ? ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.10f) : hot ? kFieldHover : kPanel), r);
    dl->AddRect(a, b, col(selected ? kSignal : hot ? kFieldActive : kLine), r, 0, selected ? 2.f : 1.f);
    const ImVec2 ic(a.x + pad + iconBox * 0.5f, a.y + h * 0.5f);
    if (icon < kIconLogo || !providerLogo(dl, icon - kIconLogo, ic, iconBox * 0.92f)) {
        dl->AddCircleFilled(ic, iconBox * 0.5f, col(selected ? ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.18f) : kField), 32);
        setupIcon(dl, icon < kIconLogo ? icon : kIconSpark, ic, iconBox * 0.52f, col(selected ? kSignal : kText));
    }
    const float tx = a.x + pad * 2 + iconBox, ty = a.y + (h - ts.y - ds.y - em() * 0.15f) * 0.5f;
    ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 1.08f);
    dl->AddText(nullptr, 0.f, ImVec2(tx, ty), col(kText), T(title), nullptr, textW);
    ImGui::PopFont();
    dl->AddText(nullptr, 0.f, ImVec2(tx, ty + ts.y + em() * 0.15f), col(kMuted), T(desc), nullptr, textW);
    // The tick (multi) or dot (single) on the right.
    const ImVec2 mc(b.x - pad - em() * 0.55f, a.y + h * 0.5f);
    const float mr = em() * 0.55f;
    if (multi) {
        dl->AddRect(ImVec2(mc.x - mr, mc.y - mr), ImVec2(mc.x + mr, mc.y + mr), col(selected ? kSignal : kLine), em() * 0.2f, 0, 1.5f);
        if (selected) {
            dl->AddRectFilled(ImVec2(mc.x - mr, mc.y - mr), ImVec2(mc.x + mr, mc.y + mr), col(kSignal), em() * 0.2f);
            dl->AddLine(ImVec2(mc.x - mr * 0.5f, mc.y), ImVec2(mc.x - mr * 0.1f, mc.y + mr * 0.42f), col(kOnSignal), 2.f);
            dl->AddLine(ImVec2(mc.x - mr * 0.1f, mc.y + mr * 0.42f), ImVec2(mc.x + mr * 0.55f, mc.y - mr * 0.42f), col(kOnSignal), 2.f);
        }
    } else {
        dl->AddCircle(mc, mr, col(selected ? kSignal : kLine), 24, 1.5f);
        if (selected) dl->AddCircleFilled(mc, mr * 0.5f, col(kSignal), 24);
    }
    gap(0.45f);
    return clicked;
}

void setupTitle(const char* title, const char* sub) {
    ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 1.85f);
    ImGui::PushTextWrapPos(0.f);
    ImGui::TextUnformatted(T(title));
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    if (sub && *sub) {
        gap(0.2f);
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.08f);
        ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
        ImGui::PushTextWrapPos(0.f);
        ImGui::TextUnformatted(T(sub));
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        ImGui::PopFont();
    }
    gap(1.0f);
}

// A step in a short list: a small amber number, then the text. (These really are in order.)
void setupStepLine(int n, const char* text) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float r = em() * 0.62f;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddCircleFilled(ImVec2(p.x + r, p.y + ImGui::GetTextLineHeight() * 0.5f), r, col(ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.16f)), 20);
    char num[4];
    std::snprintf(num, sizeof(num), "%d", n);
    const ImVec2 ns = ImGui::CalcTextSize(num);
    dl->AddText(ImVec2(p.x + r - ns.x * 0.5f, p.y), col(kSignal), num);
    ImGui::SetCursorScreenPos(ImVec2(p.x + r * 2 + em() * 0.6f, p.y));
    ImGui::PushTextWrapPos(0.f);
    ImGui::TextUnformatted(T(text));
    ImGui::PopTextWrapPos();
    gap(0.25f);
}

// ---------------------------------------------------------------- key guides ("how do I get this?")

struct KeyGuideText {
    const char* name;
    const char* page;       // opens with "Open the page"
    const char* pageShown;  // the same, as shown
    const char* extraUrl;   // a second button (sign up, buy credits), or null
    const char* extraLabel;
    const char* steps[5];
    int pics[5];            // -1 = none
    int picAfter[5];        // each picture goes right after this step
};

const KeyGuideText kKeyGuides[kGuideCount] = {
    {"ElevenLabs", "https://elevenlabs.io/app/settings/api-keys", "elevenlabs.io/app/settings/api-keys", nullptr, nullptr,
     {"Sign in (or make a free account), then click Developers at the bottom of the left menu.",
      "Open the API Keys tab.",
      "Click Create Key.",
      "Turn Restrict Key off, so CIMA Box can use everything it needs.",
      "Click Create Key, then copy the key it shows. It's shown only once."},
     {kPicEleven1, kPicEleven2, kPicEleven3, -1, -1}, {2, 3, 5, 0, 0}},
    {"DeepL", "https://www.deepl.com/your-account/keys", "deepl.com/your-account/keys", "https://www.deepl.com/pro-api",
     "Sign up (free)",
     {"Sign up for the free DeepL API plan. Already have a DeepL account for the translator? Log out and make a new "
      "one for the API. It may ask for a card to check you're a real person; the free plan doesn't charge it.",
      "Open your account and the API Keys & Limits tab.",
      "Click Create key, if there's no key yet.",
      "Click the copy button next to the key.",
      nullptr},
     {kPicDeepL, -1, -1, -1, -1}, {4, 0, 0, 0, 0}},
    {"Google Gemini", "https://aistudio.google.com/apikey", "aistudio.google.com/apikey", nullptr, nullptr,
     {"Sign in with your Google account (you need to be 18 or older) and accept the terms.",
      "Click Create API key.",
      "Click the copy button next to your new key.",
      nullptr, nullptr},
     {kPicGemini, -1, -1, -1, -1}, {3, 0, 0, 0, 0}},
    {"Claude", "https://platform.claude.com/settings/keys", "platform.claude.com/settings/keys",
     "https://platform.claude.com/settings/billing", "Buy credits",
     {"Sign in (or make an account), then buy a few dollars of credits under Billing. Claude doesn't work without them.",
      "Click Keys in the left menu.",
      "Click Create key and give it a name.",
      "Copy the key it shows. It's shown only once.",
      nullptr},
     {kPicClaude, -1, -1, -1, -1}, {3, 0, 0, 0, 0}},
    {"OpenAI", "https://platform.openai.com/api-keys", "platform.openai.com/api-keys",
     "https://platform.openai.com/settings/organization/billing/overview", "Add credits",
     {"Sign in (or make an account). When it asks you to choose a plan, Free is fine to try. Click Continue.",
      "Name the key, for example CIMA Box, and click Generate API Key.",
      "Click Copy next to the key. It's shown only once.",
      "If Check key says there's no credit, click Add credits. The Build plan starts at $5, which lasts a long time.",
      "Need the key again, or a new one? Click API Keys in the left menu, then Create new secret key at the top right."},
     {kPicOpenAI1, kPicOpenAI2, kPicOpenAI3, kPicOpenAI4, kPicOpenAI5}, {1, 2, 3, 4, 5}},
    {"NiuTrans", "https://niutrans.com/", "niutrans.com", nullptr, nullptr,
     {"The site is in Chinese; your browser can translate it. Click 免费注册 (free sign-up) at the top right and make an account.",
      "Add your phone number to the account. The key isn't shown without one.",
      "Open 控制台 (the console), then 个人中心 (your account page).",
      "Under 翻译API, show the API key and copy it.",
      nullptr},
     {-1, -1, -1, -1, -1}, {0, 0, 0, 0, 0}},
};

// A small rounded label, like "Required" or "Highly recommended".
void chip(const char* text, const ImVec4& c) {
    const char* t = T(text);
    ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 0.85f);
    const ImVec2 ts = ImGui::CalcTextSize(t), p = ImGui::GetCursorScreenPos();
    const ImVec2 pad(em() * 0.6f, em() * 0.22f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + ts.x + pad.x * 2, p.y + ts.y + pad.y * 2), col(ImVec4(c.x, c.y, c.z, 0.16f)), ts.y);
    dl->AddText(ImVec2(p.x + pad.x, p.y + pad.y), col(c), t);
    ImGui::Dummy(ImVec2(ts.x + pad.x * 2, ts.y + pad.y * 2));
    ImGui::PopFont();
    gap(0.35f);
}

// One guide picture, as wide as there is room (and not too tall). Click it to see it big.
void guidePicture(UiModel& m, int pic) {
    if (pic < 0 || pic >= kPicCount) return;
    const GuidePic& g = m.guidePics[pic];
    if (!g.texture || g.width <= 0) return;
    float w = std::min(ImGui::GetContentRegionAvail().x, float(g.width));
    float h = w * float(g.height) / float(g.width);
    const float maxH = em() * 30.f;
    if (h > maxH) { h = maxH; w = h * float(g.width) / float(g.height); }
    const ImVec2 a = ImGui::GetCursorScreenPos();
    ImGui::PushID(pic);
    if (ImGui::InvisibleButton("##pic", ImVec2(w, h))) m.bigPicture = pic;
    const bool hot = ImGui::IsItemHovered();
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float r = em() * 0.4f;
    dl->AddImageRounded(ImTextureRef(ImTextureID(g.texture)), a, ImVec2(a.x + w, a.y + h), ImVec2(0, 0), ImVec2(1, 1),
                        IM_COL32_WHITE, r);
    dl->AddRect(a, ImVec2(a.x + w, a.y + h), col(hot ? kSignal : kLine), r, 0, hot ? 2.f : 1.f);
    if (hot) ImGui::SetTooltip("%s", T("Click to see it bigger"));
    gap(0.5f);
}

// The picture, as big as the window allows. Click anywhere or press Esc to close.
void bigPictureWindow(UiModel& m) {
    if (m.bigPicture < 0 || m.bigPicture >= kPicCount) { m.bigPicture = -1; return; }
    const GuidePic& g = m.guidePics[m.bigPicture];
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(vp->Pos, ImVec2(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y), IM_COL32(0, 0, 0, 200));
    const float s = std::min({vp->Size.x * 0.94f / float(g.width), vp->Size.y * 0.9f / float(g.height), 1.0f});
    const ImVec2 size(float(g.width) * s, float(g.height) * s);
    const ImVec2 a(vp->Pos.x + (vp->Size.x - size.x) * 0.5f, vp->Pos.y + (vp->Size.y - size.y) * 0.5f);
    dl->AddImageRounded(ImTextureRef(ImTextureID(g.texture)), a, ImVec2(a.x + size.x, a.y + size.y), ImVec2(0, 0), ImVec2(1, 1),
                        IM_COL32_WHITE, em() * 0.4f);
    const char* hint = T("Click anywhere to close");
    const ImVec2 hs = ImGui::CalcTextSize(hint);
    dl->AddText(ImVec2(vp->Pos.x + (vp->Size.x - hs.x) * 0.5f, a.y + size.y + em() * 0.4f), col(kMuted), hint);
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsKeyPressed(ImGuiKey_Escape)) m.bigPicture = -1;
}

// Where to go and what to click, for one service: the page, numbered steps, the pictures.
void keyGuide(UiModel& m, UiActions& act, int which, bool inSetup) {
    const KeyGuideText& g = kKeyGuides[which];
    // The website, and buttons that open it.
    ImGui::TextColored(kMuted, "%s", T("Website:"));
    ImGui::SameLine();
    ImGui::TextUnformatted(g.pageShown);
    const float sp = ImGui::GetStyle().ItemSpacing.x;
    if (g.extraUrl) {
        const float half = (ImGui::GetContentRegionAvail().x - sp) * 0.5f;
        if (button(g.extraLabel, false, half)) act.openUrl = g.extraUrl;
        ImGui::SameLine();
        if (button("Open the keys page", true, half)) act.openUrl = g.page;
    } else {
        if (button("Open the page", true)) act.openUrl = g.page;
    }
    note("Then follow these steps. Click a picture to see it bigger.");
    gap(0.3f);
    int n = 1;
    for (const char* s : g.steps) {
        if (!s) continue;
        setupStepLine(n, s);
        bool shown = false;
        for (int i = 0; i < 5; ++i)  // the picture for what was just said
            if (g.pics[i] >= 0 && g.picAfter[i] == n) {
                if (!shown) gap(0.1f);
                guidePicture(m, g.pics[i]);
                shown = true;
            }
        ++n;
    }
    setupStepLine(n, inSetup ? "Paste the key in the box below." : "Paste the key in its box under Accounts.");
    gap(0.3f);
}

// The key box with "Check key" and what the check found, for DeepL, NiuTrans, Gemini, Claude or OpenAI.
void keyBox(UiModel& m, UiActions& act, int which, std::string& key, const char* id) {
    fieldLabel(which == kGuideDeepL    ? "DeepL API key"
               : which == kGuideNiu    ? "NiuTrans API key"
               : which == kGuideClaude ? "Claude API key"
               : which == kGuideOpenAI ? "OpenAI API key"
                                       : "Gemini API key");
    const float checkW = std::max(em() * 7.f, ImGui::CalcTextSize(T("Check key")).x + em() * 1.6f);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - checkW - ImGui::GetStyle().ItemSpacing.x);
    if (ImGui::InputTextWithHint(id, T("Paste it here"), &key, m.showKey ? 0 : ImGuiInputTextFlags_Password))
        m.keyCheck[which] = kCheckNone;  // a different key: not checked yet
    ImGui::SameLine();
    const bool checking = m.keyCheck[which] == kChecking;
    ImGui::BeginDisabled(checking || key.find_first_not_of(" \t\r\n") == std::string::npos);
    if (button(checking ? "Checking" : "Check key", true, checkW)) act.checkKey = which;
    ImGui::EndDisabled();
    if (checking) note(std::string(T("Checking")) + dots(), kBusy);
    else if (m.keyCheck[which] == kCheckGood) note(T(m.keyCheckMsg[which]), kVoices[2]);
    else if (m.keyCheck[which] == kCheckBad) note(T(m.keyCheckMsg[which]), kDanger);
}

// Settings: the same guide in a window, from "How do I get this?".
void guideWindow(UiModel& m, UiActions& act) {
    if (m.guideOpen < 0 || m.guideOpen >= kGuideCount) return;
    if (!ImGui::IsPopupOpen("##keyguide")) ImGui::OpenPopup("##keyguide");
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowSize(ImVec2(std::min(em() * 38.f, vp->Size.x * 0.92f), vp->Size.y * 0.86f));
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x * 0.5f, vp->Pos.y + vp->Size.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(em() * 1.3f, em() * 1.1f));
    if (ImGui::BeginPopupModal("##keyguide", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove)) {
        char title[160];
        std::snprintf(title, sizeof(title), TF("Get your %s key"), kKeyGuides[m.guideOpen].name);
        ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 1.4f);
        ImGui::TextUnformatted(title);
        ImGui::PopFont();
        gap(0.4f);
        const bool pictureOpen = m.bigPicture >= 0;
        if (pictureOpen) ImGui::BeginDisabled();
        ImGui::BeginChild("guidebody", ImVec2(0, ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeight() - em() * 0.6f), 0,
                          ImGuiWindowFlags_NoBackground);
        keyGuide(m, act, m.guideOpen, false);
        ImGui::EndChild();
        const bool close = button("Close", true, em() * 7.f) || (ImGui::IsKeyPressed(ImGuiKey_Escape) && !pictureOpen);
        if (pictureOpen) ImGui::EndDisabled();
        if (close) {
            m.guideOpen = -1;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
}

// A quiet link under a key field.
void guideLink(UiModel& m, int which) {
    ImGui::PushID(which);
    ImGui::PushStyleColor(ImGuiCol_Text, kSignal);
    const char* t = T("How do I get this?");
    if (ImGui::Selectable(t, false, 0, ImGui::CalcTextSize(t))) m.guideOpen = which;
    ImGui::PopStyleColor();
    ImGui::PopID();
}

// CIMA Box -> CABLE Input == CABLE Output -> your game's mic, as four boxes.
void cableDiagram() {
    const float w = ImGui::GetContentRegionAvail().x, h = em() * 3.4f, arrow = em() * 1.4f;
    const float bw = (w - arrow * 3) / 4.f;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const char* top[] = {"CIMA Box", "CABLE Input", "CABLE Output", "Your mic in the game"};
    const char* sub[] = {"makes the voice", "the cable's start", "the cable's end", "Discord, VRChat..."};
    for (int i = 0; i < 4; ++i) {
        const float x = p.x + i * (bw + arrow);
        const bool cable = i == 1 || i == 2;
        dl->AddRectFilled(ImVec2(x, p.y), ImVec2(x + bw, p.y + h), col(cable ? ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.14f) : kField), em() * 0.4f);
        dl->AddRect(ImVec2(x, p.y), ImVec2(x + bw, p.y + h), col(cable ? kSignal : kLine), em() * 0.4f);
        ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 0.86f);
        const char* t = i == 3 ? T(top[i]) : top[i];  // the others are names
        ImVec2 ts = ImGui::CalcTextSize(t, nullptr, false, bw - em() * 0.4f);
        dl->AddText(nullptr, 0.f, ImVec2(x + (bw - std::min(ts.x, bw - em() * 0.4f)) * 0.5f, p.y + em() * 0.45f), col(kText), t, nullptr, bw - em() * 0.4f);
        ImGui::PopFont();
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.78f);
        const char* s = T(sub[i]);
        ts = ImGui::CalcTextSize(s, nullptr, false, bw - em() * 0.4f);
        dl->AddText(nullptr, 0.f, ImVec2(x + (bw - std::min(ts.x, bw - em() * 0.4f)) * 0.5f, p.y + h - ts.y - em() * 0.35f), col(kMuted), s, nullptr, bw - em() * 0.4f);
        ImGui::PopFont();
        if (i < 3) {  // the arrow (a double line for the cable itself)
            const float ax = x + bw + em() * 0.25f, bx = x + bw + arrow - em() * 0.25f, ay = p.y + h * 0.5f;
            if (i == 1) {
                dl->AddLine(ImVec2(ax, ay - 3), ImVec2(bx, ay - 3), col(kSignal), 2.f);
                dl->AddLine(ImVec2(ax, ay + 3), ImVec2(bx, ay + 3), col(kSignal), 2.f);
            } else {
                dl->AddLine(ImVec2(ax, ay), ImVec2(bx - 2, ay), col(kMuted), 2.f);
                dl->AddTriangleFilled(ImVec2(bx, ay), ImVec2(bx - em() * 0.4f, ay - em() * 0.3f), ImVec2(bx - em() * 0.4f, ay + em() * 0.3f), col(kMuted));
            }
        }
    }
    ImGui::Dummy(ImVec2(w, h));
    gap(0.4f);
}

bool hasCable(const UiModel& m, std::string* name) {
    for (const std::string& d : m.outputDevices)
        if (d.find("CABLE Input") != std::string::npos || d.find("VB-Audio") != std::string::npos) {
            if (name) *name = d;
            return true;
        }
    return false;
}

void setupLanguage(UiModel& m) {
    setupTitle("Choose your language", "You can change it any time in Settings.");
    const std::vector<UiLanguage>& langs = uiLanguages();
    const float gapX = em() * 0.7f, w = std::floor((ImGui::GetContentRegionAvail().x - gapX) * 0.5f), h = em() * 2.7f;
    for (size_t i = 0; i < langs.size(); ++i) {
        const bool sel = m.cfg.uiLanguage == langs[i].code;
        if (i % 2) ImGui::SameLine(0, gapX);
        const ImVec2 a = ImGui::GetCursorScreenPos();
        ImGui::PushID(int(i));
        if (ImGui::InvisibleButton("##lang", ImVec2(w, h))) {
            m.cfg.uiLanguage = langs[i].code;
            setUiLanguage(langs[i].code);
        }
        const bool hot = ImGui::IsItemHovered();
        ImGui::PopID();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float r = em() * 0.5f;
        dl->AddRectFilled(a, ImVec2(a.x + w, a.y + h), col(sel ? kSignal : hot ? kFieldHover : kPanel), r);
        if (!sel) dl->AddRect(a, ImVec2(a.x + w, a.y + h), col(hot ? kFieldActive : kLine), r);
        ImGui::PushFont(sel ? gSemibold : nullptr, ImGui::GetStyle().FontSizeBase * 1.1f);
        const ImVec2 ts = ImGui::CalcTextSize(langs[i].name.c_str());
        dl->AddText(ImVec2(a.x + em() * 1.0f, a.y + (h - ts.y) * 0.5f), col(sel ? kOnSignal : kText), langs[i].name.c_str());
        ImGui::PopFont();
        if (i % 2 == 0 && i + 1 == langs.size()) ImGui::NewLine();
        if (i % 2 == 1 || i + 1 == langs.size()) gap(0.15f);
    }
}

void setupWelcome() {
    setupTitle("Welcome to CIMA Box", "Let's get you set up. It takes a few minutes, and you can change everything later.");
    setupStepLine(1, "Choose where the voices come from: ElevenLabs, Fish Audio, or Local Voice on your own PC.");
    setupStepLine(2, "Add translation: DeepL and an AI (Gemini, Claude or OpenAI), or a model on this PC.");
    setupStepLine(3, "Choose what you want to do: talk, type, or read what others say.");
    setupStepLine(4, "Choose where the voice goes, then play a test.");
    gap(0.4f);
    note("Every step shows you exactly where to click, with pictures.");
}

// Where the voices come from. Only ever one of the three is in use.
void setupService(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    setupTitle("Where should the voices come from?", "Pick one. Only one is in use at a time, and you can switch whenever you like.");
    struct Opt { int mode, icon; const char* title; const char* desc; };
    static const Opt kOpts[] = {
        {kModeEleven, kIconLogo + kLogoEleven, "ElevenLabs", "The widest choice of voices, a voice changer, and words written down while you talk. Needs a key; the free plan is enough to try everything."},
        {kModeFish, kIconLogo + kLogoFish, "Fish Audio", "Voices from your Fish Audio library, your own clones included, paid by use from credit on your account. Needs a key. No voice changer."},
        {kModeLocal, kIconSliders, "Local Voice", "Runs on this PC: free, private, and it speaks in your own cloned voice. Needs a graphics card from the last few years and a few GB of downloads."},
    };
    for (const Opt& o : kOpts) {
        ImGui::PushID(o.mode);
        if (setupCard("##service", o.icon, o.title, o.desc, c.runMode == o.mode, false) && c.runMode != o.mode) {
            c.runMode = o.mode;
            if (o.mode == kModeLocal && m.setupAi != kSetupLocal) m.setupAi = kSetupLocal;  // (a model on this PC goes with it; the next screens still offer the others)
        }
        ImGui::PopID();
    }
    gap(0.3f);
    // Where some of these are blocked (mainland China, a school or office network): find out which
    // answer from here, and start from those. ElevenLabs stays the first choice wherever it answers.
    if (moreRow("##setupreach", "Something doesn't open where you are?", "A proxy, and a check of which services answer from here, such as in mainland China")) {
        connectionRows(m, act);
        if (!m.reach.empty() && !m.reachBusy) {
            const auto answers = [&m](const char* name) {
                for (const Reach& r : m.reach)
                    if (std::strcmp(r.name, name) == 0) return r.state == kReachYes;
                return false;
            };
            gap(0.2f);
            if (answers("ElevenLabs")) {
                note("ElevenLabs answers from here, so the first choice above will work.", kVoices[2]);
            } else {
                note("ElevenLabs doesn't answer from here. Set a proxy above and check again, or carry on with the services that do answer.", kText);
                if (button("Set up with what answers from here", true)) {
                    c.runMode = answers("Fish Audio") ? kModeFish : kModeLocal;
                    if (answers("NiuTrans")) m.setupBackup = kGuideNiu;
                    m.setupAi = kSetupLocal;
                    for (const OtherAiPreset& p : kOtherAiPresets)
                        if (answers(p.name)) {
                            otherAiUse(c, &p);
                            m.setupAi = kSetupOther;
                            break;
                        }
                }
                note("That picks Fish Audio for the voices if it answers (Local Voice if not), NiuTrans as the backup translator, and the first AI "
                     "service that answers. The next screens show each choice, and you can change any of them.");
            }
        }
    }
    gap(0.3f);
    note("Later, this box at the top left switches between them:", kText);
    guidePicture(m, kPicAppSwitch);
}

// Fish Audio: its key, and the voices of the account.
void setupFishKey(UiModel& m, UiActions& act) {
    chip("Required", kSignal);
    setupTitle("Connect Fish Audio", "In this mode every voice and every word written down comes from Fish Audio. CIMA Box needs an API key: a password made just for apps.");
    ImGui::TextColored(kMuted, "%s", T("Website:"));
    ImGui::SameLine();
    ImGui::TextUnformatted("fish.audio");
    if (button("Open the page", true)) act.openUrl = "https://fish.audio";
    gap(0.3f);
    setupStepLine(1, "Sign in, or make an account.");
    setupStepLine(2, "Open API keys in your account, and create a key.");
    setupStepLine(3, "Add credit to the account. Speaking and hearing are paid from it as you use them.");
    setupStepLine(4, "Copy the key, and paste it in the box below.");
    gap(0.3f);
    fieldLabel("Fish Audio API key");
    const float checkW = std::max(em() * 7.f, ImGui::CalcTextSize(T("Check key")).x + em() * 1.6f);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - checkW - ImGui::GetStyle().ItemSpacing.x);
    ImGui::InputTextWithHint("##setupfishkey", T("Paste it here"), &m.cfg.fishKey, m.showKey ? 0 : ImGuiInputTextFlags_Password);
    ImGui::SameLine();
    ImGui::BeginDisabled(m.loading || m.cfg.fishKey.empty());
    if (button(m.loading ? "Checking" : "Check key", true, checkW)) act.loadCatalog = true;
    ImGui::EndDisabled();
    toggleRow("Show keys", &m.showKey);
    if (m.loading) {
        note(std::string(T("Checking")) + dots(), kBusy);
    } else if (!m.voices.empty()) {
        char b[160];
        std::snprintf(b, sizeof(b), TF("Connected. %d voices found."), int(m.voices.size()));
        note(b, kVoices[2]);
    } else if (!m.catalogMsg.empty()) {
        note(T(m.catalogMsg), kDanger);
    }
    gap(0.3f);
    note("Keys stay on this PC. A spending limit for Fish Audio is in Settings > Accounts.");
}

// Local Voice: what it needs on this PC, downloaded right here.
void setupLocal(UiModel& m, UiActions& act) {
    chip("Free", kVoices[2]);
    setupTitle("Set up Local Voice", "Two downloads, and nothing leaves this PC: a hearing model that writes down what you say, and a voice model that speaks. Nothing is downloaded until you press a button.");
    heading("1. Hearing", 1.1f);
    note("Pick one. Fast is the lightest; Accurate Plus is the best on a graphics card.", kText);
    gap(0.2f);
    runOnThisPc(m, act, 0);
    gap(0.4f);
    heading("2. The voice model", 1.1f);
    gap(0.2f);
    setupLocalModel(m, act);
    gap(0.5f);
    note("After the setup, all of this is on the Local Voice page:", kText);
    guidePicture(m, kPicAppLocal);
}

void setupKey(UiModel& m, UiActions& act) {
    chip("Required", kSignal);
    setupTitle("Connect ElevenLabs", "Every voice comes from ElevenLabs. CIMA Box needs an API key: a password made just for apps. "
                                     "The free plan is enough to try everything.");
    keyGuide(m, act, kGuideEleven, true);
    fieldLabel("ElevenLabs API key");
    const float checkW = std::max(em() * 7.f, ImGui::CalcTextSize(T("Check key")).x + em() * 1.6f);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - checkW - ImGui::GetStyle().ItemSpacing.x);
    ImGui::InputTextWithHint("##setupkey", T("Paste it here"), &m.cfg.apiKey, m.showKey ? 0 : ImGuiInputTextFlags_Password);
    ImGui::SameLine();
    ImGui::BeginDisabled(m.loading || m.cfg.apiKey.empty());
    if (button(m.loading ? "Checking" : "Check key", true, checkW)) act.loadCatalog = true;
    ImGui::EndDisabled();
    toggleRow("Show keys", &m.showKey);
    if (m.loading) {
        note(std::string(T("Checking")) + dots(), kBusy);
    } else if (!m.voices.empty()) {
        char b[160];
        std::snprintf(b, sizeof(b), TF("Connected. %d voices found."), int(m.voices.size()));
        note(b, kVoices[2]);
    } else if (!m.catalogMsg.empty()) {
        note(T(m.catalogMsg), kDanger);
    }
    gap(0.3f);
    note("Keys stay on this PC.");
}

void setupDeepL(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    if (c.runMode == kModeLocal) chip("Optional", kMuted);
    else chip("Highly recommended", kBusy);
    setupTitle("Add a backup translator", "Fast, plain translations, and what CIMA Box uses whenever the AI is slow or busy. "
                                          "You only need one, and each has a free plan.");
    note("Without one, the backup is a free translator with a small daily limit and rougher wording.", kText);
    gap(0.4f);
    if (setupCard("##bdeepl", kIconLogo + kLogoDeepL, "DeepL", "Accurate, textbook wording. 500,000 characters a month free.",
                  m.setupBackup == kGuideDeepL, false))
        m.setupBackup = kGuideDeepL;
    if (setupCard("##bms", kIconLogo + kLogoMicrosoft, "Microsoft Translator",
                  "2 million characters a month free, in 100+ languages. Needs a Microsoft Azure account.",
                  m.setupBackup == kSetupMicrosoft, false))
        m.setupBackup = kSetupMicrosoft;
    if (setupCard("##bniu", kIconBubbles, "NiuTrans",
                  "For where DeepL can't be reached, such as mainland China. A free allowance every day. Needs a phone number.",
                  m.setupBackup == kGuideNiu, false))
        m.setupBackup = kGuideNiu;
    gap(0.3f);
    if (m.setupBackup == kSetupMicrosoft) {  // a key and, for some accounts, a region
        ImGui::TextColored(kMuted, "%s", T("Website:"));
        ImGui::SameLine();
        ImGui::TextUnformatted("portal.azure.com");
        if (button("Open the page", true)) act.openUrl = "https://portal.azure.com/";
        gap(0.3f);
        setupStepLine(1, "Sign in (or make a free Azure account), then search for Translator and create one on the free tier (F0).");
        setupStepLine(2, "Open it, then Keys and Endpoint in the left menu.");
        setupStepLine(3, "Copy Key 1. If a region is shown under it (like westus), you'll need that too.");
        setupStepLine(4, "Paste the key in the box below.");
        gap(0.3f);
        fieldLabel("Microsoft Translator key");
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputTextWithHint("##setupms", T("Paste it here"), &c.msKey, m.showKey ? 0 : ImGuiInputTextFlags_Password);
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputTextWithHint("##setupmsregion", T("Region, only if Azure shows one (like westus)"), &c.msRegion);
    } else if (m.setupBackup == kGuideNiu) {
        keyGuide(m, act, kGuideNiu, true);
        keyBox(m, act, kGuideNiu, c.niuKey, "##setupniu");
    } else {
        keyGuide(m, act, kGuideDeepL, true);
        keyBox(m, act, kGuideDeepL, c.deeplKey, "##setupdeepl");
    }
    toggleRow("Show keys", &m.showKey);
}

void setupAi(UiModel& m, UiActions& act) {
    if (m.cfg.runMode != kModeLocal) chip("Highly recommended", kBusy);
    setupTitle("Make translations sound real", "Gemini, Claude or OpenAI translate the way people actually talk. You only need one. "
                                                "No key? A model on this PC works too, with limits.");
    ImGui::TextColored(kText, "%s", T("Without one, you'd miss:"));
    for (const char* miss : {"Dialects, like Mexican Spanish, Kansai Japanese or Kuwaiti Arabic",
                             "Slang and casual speech, instead of textbook wording",
                             "Matching how people talk to you",
                             "Words that change with who's speaking and who you're talking to"}) {
        ImGui::TextColored(kSignal, "  -");
        ImGui::SameLine();
        ImGui::PushTextWrapPos(0.f);
        ImGui::TextColored(kMuted, "%s", T(miss));
        ImGui::PopTextWrapPos();
    }
    gap(0.7f);
    if (setupCard("##gemini", kIconLogo + kLogoGemini, "Google Gemini", "Free to start, with a daily limit. Needs a Google account (18 or older).",
                  m.setupAi == kGuideGemini, false))
        m.setupAi = kGuideGemini;
    if (setupCard("##claude", kIconLogo + kLogoClaude, "Claude", "The most natural. Pay as you go: a few cents for an evening of chatting, from credits you buy first.",
                  m.setupAi == kGuideClaude, false))
        m.setupAi = kGuideClaude;
    if (setupCard("##openai", kIconLogo + kLogoOpenAI, "OpenAI", "Cheap and quick. Try it free; $5 of credit lifts the limits.",
                  m.setupAi == kGuideOpenAI, false))
        m.setupAi = kGuideOpenAI;
    if (setupCard("##other", kIconGame, "Another AI service", "DeepSeek, Qwen, GLM, Kimi and others. For where the three above can't be reached, such as mainland China.",
                  m.setupAi == kSetupOther, false))
        m.setupAi = kSetupOther;
    if (setupCard("##local", kIconSliders, "On this PC, no key", "Free and private, but it uses your PC's own power and isn't as good as the three above.",
                  m.setupAi == kSetupLocal, false))
        m.setupAi = kSetupLocal;
    gap(0.3f);
    if (m.setupAi == kSetupLocal) {  // pick and download a model right here, with this PC rated against each
        localModels(m.cfg);
        return;
    }
    if (m.setupAi == kSetupOther) {  // its key comes from that service's own site
        otherAiSimple(m.cfg, m.showKey);
        toggleRow("Show keys", &m.showKey);
        return;
    }
    keyGuide(m, act, m.setupAi, true);
    if (m.setupAi == kGuideClaude) keyBox(m, act, kGuideClaude, m.cfg.claudeKey, "##setupclaude");
    else if (m.setupAi == kGuideOpenAI) keyBox(m, act, kGuideOpenAI, m.cfg.openaiKey, "##setupopenai");
    else keyBox(m, act, kGuideGemini, m.cfg.geminiKey, "##setupgemini");
    toggleRow("Show keys", &m.showKey);
}

void setupUseStep(UiModel& m) {
    setupTitle("What do you want to do?", "Pick one or more. Every page stays available either way.");
    struct Opt { int bit, icon; const char* title; const char* desc; };
    static const Opt kOpts[] = {
        {kUseVoice, kIconMic, "Change my voice", "Talk into your mic and others hear a different voice, or your words in another language."},
        {kUseText, kIconKeys, "Type and be heard", "Type instead of talking. A voice says it for you, translated if you like."},
        {kUseRead, kIconBubbles, "Read what others say", "Live captions of what people say in a game or call, translated into your language."},
    };
    for (const Opt& o : kOpts) {
        ImGui::PushID(o.bit);
        if (setupCard("##use", o.icon, o.title, o.desc, (m.setupUse & o.bit) != 0, true)) m.setupUse ^= o.bit;
        ImGui::PopID();
    }
}

void setupVoice(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    if (c.runMode == kModeLocal) {
        setupTitle("Record your voice", "Local Voice clones the voice in a recording. About ten seconds of you talking is enough, and it stays on this PC.");
        if (!clonesVoice(c.localEngine)) {
            note("Pick a voice model first: go back one step.", kBusy);
        } else {
            if (!c.enabled) {
                toggleRow("Your mic", &c.enabled);
                note("Recording needs your mic switched on. Or import a sound file of your voice instead.");
                gap(0.3f);
            }
            runOnThisPc(m, act, 2);
            voiceStudio(m, act);
        }
    } else {
        setupTitle("Pick a voice", c.runMode == kModeFish ? "Any voice in your Fish Audio library, including clones of your own voice."
                                                          : "Any voice in your ElevenLabs library, including clones of your own voice.");
        fieldLabel("Voice");
        voiceCombo(m);
        if (m.voices.empty()) note(c.runMode == kModeFish ? "No voices yet: go back and check your Fish Audio key." : "No voices yet: go back and check your ElevenLabs key.", kDanger);
    }
    if (m.setupUse & kUseVoice) {
        gap(0.6f);
        fieldLabel("Your microphone");
        if (deviceCombo("##setupmic", m.inputDevices, m.cfg.inDevice)) act.reopenInput = true;
        meter(m.levelDb, m.meterDb, m.cfg.thresholdDb, m.recording, false);
        note("Say something: the bar should move.");
    }
}

void setupRouteStep(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    setupTitle("Where should the voice go?", "Pick what fits. You can change it later under Output on My voice.");
    struct Opt { int route, icon; const char* title; const char* desc; };
    static const Opt kOpts[] = {
        {kRouteMe, kIconHeadphones, "Just me", "Play it on my headphones or speakers. Good for trying it out."},
        {kRouteApps, kIconGame, "Into a game, Discord or a call", "Other people hear it as if it were your microphone."},
        {kRouteOwn, kIconSliders, "I have my own setup", "A virtual cable or mixer I already use. I'll pick the output myself."},
    };
    for (const Opt& o : kOpts) {
        ImGui::PushID(o.route);
        if (setupCard("##route", o.icon, o.title, o.desc, m.setupRoute == o.route, false) && m.setupRoute != o.route) {
            m.setupRoute = o.route;
            std::string cable;
            if (o.route == kRouteMe) { c.outDevice.clear(); c.monitor = false; act.reopenOutput = act.reopenMonitor = true; }
            if (o.route == kRouteApps && hasCable(m, &cable)) {
                c.outDevice = cable;
                c.monitor = true;
                c.monDevice.clear();
                act.reopenOutput = act.reopenMonitor = true;
            }
        }
        ImGui::PopID();
    }
    if (m.setupRoute == kRouteNone) return;
    gap(0.4f);
    std::string cable;
    if (m.setupRoute == kRouteApps && !hasCable(m, &cable)) {
        heading("You need a free virtual microphone", 1.1f);
        note("Discord and games only listen to microphones. VB-CABLE adds a pretend microphone to your PC: CIMA Box plays "
             "the voice into it, and the game hears it as if you were talking.", kText);
        gap(0.3f);
        cableDiagram();
        note("Think of it as a cable from CIMA Box into your game's microphone jack, except it's inside your PC.");
        gap(0.4f);
        setupStepLine(1, "Click Get VB-CABLE below and download the ZIP file from their page.");
        setupStepLine(2, "Open the ZIP and click Extract all.");
        setupStepLine(3, "In the extracted folder, right-click VBCABLE_Setup_x64 and choose Run as administrator.");
        setupStepLine(4, "Click Install Driver, then restart your PC.");
        setupStepLine(5, "Open CIMA Box again (it continues here) and press Look again. It finds the cable and picks it for you.");
        gap(0.2f);
        const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
        if (button("Get VB-CABLE (free)", true, half)) act.openUrl = "https://vb-audio.com/Cable/";
        ImGui::SameLine();
        if (button("Look again", false, half)) act.rescanDevices = true;
        note("Can't install it right now? Pick Just me for now; you can switch any time.");
    } else if (m.setupRoute == kRouteApps) {
        note("VB-CABLE is installed and picked.", kVoices[2]);
        gap(0.2f);
        cableDiagram();
        heading("Last step: tell your game to use it", 1.05f);
        setupStepLine(1, "In Discord: Settings > Voice & Video > Input Device, choose CABLE Output.");
        setupStepLine(2, "In a game: open its audio or voice settings and set the microphone to CABLE Output.");
        setupStepLine(3, "Leave CIMA Box running while you play.");
        if (toggleRow("Hear it yourself too", &c.monitor)) act.reopenMonitor = true;
    } else {
        fieldLabel(m.setupRoute == kRouteMe ? "Play it on" : "Send the voice to");
        if (deviceCombo("##setupout", m.outputDevices, c.outDevice)) act.reopenOutput = true;
        if (m.setupRoute == kRouteOwn) {
            note("Pick the input end of your cable or mixer, then choose its output end as the microphone in your game or app.");
            if (toggleRow("Hear it yourself too", &c.monitor)) act.reopenMonitor = true;
        }
    }
    gap(0.6f);
    ImGui::BeginDisabled((c.runMode != kModeLocal && c.voiceId.empty()) || m.busy);
    if (button(m.busy ? "Playing" : "Play a test", false, em() * 9.f)) act.testSound = T("Hi! This is how my new voice sounds.");
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (!m.lastError.empty()) ImGui::TextColored(kDanger, "%s", T(m.lastError));
    else ImGui::TextColored(kMuted, "%s", T(m.setupRoute == kRouteApps && !hasCable(m, nullptr) ? "It plays on your speakers for now."
                                          : m.setupRoute == kRouteApps && !c.monitor ? "Turn on Hear it yourself too to hear the test."
                                                                                     : "You should hear the voice."));
}

void setupRead(UiModel& m, UiActions& act) {
    ListenSettings& l = m.cfg.listen;
    setupTitle("Read what others say", "CIMA Box listens to a game or app and shows what people say, translated.");
    fieldLabel("Listen to");
    static const char* const kSources[] = {"One program", "Everything I hear", "A microphone"};
    segmented("##setupsource", kSources, 3, &l.source);
    if (l.source == kSrcApp) {
        appCombo(m, act);
        note("Only that program is captioned, like your game or Discord.");
    } else if (l.source == kSrcSpeakers) {
        deviceCombo("##setupspk", m.outputDevices, l.speakers);
        note("Everything playing on these speakers or headphones.");
    } else {
        deviceCombo("##setupin", m.inputDevices, l.input);
    }
    gap(0.5f);
    fieldLabel("Translate into");
    languageCombo("##setupto", l.toLang, false);
    note("Uses the free translator to start. A DeepL, Gemini, Claude or OpenAI key in Settings gives better translations.");
}

// A page name in amber and what to do there.
void setupPageRow(const char* page, const char* what) {
    ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 1.05f);
    ImGui::TextColored(kSignal, "%s", T(page));
    ImGui::PopFont();
    ImGui::PushTextWrapPos(0.f);
    ImGui::TextUnformatted(T(what));
    ImGui::PopTextWrapPos();
    gap(0.6f);
}

void setupDone(UiModel& m) {
    setupTitle("You're all set", "Here's where everything is.");
    if (m.setupUse & kUseVoice) setupPageRow("My voice", "Flip the switch at the top right, then talk.");
    if (m.setupUse & kUseText) setupPageRow("Text", "Type at the bottom and press Enter. What others say shows up there too.");
    if (m.setupUse & kUseRead) setupPageRow("Listen", "Flip the switch at the top right, and captions appear as people talk.");
    if (m.cfg.runMode == kModeLocal) setupPageRow("Local Voice", "Your models, your recordings and fine-tuning. The first line after starting takes a moment while the model loads.");
    setupPageRow("The box at the top left", "Switches between ElevenLabs, Fish Audio and Local Voice. Each keeps its own voice and settings.");
    gap(0.3f);
    note("Settings (bottom left) has your keys, hotkeys and the app's language, and can run this setup again.");
}

void finishSetup(UiModel& m) {
    m.cfg.setupDone = true;
    m.setupStep = -1;
    // Translate with the best service that has a key.
    auto has = [](const std::string& k) { return k.find_first_not_of(" \t\r\n") != std::string::npos; };
    bool localStarted = false;  // a model on this PC, downloaded or on its way
    for (const LocalModelState& ls : m.local.models) localStarted = localStarted || ls.stage != kModelNone;
    if (m.setupAi == kSetupLocal && localStarted) m.cfg.translateService = kLocal;
    else if (m.setupAi == kSetupOther && has(m.cfg.otherKey()) && has(m.cfg.otherUrl) && has(m.cfg.otherModel)) m.cfg.translateService = kOtherAi;
    else if (m.setupAi == kGuideClaude && has(m.cfg.claudeKey)) m.cfg.translateService = kClaude;
    else if (m.setupAi == kGuideGemini && has(m.cfg.geminiKey)) m.cfg.translateService = kGemini;
    else if (m.setupAi == kGuideOpenAI && has(m.cfg.openaiKey)) m.cfg.translateService = kOpenAI;
    else if (has(m.cfg.claudeKey)) m.cfg.translateService = kClaude;
    else if (has(m.cfg.geminiKey)) m.cfg.translateService = kGemini;
    else if (has(m.cfg.openaiKey)) m.cfg.translateService = kOpenAI;
    else if (has(m.cfg.deeplKey)) m.cfg.translateService = kDeepL;
    m.cfg.page = kPageHome;  // everything at a glance, with what's worth turning on
}

void setupView(UiModel& m, UiActions& act) {
    const ImVec2 full = ImGui::GetContentRegionAvail(), origin = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const int step = std::max(0, std::min(m.setupStep, int(kStepCount) - 1));

    // Top: the logo and name, and Skip on the right.
    const float topH = em() * 2.4f;
    float x = origin.x;
    if (m.logoTexture != 0 && m.logoSize > 0) {
        const float side = std::floor(topH * 0.8f);
        dl->AddImageRounded(ImTextureRef(ImTextureID(m.logoTexture)), ImVec2(x, origin.y + (topH - side) * 0.5f),
                            ImVec2(x + side, origin.y + (topH + side) * 0.5f), ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, side * 0.22f);
        x += side + em() * 0.5f;
    }
    ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 1.2f);
    dl->AddText(ImVec2(x, origin.y + (topH - ImGui::GetFontSize()) * 0.5f), col(kText), "CIMA Box");
    ImGui::PopFont();
    if (step > kStepLanguage) {
        const char* skip = T("Skip setup");
        const ImVec2 ss = ImGui::CalcTextSize(skip);
        ImGui::SetCursorScreenPos(ImVec2(origin.x + full.x - ss.x, origin.y + (topH - ss.y) * 0.5f));
        ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
        if (ImGui::Selectable(skip, false, 0, ss)) finishSetup(m);
        ImGui::PopStyleColor();
        if (m.setupStep < 0) return;
    }

    // The column in the middle.
    const float colW = std::min(full.x, em() * 34.f), colX = origin.x + std::floor((full.x - colW) * 0.5f);
    const float navH = ImGui::GetFrameHeight() + em() * 1.2f;
    float y = origin.y + topH + em() * 1.4f;

    // Progress: one short bar per screen this person will see.
    int shownCount = 0, shownIndex = 0;
    for (int s = 0; s < kStepCount; ++s)
        if (setupShows(m, s)) {
            if (s == step) shownIndex = shownCount;
            ++shownCount;
        }
    const float segGap = em() * 0.35f, segW = (colW - segGap * (shownCount - 1)) / shownCount, segH = std::max(3.f, em() * 0.22f);
    for (int i = 0; i < shownCount; ++i) {
        const float sx = colX + i * (segW + segGap);
        dl->AddRectFilled(ImVec2(sx, y), ImVec2(sx + segW, y + segH), col(i <= shownIndex ? kSignal : kLine), segH * 0.5f);
    }
    y += segH + em() * 1.6f;

    ImGui::SetCursorScreenPos(ImVec2(colX, y));
    ImGui::BeginChild("setupbody", ImVec2(colW, origin.y + full.y - navH - y), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
    switch (step) {
    case kStepLanguage: setupLanguage(m); break;
    case kStepWelcome: setupWelcome(); break;
    case kStepService: setupService(m, act); break;
    case kStepKey:
        if (m.cfg.runMode == kModeLocal) setupLocal(m, act);
        else if (m.cfg.runMode == kModeFish) setupFishKey(m, act);
        else setupKey(m, act);
        break;
    case kStepDeepL: setupDeepL(m, act); break;
    case kStepAi: setupAi(m, act); break;
    case kStepUse: setupUseStep(m); break;
    case kStepVoice: setupVoice(m, act); break;
    case kStepRoute: setupRouteStep(m, act); break;
    case kStepRead: setupRead(m, act); break;
    default: setupDone(m); break;
    }
    ImGui::EndChild();

    // Back and Next at the bottom of the column.
    const float bw = em() * 8.5f, by = origin.y + full.y - ImGui::GetFrameHeight() - em() * 0.4f;
    dl->AddLine(ImVec2(colX, by - em() * 0.7f), ImVec2(colX + colW, by - em() * 0.7f), col(kLine));
    if (step > kStepLanguage) {
        ImGui::SetCursorScreenPos(ImVec2(colX, by));
        if (button("Back", false, bw)) m.setupStep = setupNext(m, step, -1);
    }
    const char* next = step == kStepDone ? "Start" : step == kStepLanguage ? "Continue" : "Next";
    bool canGo = true;
    if (step == kStepKey && m.cfg.runMode != kModeLocal && (m.cfg.runMode == kModeFish ? m.cfg.fishKey : m.cfg.apiKey).empty()) next = "Skip for now";
    if (step == kStepDeepL && m.cfg.deeplKey.empty() && m.cfg.msKey.empty() && m.cfg.niuKey.empty()) next = "Skip for now";
    bool localStarted = false;
    for (const LocalModelState& ls : m.local.models) localStarted = localStarted || ls.stage != kModelNone;
    if (step == kStepAi && m.setupAi == kSetupLocal) { if (!localStarted) next = "Skip for now"; }
    else if (step == kStepAi && m.setupAi == kSetupOther) { if (m.cfg.otherKey().empty() || m.cfg.otherModel.empty()) next = "Skip for now"; }
    else if (step == kStepAi && (m.setupAi == kGuideClaude   ? m.cfg.claudeKey
                            : m.setupAi == kGuideOpenAI ? m.cfg.openaiKey
                                                        : m.cfg.geminiKey).empty())
        next = "Skip for now";
    if (step == kStepUse) canGo = m.setupUse != 0;
    if (step == kStepRoute) canGo = m.setupRoute != kRouteNone;
    ImGui::SetCursorScreenPos(ImVec2(colX + colW - bw, by));
    ImGui::BeginDisabled(!canGo);
    if (button(next, true, bw)) {
        if (step == kStepKey && m.cfg.runMode != kModeLocal && !(m.cfg.runMode == kModeFish ? m.cfg.fishKey : m.cfg.apiKey).empty() && m.voices.empty() && !m.loading)
            act.loadCatalog = true;
        if (step == kStepDone) finishSetup(m);
        else m.setupStep = setupNext(m, step, 1);
    }
    ImGui::EndDisabled();
}

// ---------------------------------------------------------------- Features page

// One feature: its name, one line about it and a switch. Its settings show only while it's on, so
// people who never use a feature never see its options. Returns whether to draw the settings;
// call featureCardEnd() either way.
bool featureCard(const char* id, const char* title, const char* desc, bool* on) {
    const bool glow = jumpAnchor(title);
    ImGui::PushID(id);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(em() * 0.85f, em() * 0.7f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(kField.x, kField.y, kField.z, (on && *on) ? 0.6f : 0.32f));
    ImGui::PushStyleColor(ImGuiCol_Border, glow       ? kSignal
                                           : (on && *on) ? ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.38f) : ImVec4(0, 0, 0, 0));
    ImGui::BeginChild("##card", ImVec2(0, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar();
    const float sh = std::floor(em() * 1.2f), sw = sh * 1.8f;
    const float textW = ImGui::GetContentRegionAvail().x - (on ? sw + em() * 0.6f : 0.f);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 1.0f);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + textW);
    ImGui::TextUnformatted(T(title));
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    if (desc && *desc) {
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.9f);
        ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + textW);
        ImGui::TextUnformatted(T(desc));
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        ImGui::PopFont();
    }
    if (on) {
        const ImVec2 after = ImGui::GetCursorScreenPos();
        const ImVec2 sp(p.x + ImGui::GetContentRegionAvail().x - sw, p.y + em() * 0.1f);
        ImGui::SetCursorScreenPos(sp);
        if (ImGui::InvisibleButton("##switch", ImVec2(sw, sh))) *on = !*on;
        drawSwitch(sp, sh, *on, ImGui::IsItemHovered(), ImGui::GetID("##cardanim"));
        ImGui::SetCursorScreenPos(after);
        ImGui::Dummy(ImVec2(0, 0));
    }
    bool open = !on || *on;
    if (!on && gUi && !gUi->cfg.showAll) {
        // Simple view: a card with no switch of its own stays shut until its title is clicked (or a search lands on it).
        ImGuiStorage* st = ImGui::GetStateStorage();
        const ImGuiID key = ImGui::GetID("##cardopen");
        open = st->GetBool(key, false) || glow || !gJump.want.empty();
        const ImVec2 after = ImGui::GetCursorScreenPos();
        const float w = ImGui::GetContentRegionAvail().x;
        ImGui::SetCursorScreenPos(p);
        if (ImGui::InvisibleButton("##opencard", ImVec2(w, std::max(em(), after.y - p.y)))) open = !open;
        if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        st->SetBool(key, open);
        const char* mark = open ? "-" : "+";
        ImGui::GetWindowDrawList()->AddText(ImVec2(p.x + w - ImGui::CalcTextSize(mark).x, p.y), ImGui::GetColorU32(kMuted), mark);
        ImGui::SetCursorScreenPos(after);
        ImGui::Dummy(ImVec2(0, 0));
    }
    if (open && on) gap(0.25f);
    return open;
}
void featureCardEnd() {
    ImGui::EndChild();
    ImGui::PopID();
    gap(0.6f);
}

// Small toggleable chips for picking several languages ("Languages I speak").
void languageChips(const char* id, std::vector<std::string>& codes) {
    ImGui::PushID(id);
    const float maxX = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    for (size_t i = 0; i < codes.size(); ++i) {
        const Language* l = findLanguage(codes[i]);
        if (!l) continue;
        const std::string label = std::string(l->name) + "  x##c" + std::to_string(i);
        const float w = ImGui::CalcTextSize(label.c_str(), nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2;
        if (i > 0 && ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + w < maxX) ImGui::SameLine();
        if (ImGui::SmallButton(label.c_str())) {
            codes.erase(codes.begin() + long(i));
            break;
        }
    }
    std::string add;
    languageCombo("##add", add, false);
    if (!add.empty() && std::find(codes.begin(), codes.end(), add) == codes.end()) codes.push_back(add);
    ImGui::PopID();
}

// A list of short texts, each with a remove button.
bool removableRow(const std::string& text, int i) {
    ImGui::PushID(i);
    const float xw = ImGui::GetFrameHeight();
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - xw - em() * 0.4f);
    ImGui::TextUnformatted(text.c_str());
    ImGui::PopTextWrapPos();
    ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - xw);
    const bool gone = ImGui::Button("x", ImVec2(xw, 0));
    ImGui::PopID();
    return gone;
}

void featuresTalking(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    FeatureSettings& f = c.fx;

    if (featureCard("chatbox", "VRChat chatbox", "Your words above your avatar, written and timed your way.", &c.chatbox)) {
        static const char* const kShow[] = {"What I said", "Spoken as", "Both", "My own"};
        fieldLabel("What it shows");
        segmented("##fxchatshow", kShow, 4, &c.chatboxShow);
        if (c.chatboxShow == kShowCustom) {
            ImGui::InputTextMultiline("##fxchatformat", &c.chatboxFormat, ImVec2(-FLT_MIN, ImGui::GetTextLineHeight() * 3.5f));
            note("Write it your way: {said} is your own words, {spoken} is what the voice said, {language} is the language it was said in.");
        }
        fieldLabel("At the start of every message");
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputTextWithHint("##fxchatbefore", T("Nothing"), &f.chatBefore)) f.chatBefore = clipUtf8(f.chatBefore, 40);
        fieldLabel("At the end of every message");
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputTextWithHint("##fxchatafter", T("Nothing"), &f.chatAfter)) f.chatAfter = clipUtf8(f.chatAfter, 40);
        std::string sample;
        {   // How a message will look: your last line, or an example when there isn't one yet.
            const std::string said = m.heardText.empty() ? std::string("Hey, how are you?") : m.heardText;
            const std::string spoken = m.sentText.empty() ? (m.heardText.empty() ? std::string("Hola, \xC2\xBF" "c\xC3\xB3mo est\xC3\xA1s?") : said) : m.sentText;
            const Language* into = findLanguage(c.targetLang);
            const size_t room = chatboxRoom(f.chatBefore, f.chatAfter);
            if (c.chatboxShow == kShowSaid) sample = said;
            else if (c.chatboxShow == kShowSpoken) sample = spoken;
            else if (c.chatboxShow == kShowCustom) sample = chatboxCustom(c.chatboxFormat, said, spoken, into ? into->name : "");
            else sample = chatboxPair(spoken, said, room);
            std::string rest = sample;
            sample = chatboxPage(rest, room);
            const std::string whole = chatboxWrap(sample, f.chatBefore, f.chatAfter);
            fieldLabel("How it will look");
            const float w = ImGui::GetContentRegionAvail().x, pad = em() * 0.7f;
            const ImVec2 size = ImGui::CalcTextSize(whole.c_str(), nullptr, false, w - pad * 2.f), p = ImGui::GetCursorScreenPos();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(p, ImVec2(p.x + w, p.y + size.y + pad * 2.f), col(kBg), em() * 0.5f);
            dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(p.x + pad, p.y + pad), col(kText), whole.c_str(), nullptr, w - pad * 2.f);
            ImGui::Dummy(ImVec2(w, size.y + pad * 2.f));
            size_t letters = 0;
            for (unsigned char ch : whole) letters += (ch & 0xC0) != 0x80;
            char count[96];
            std::snprintf(count, sizeof(count), TF(rest.empty() ? "%d of VRChat's 144 characters." : "%d of VRChat's 144 characters. The rest doesn't fit in one message."), int(letters));
            note(count);
        }
        if (button("Send a test message")) act.chatboxTest = sample;
        gap(0.2f);
        toggleRow("Typing dots while a line is on its way", &f.chatTyping);
        toggleRow("Play VRChat's message sound", &f.chatSound);
        sliderI("Take it down after", &f.chatClearSec, 0, 30, f.chatClearSec == 0 ? "VRChat decides" : "%d s");
        note("VRChat hides a message by itself after a while. Set a time to take yours down sooner.");
        fieldLabel("A line too long for one message");
        static const char* const kLong[] = {"Send it in parts", "Cut it short"};
        int cut = f.chatCut ? 1 : 0;
        if (segmented("##fxchatlong", kLong, 2, &cut)) f.chatCut = cut == 1;
        if (!f.chatCut) {
            float sec = float(f.chatPartMs) / 1000.f;
            if (sliderF("Each part stays up", &sec, 2.f, 8.f, "%.1f s")) f.chatPartMs = int(sec * 1000.f + 0.5f);
        }
        fieldLabel("VRChat's OSC port");
        ImGui::SetNextItemWidth(em() * 8.f);
        if (ImGui::InputInt("##fxchatport", &f.chatPort, 0)) f.chatPort = std::max(1, std::min(65535, f.chatPort));
        note("9000 unless you changed it in VRChat. OSC has to be turned on in VRChat, and it takes at most one message every 1.6 seconds.");
    }
    featureCardEnd();

    bool preview = f.previewMs > 0;
    if (featureCard("cancel", "Cancel before it's spoken", "A moment to see what the voice is about to say, and stop it if it misheard you.", &preview)) {
        if (preview && f.previewMs == 0) f.previewMs = 1200;
        float sec = f.previewMs / 1000.f;
        if (sliderF("Wait before speaking", &sec, 0.5f, 3.f, "%.1f s")) f.previewMs = int(sec * 1000.f + 0.5f);
        fieldLabel("Cancel key");
        keyBinder(m, 10, f.cancelKey);
        note("Or click Cancel on the bar at the bottom. Adds this wait to every phrase.");
    }
    if (!preview) f.previewMs = 0;
    featureCardEnd();

    if (featureCard("answer", "Answer in their language", "Translate to switches to the language people speak to you.", &f.answerTheirs)) {
        note("It only switches after they say two things in a row in that language, so one short word can't flip it. "
             "Pick a language yourself any time; it switches again when someone speaks another language.");
        if (!m.autoTargetNote.empty()) note(m.autoTargetNote, kSignal);
    }
    featureCardEnd();

    if (featureCard("langs", "Languages", "Short phrases are easy to mistake for another language. List the ones you expect.", nullptr)) {
        fieldLabel("Languages I speak");
        languageChips("mine", f.myLanguages);
        fieldLabel("Languages around me");
        languageChips("around", f.aroundLanguages);
        note("\"Detect automatically\" then sticks to these. Leave a list empty to allow every language.");
        if (!m.heardLanguages.empty()) {
            fieldLabel("Heard this session");
            int offered = 0;
            for (size_t i = 0; i < m.heardLanguages.size() && i < 6; ++i) {
                const Language* l = findLanguage(m.heardLanguages[i]);
                if (!l || !clonedHere(l->code)) continue;
                if (offered++ > 0) ImGui::SameLine();
                ImGui::PushID(int(i));
                if (ImGui::SmallButton(l->name)) c.targetLang = l->code;
                ImGui::PopID();
            }
            note("Click one to translate into it.");
        }
    }
    featureCardEnd();

    bool swear = f.voiceSwear != kSwearKeep;
    if (featureCard("swear", "Clean up my swearing", "For streams or new people: the voice tones down or bleeps your swear words.", &swear)) {
        if (f.voiceSwear == kSwearKeep) f.voiceSwear = kSwearSoften;
        int mode = f.voiceSwear - 1;
        static const char* const kModes[] = {"Tone it down", "Say \"beep\""};
        if (segmented("##swearmode", kModes, 2, &mode)) f.voiceSwear = mode + 1;
        note(f.voiceSwear == kSwearSoften ? "Milder words instead (with an AI service; otherwise they're left out)."
                                          : "Each swear word becomes \"beep\".");
    }
    if (!swear) f.voiceSwear = kSwearKeep;
    featureCardEnd();

    if (featureCard("deeplwords", "Words for DeepL",
                    "Words the AI tends to soften or refuse, like strong swearing or slang. These skip the AI and DeepL translates them as they are.",
                    &f.deeplWordsOn)) {
        for (size_t i = 0; i < f.deeplWords.size(); ++i)
            if (removableRow(f.deeplWords[i], int(i))) { f.deeplWords.erase(f.deeplWords.begin() + long(i)); break; }
        const float addW = std::max(em() * 4.f, ImGui::CalcTextSize(T("Add")).x + em() * 1.6f);
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - addW - ImGui::GetStyle().ItemSpacing.x);
        const bool enter = ImGui::InputTextWithHint("##newdeeplword", T("Add a word or phrase"), &m.deeplWordDraft,
                                                    ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if (button("Add##deeplword", false, addW) || enter) {
            std::string item;
            auto take = [&] {
                while (!item.empty() && item.back() == ' ') item.pop_back();
                while (!item.empty() && item.front() == ' ') item.erase(item.begin());
                if (!item.empty() && std::find(f.deeplWords.begin(), f.deeplWords.end(), item) == f.deeplWords.end()) f.deeplWords.push_back(item);
                item.clear();
            };
            for (char ch : m.deeplWordDraft) { if (ch == ',') take(); else item += ch; }
            take();
            m.deeplWordDraft.clear();
        }
        note("Add several at once with commas. The AI translates the rest of your line and leaves a gap where each word goes; "
             "DeepL fills it in. Any letter case matches, and only whole words. On its own, DeepL can't always pick the right form for the sentence.");
        if (!isAiService(c.translateService)) note("Your translation service is already DeepL or Free, so every word goes there anyway.", kMuted);
        else if (c.deeplKey.empty()) note("No DeepL key: these words go to the Free service instead. Add a DeepL key in Settings > Accounts for better results.", kBusy);
    }
    featureCardEnd();

    if (featureCard("best", "Best translations", "Bigger AI models and more time. Better dialects and slang, a bit slower and pricier.", &f.best)) {
        note("Uses claude-sonnet-5-5, gemini-3.6-flash or gpt-6.2-sol, and allows twice the time limit.");
    }
    featureCardEnd();

    if (featureCard("try", "Try a line", "See how each style says something, with your own keys.", nullptr)) {
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputTextWithHint("##trytext", T("Type something to say"), &m.tryText);
        ImGui::BeginDisabled(m.tryBusy || m.tryText.find_first_not_of(" ") == std::string::npos || !isAiService(c.translateService));
        if (button(m.tryBusy ? "Translating" : "Try it", true)) act.tryLine = m.tryText;
        ImGui::EndDisabled();
        if (!isAiService(c.translateService)) note("Needs Claude, Gemini or OpenAI as the translation service.");
        static const char* const kNames[] = {"Polite", "Casual", "Very casual", "My own"};
        for (int i = 0; i < 4; ++i) {
            if (m.tryResults[i].empty()) continue;
            ImGui::TextColored(kSignal, "%s", T(kNames[i]));
            ImGui::PushTextWrapPos(0.f);
            ImGui::TextUnformatted(m.tryResults[i].c_str());
            ImGui::PopTextWrapPos();
        }
    }
    featureCardEnd();

    if (featureCard("keys", "More hotkeys", nullptr, nullptr)) {
        fieldLabel("Hold for my real voice");
        keyBinder(m, 11, f.realVoiceKey);
        note("While held, your own mic goes out instead of the new voice.");
        fieldLabel("Stop speaking");
        keyBinder(m, 12, f.stopKey);
        note("Stops the voice right away and drops anything waiting.");
    }
    featureCardEnd();
}

void featuresHearing(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    FeatureSettings& f = c.fx;
    ScreenSettings& sc = c.screen;

    bool screen = sc.on;
    if (featureCard("screen", "Screen translation", "Translate text in a game or app: chat boxes, signs, menus. Take a snapshot, or let it watch a chat box.", &screen)) {
        if (screen && !sc.agreed) {  // the notice comes first
            m.screenNotice = true;
            screen = false;
        }
        if (sc.on) {
            // The three things needed for a snapshot come first; the rest are choices.
            fieldLabel("Window");
            appCombo(m, act, sc.app, "##screenapp");
            if (sc.toLang.empty()) sc.toLang = c.listen.toLang;
            fieldLabel("Translate into");
            languageCombo("##screento", sc.toLang, false);
            gap(0.2f);
            ImGui::BeginDisabled(m.shot.busy || sc.app.empty());
            if (button(m.shot.busy ? "Reading" : "Take a snapshot", true)) act.screenSnapshot = true;
            ImGui::EndDisabled();
            if (!m.screenStatus.empty()) note(T(m.screenStatus), kBusy);
            else note("Then drag over the text you want in the picture and press Translate. It shows up with the captions and in the conversation.");

            subheading("Who reads the text");
            static const char* const kReaders[] = {"Windows (free)", "AI"};
            segmented("##reader", kReaders, 2, &sc.reader);
            note(sc.reader == kReadWindows ? "Reads on your PC, free. Knows fewer languages (see the notice)."
                                           : "Reads any language and translates in one step, but pictures use many more tokens.");
            if (sc.reader == kReadAi && !isOnlineAi(c.captionService()))
                note("AI reading needs Claude, Gemini or OpenAI as the translation service.", kDanger);
            if (sc.reader == kReadWindows) {
                fieldLabel("Text in the picture");
                languageCombo("##readlang", sc.readLang, true);
                if (m.readerKnown && m.readerLanguages.empty()) {
                    note("Windows' text reader isn't available on this PC. Use AI reading instead.", kDanger);
                } else if (sc.readLang.empty()) {
                    note("Pick the language of the text. Left on automatic, it only reads the languages Windows itself is set to.");
                } else if (m.readerKnown) {
                    bool can = false;  // Windows names them "ja", "en-US", "zh-Hans-CN"...
                    for (const std::string& tag : m.readerLanguages)
                        if (tag == sc.readLang || tag.rfind(sc.readLang + "-", 0) == 0) can = true;
                    if (!can) {
                        note("Windows can't read this language yet. Add it in Windows Settings > Time & language > Language (with its text recognition), or use AI reading.", kDanger);
                        if (button("Open Windows language settings")) act.openUrl = "ms-settings:regionlanguage";
                    }
                }
            }

            subheading("Watch a chat box");
            toggleRow("Watch for new lines", &sc.watch);
            if (sc.watch) {
                float sec = sc.watchSeconds;
                if (sliderF("Look every", &sec, 1.f, 15.f, "%.0f s")) sc.watchSeconds = sec;
                const bool whole = sc.area[0] <= 0.f && sc.area[1] <= 0.f && sc.area[2] >= 1.f && sc.area[3] >= 1.f;
                note(whole ? "Reads the whole window. Take a snapshot and crop it to the chat box for better results."
                           : "Reads the area you picked in the preview. Only new lines are translated.");
                if (sc.reader == kReadAi) note("Watching with AI reading sends a picture every time it looks. That adds up fast.", kBusy);
            }

            subheading("While you play");
            fieldLabel("Snapshot key");
            keyBinder(m, 13, sc.key);
            note("The key, and Translate screen in the SteamVR menu, translate right away: you're in the game, so there's no preview to click.");
            toggleRow("Translate without the preview", &sc.skipPreview);
            toggleRow("Also show on the VR panel", &sc.toVr);
            note("Don't capture anything private.", kBusy);
        }
    }
    if (!sc.agreed) screen = false;
    sc.on = screen;
    if (!sc.on) sc.watch = false;
    featureCardEnd();

    if (featureCard("ear", "Hear them in my ear", "A voice reads the translations of what others say, in your headphones.", &f.hearThem)) {
        fieldLabel("Voice");
        std::string preview = T("The voice I use");
        for (const Voice& v : m.voices)
            if (v.id == f.earVoice) preview = v.name;
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::BeginCombo("##earvoice", preview.c_str(), ImGuiComboFlags_HeightLarge)) {
            if (ImGui::Selectable(T("The voice I use"), f.earVoice.empty())) f.earVoice.clear();
            for (const Voice& v : m.voices) {
                ImGui::PushID(v.id.c_str());
                if (ImGui::Selectable(v.name.c_str(), v.id == f.earVoice)) f.earVoice = v.id;
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        fieldLabel("Play it on");
        deviceCombo("##eardevice", m.outputDevices, f.earDevice);
        sliderF("Volume", &f.earVolume, 0.f, 2.f, "%.0f%%", 100.f);
        note("Needs Listen on. Uses ElevenLabs credits for every caption.");
    }
    featureCardEnd();

    {
    if (featureCard("live", "Captions while they talk", "Their words appear while they're still speaking, and each sentence is translated as soon as it's finished.", &f.liveCaptions)) {
        toggleRow("Translate each sentence right away", &f.liveTranslate);
        note(f.liveTranslate ? "You read the first sentence while they say the next. Needs an AI translation service on the Listen page, "
                               "and each sentence is translated a second time when the caption is finished, so it uses more AI requests."
                             : "Off: their words show as spoken, and the translation comes when they stop.");
        if (m.cfg.runMode == kModeLocal) note("In Local Voice the words so far are heard again on this PC every second or two. Smooth with the Fast hearing model; too slow with Many languages.");
        else note(m.cfg.listen.tellApart ? "Costs more: their voice is streamed to ElevenLabs while they talk, and with \"Tell speakers apart\" on (Listen) each phrase is sent a second time, so Listen uses about twice the credits."
                                         : "Their voice is streamed to ElevenLabs while they talk. With \"Tell speakers apart\" off (Listen), that costs the same as captions without this.", m.cfg.listen.tellApart ? kBusy : kMuted);
    }
    featureCardEnd();
    }

    if (featureCard("captions", "Caption options", nullptr, nullptr)) {
        toggleRow("Hide swearing (f***)", &f.maskCaptions);
        if (m.cfg.runMode != kModeLocal) toggleRow("Sound labels ([laughs], [music])", &f.soundLabels);  // ElevenLabs only
        toggleRow("Skip music and noise", &f.ignoreNoise);
        toggleRow("Big, high-contrast captions", &f.highContrast);
        toggleRow("Same voice, same color", &f.voiceIds);
        if (f.voiceIds) {
            note("Recognizes voices across captions (a best guess). Right-click a line to mute that voice.");
            voicePackRows(m, act);
        }
        toggleRow("Guess gender from their words", &f.genderFromWords);
        if (f.genderFromWords) note("\"Estoy cansada\" says more than a voice, which a voice changer can fake.");
        if (!m.mutedVoices.empty()) {
            char b[120];
            std::snprintf(b, sizeof(b), TF("%d muted voices"), int(m.mutedVoices.size()));
            note(b);
            if (button("Unmute everyone")) m.mutedVoices.clear();
        }
    }
    featureCardEnd();

    if (featureCard("overlay", "Caption window over the game", "A small see-through window of captions on top of your game (borderless windowed mode, not fullscreen).", nullptr)) {
        toggleRow("Clicks go through it", &f.clickThrough);
        if (f.clickThrough && f.overlayKey == 0) note("Set a key below first: it's how you get the window back.", kBusy);
        sliderF("See-through", &f.overlayOpacity, 0.3f, 1.f, "%.0f%%", 100.f);
        fieldLabel("Key to switch click-through");
        keyBinder(m, 14, f.overlayKey);
        if (button("Open the caption window", true)) act.openCaptionWindow = true;
    }
    featureCardEnd();
}

void featuresMore(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    FeatureSettings& f = c.fx;

    if (featureCard("phrases", "Quick phrases", "Buttons on the Text page for things you say a lot.", nullptr)) {
        for (size_t i = 0; i < f.quickPhrases.size(); ++i)
            if (removableRow(f.quickPhrases[i], int(i))) { f.quickPhrases.erase(f.quickPhrases.begin() + long(i)); break; }
        const float addW = std::max(em() * 4.f, ImGui::CalcTextSize(T("Add")).x + em() * 1.6f);
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - addW - ImGui::GetStyle().ItemSpacing.x);
        const bool enter = ImGui::InputTextWithHint("##newphrase", T("Add a phrase"), &m.phraseDraft, ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if ((button("Add##phrase", false, addW) || enter) && m.phraseDraft.find_first_not_of(" ") != std::string::npos) {
            f.quickPhrases.push_back(m.phraseDraft);
            m.phraseDraft.clear();
        }
        const std::vector<std::string> common = commonLines(f, 3);
        if (!common.empty()) {
            fieldLabel("You type these a lot");
            for (size_t i = 0; i < common.size(); ++i) {
                ImGui::PushID(int(i) + 100);
                if (ImGui::SmallButton((std::string("+ ") + common[i]).c_str())) f.quickPhrases.push_back(common[i]);
                ImGui::PopID();
            }
        }
    }
    featureCardEnd();

    if (featureCard("words", "My word list", "Names and words it keeps getting wrong. Written your way, and never translated.", nullptr)) {
        for (size_t i = 0; i < f.words.size(); ++i) {
            const WordFix& w = f.words[i];
            const std::string row = w.heard.empty() ? w.write : w.heard + "  >  " + w.write;
            if (removableRow(row, int(i) + 1000)) { f.words.erase(f.words.begin() + long(i)); break; }
        }
        const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
        ImGui::SetNextItemWidth(half);
        ImGui::InputTextWithHint("##wordheard", T("It writes (optional)"), &m.wordHeard);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(half);
        ImGui::InputTextWithHint("##wordwrite", T("Write it as"), &m.wordWrite);
        if (button("Add##word") && m.wordWrite.find_first_not_of(" ") != std::string::npos) {
            f.words.push_back({m.wordHeard, m.wordWrite});
            m.wordHeard.clear();
            m.wordWrite.clear();
        }
        note("For example: it writes \"see my box\", write it as \"CIMA Box\". Or just a name, to keep it as it is.");
    }
    featureCardEnd();

    if (featureCard("learn", "Learning mode", "On the Text page: how to read each line, replay it, and save lines to study.", &f.learning)) {
        note("How to read it (romaji, pinyin, romanization) needs an AI service. Replay plays in your headphones.");
        if (!f.savedLines.empty()) {
            fieldLabel("Saved lines");
            for (size_t i = 0; i < f.savedLines.size(); ++i)
                if (removableRow(f.savedLines[i], int(i) + 2000)) { f.savedLines.erase(f.savedLines.begin() + long(i)); break; }
            if (button("Copy them all")) {
                std::string all;
                for (const std::string& s : f.savedLines) all += s + "\n";
                ImGui::SetClipboardText(all.c_str());
            }
        }
    }
    featureCardEnd();

    if (featureCard("history", "Keep a history", "Saves the conversation to a text file for each day, on this PC only.", &f.keepHistory)) {
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputTextWithHint("##historyq", T("Search the history"), &m.historyQuery, ImGuiInputTextFlags_EnterReturnsTrue))
            act.historySearch = m.historyQuery;
        for (const std::string& r : m.historyResults) {
            ImGui::PushTextWrapPos(0.f);
            ImGui::TextUnformatted(r.c_str());
            ImGui::PopTextWrapPos();
        }
        if (button("Open the history folder")) act.openHistory = true;
    }
    featureCardEnd();

    if (featureCard("profiles", "Profiles", "Save your setup and switch in one click: \"Japanese lobby\", \"Streaming\"...", nullptr)) {
        for (const auto& kv : f.profiles) {
            ImGui::PushID(kv.first.c_str());
            const float bw = em() * 4.2f;
            ImGui::TextUnformatted(kv.first.c_str());
            ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - bw * 2 - ImGui::GetStyle().ItemSpacing.x);
            if (button("Load", true, bw)) act.loadProfile = kv.first;
            ImGui::SameLine();
            if (button("Delete", false, bw)) act.deleteProfile = kv.first;
            ImGui::PopID();
        }
        const float saveW = em() * 5.f;
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - saveW - ImGui::GetStyle().ItemSpacing.x);
        ImGui::InputTextWithHint("##profilename", T("Name"), &m.profileName);
        ImGui::SameLine();
        ImGui::BeginDisabled(m.profileName.find_first_not_of(" ") == std::string::npos);
        if (button("Save##profile", false, saveW)) { act.saveProfile = m.profileName; m.profileName.clear(); }
        ImGui::EndDisabled();
        subheading("Share a setup");
        bool copy = false, paste = false;
        buttonPair("Copy my setup", "Paste a setup", copy, paste);
        act.copySetupCode = copy;
        act.pasteSetupCode = paste;
        note(m.setupCodeMsg.empty() ? "A code to paste in Discord. Never includes your keys." : m.setupCodeMsg);
    }
    featureCardEnd();
}

// ---------------------------------------------------------------- the Local Voice page
// Tabs across the top (the voice model, your voice, fine-tuning, hearing), each made of panels of cards.

// A rounded box, pressable or not. Whoever calls it draws what is inside, from its corners.
struct LvTile { ImVec2 a, b; bool pressed, hot; };
static LvTile lvTile(const char* id, float w, float h, bool selected, bool pressable = true) {
    const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + w, a.y + h);
    bool pressed = false, hot = false;
    if (pressable) {
        pressed = ImGui::InvisibleButton(id, ImVec2(w, h));
        hot = ImGui::IsItemHovered();
    } else {
        ImGui::Dummy(ImVec2(w, h));
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float r = em() * 0.55f;
    dl->AddRectFilled(a, b, col(selected ? mix(kField, kSignal, 0.16f) : hot ? kFieldHover : kField), r);
    if (selected) dl->AddRect(a, b, col(kSignal), r, 0, 1.6f);
    if (hot && !selected) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return {a, b, pressed, hot};
}

// Text at a place, in a size of its own (wrapped when `wrap` is given).
static void tileText(ImVec2 at, const char* text, const ImVec4& c, float scale = 1.f, bool strong = false, float wrap = 0.f) {
    ImGui::PushFont(strong ? gSemibold : nullptr, ImGui::GetStyle().FontSizeBase * scale);
    ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), ImGui::GetFontSize(), at, col(c), text, nullptr, wrap);
    ImGui::PopFont();
}
static ImVec2 tileTextSize(const char* text, float scale, bool strong = false, float wrap = -1.f) {
    ImGui::PushFont(strong ? gSemibold : nullptr, ImGui::GetStyle().FontSizeBase * scale);
    const ImVec2 size = ImGui::CalcTextSize(text, nullptr, false, wrap);
    ImGui::PopFont();
    return size;
}
static void tileTip(const char* text) {
    ImGui::BeginTooltip();
    ImGui::PushTextWrapPos(em() * 24.f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
}
// A button as wide as its word, at a place.
static bool tileButton(const char* label, ImVec2 rightTop, bool primary, float* width = nullptr) {
    const float w = ImGui::CalcTextSize(T(label), nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2.f + em() * 0.8f;
    ImGui::SetCursorScreenPos(ImVec2(rightTop.x - w, rightTop.y));
    if (width) *width = w;
    return button(label, primary, w);
}

// "1.7B Compact": a Qwen3-TTS model without the family's name, which the page already says.
static std::string qwenTitle(const QwenModel& model) {
    return std::string(std::strncmp(model.name, "Qwen3-TTS ", 10) == 0 ? model.name + 10 : model.name) + " " + T(model.size);
}
static const QwenModelState* qwenStateOf(const QwenState& q, const std::string& id) {
    for (const QwenModelState& s : q.models)
        if (s.id == id) return &s;
    for (const QwenModelState& s : q.added)
        if (s.id == id) return &s;
    return nullptr;
}

// How the voice model is doing, in a few words (for the top of the page).
static std::string localStatus(const UiModel& m, ImVec4& color) {
    const Settings& c = m.cfg;
    color = kMuted;
    char b[240];
    if (c.localEngine == 5) {
        const QwenState& q = m.qwen;
        if (!q.error.empty()) { color = kDanger; return T("Something went wrong"); }
        if (q.loading) { color = kBusy; return T("Loading the model"); }
        if (!q.loaded.empty() && !q.onCard) { color = kDanger; return T("On the processor: too slow for live use"); }
        if (!q.loaded.empty()) {
            color = kVoices[2];
            const char* card = q.device.empty() ? T("the graphics card") : q.device.c_str();
            if (q.cardMb > 0) std::snprintf(b, sizeof(b), TF("Ready on %s, using %.1f GB"), card, double(q.cardMb) / 1024.0);
            else std::snprintf(b, sizeof(b), TF("Ready on %s"), card);
            return b;
        }
        return T("Not loaded");
    }
    if (c.localEngine == 4) {
        const ChatterState& ch = m.omniPack;
        if (!ch.error.empty()) { color = kDanger; return T("Something went wrong"); }
        if (ch.stage != kChatterInstalled) return T("Not installed");
        if (ch.loading) { color = kBusy; return T("Getting ready"); }
        if (ch.loaded && !ch.onCard) { color = kDanger; return T("On the processor: too slow for live use"); }
        if (ch.loaded) { color = kVoices[2]; return T("Ready on the graphics card"); }
        return T("Not loaded");
    }
    return std::string();
}

// The two voice models, side by side: press one to speak with it.
static void localEngineTiles(UiModel& m) {
    Settings& c = m.cfg;
    static const struct { int value; const char* name; const char* brief; const char* what; } kModels[] = {
        {5, "Qwen3-TTS", "Your own voice, cloned, in ten languages",
         "Your own voice, cloned from a few seconds of recording, in Chinese, English, French, German, Italian, Japanese, Korean, Portuguese, Russian and Spanish. "
         "About a second and a half a line. Comes in two sizes, so it fits small graphics cards too."},
        {4, "OmniVoice", "Your own voice, cloned, in every language",
         "Your own voice, cloned from a few seconds of recording, in every language CIMA Box translates to. A second or two a line. Needs a graphics card. For personal use only, not for making money."},
    };
    const float full = ImGui::GetContentRegionAvail().x, gapX = em() * 0.5f, px = em() * 0.8f;
    const float w = std::floor((full - gapX) * 0.5f);
    float briefH = 0.f;
    for (const auto& model : kModels) briefH = std::max(briefH, tileTextSize(T(model.brief), 0.86f, false, w - px * 2.f).y);
    const float h = em() * 2.45f + briefH;
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    for (int i = 0; i < 2; ++i) {
        const auto& model = kModels[i];
        const bool picked = c.localEngine == model.value;
        ImGui::SetCursorScreenPos(ImVec2(p0.x + (w + gapX) * float(i), p0.y));
        ImGui::PushID(model.value);
        const LvTile t = lvTile("##engine", w, h, picked);
        ImGui::PopID();
        if (t.pressed) c.localEngine = model.value;
        if (t.hot) tileTip(T(model.what));
        dl->PushClipRect(t.a, t.b, true);
        tileText(ImVec2(t.a.x + px, t.a.y + em() * 0.5f), T(model.name), kText, 1.05f, true);
        tileText(ImVec2(t.a.x + px, t.a.y + em() * 1.9f), T(model.brief), kMuted, 0.86f, false, w - px * 2.f);
        dl->PopClipRect();
        if (picked) stateWord(T("Active"), ImVec2(t.b.x - px, t.a.y + em() * 0.55f));
    }
    ImGui::SetCursorScreenPos(ImVec2(p0.x, p0.y + h));
    ImGui::Dummy(ImVec2(full, em() * 0.1f));
}

// Qwen3-TTS: how hard it may work. A profile picked for the graphics card, or every setting by hand.
static void qwenPerformance(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    const QwenState& q = m.qwen;
    const float full = ImGui::GetContentRegionAvail().x, gapX = em() * 0.5f, px = em() * 0.7f;
    if (!q.error.empty()) note(T(q.error.c_str()), kDanger);
    else if (!q.loaded.empty() && !q.onCard) note("Loaded on the processor, where a line takes longer to make than to say. Live use needs a graphics card.", kDanger);

    static const char* const kProfiles[] = {"Gaming", "Balanced", "Quality", "Custom"};
    static const char* const kProfileModel[] = {"0.6b-q4", "1.7b-q4", "1.7b-q8"};
    static const char* const kProfileNote[] = {
        "The small model: the least graphics memory, leaving the most to your game.",
        "The large model in its compact file: steadier, and closer to your voice.",
        "The large model at full precision. Uses the most graphics memory.",
        "Your own choice of model and settings, below.",
    };
    const int profile = std::max(0, std::min(3, c.omniProfile));
    fieldLabel("Performance");
    const int perRow = full > em() * 25.f ? 4 : 2;
    const float w = std::floor((full - gapX * float(perRow - 1)) / float(perRow)), h = em() * 4.55f;
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    for (int i = 0; i < 4; ++i) {
        ImGui::SetCursorScreenPos(ImVec2(p0.x + (w + gapX) * float(i % perRow), p0.y + (h + gapX) * float(i / perRow)));
        ImGui::PushID(i);
        const LvTile t = lvTile("##profile", w, h, profile == i);
        ImGui::PopID();
        if (t.pressed) c.omniProfile = i;
        const QwenModel* pm = findQwenModel(i < 3 ? kProfileModel[i] : m.qwenUse);
        const bool suits = m.pc.known && i == m.omniRecommended;
        dl->PushClipRect(t.a, ImVec2(t.b.x - em() * 0.3f, t.b.y), true);
        tileText(ImVec2(t.a.x + px, t.a.y + em() * 0.5f), T(kProfiles[i]), kText, 1.f, true);
        const std::string model = pm ? qwenTitle(*pm) : std::string(T(i == 3 ? "Your own model" : ""));
        tileText(ImVec2(t.a.x + px, t.a.y + em() * 1.85f), model.c_str(), kMuted, 0.85f);
        if (pm) {
            char mem[48];
            std::snprintf(mem, sizeof(mem), TF("%.1f GB memory"), double(pm->cardMb) / 1024.0);
            tileText(ImVec2(t.a.x + px, t.a.y + em() * 2.95f), mem, kMuted, 0.85f);
        }
        dl->PopClipRect();
        if (suits) dl->AddCircleFilled(ImVec2(t.b.x - em() * 0.75f, t.a.y + em() * 0.95f), em() * 0.2f, col(kBusy), 16);
        if (t.hot) tileTip(T(kProfileNote[i]));
    }
    ImGui::SetCursorScreenPos(ImVec2(p0.x, p0.y + (h + gapX) * float((3 / perRow) + 1) - gapX));
    ImGui::Dummy(ImVec2(full, em() * 0.1f));
    note(kProfileNote[profile]);
    if (m.pc.known && profile != 3) {
        char b[240];
        const char* card = m.pc.gpu.empty() ? T("none found") : m.pc.gpu.c_str();
        if (profile == m.omniRecommended) std::snprintf(b, sizeof(b), TF("The one that suits this PC's graphics card (%s)."), card);
        else std::snprintf(b, sizeof(b), TF("%s suits this PC's graphics card best (%s)."), T(kProfiles[m.omniRecommended]), card);
        note(b, profile == m.omniRecommended ? kMuted : kBusy);
    }

    const QwenModel* use = findQwenModel(m.qwenUse);
    const QwenModelState* useState = qwenStateOf(q, m.qwenUse);
    if (use && m.pc.known && m.pc.gpuBytes > 0) {  // will it fit on this card?
        const double cardGb = double(m.pc.gpuBytes) / 1073741824.0, needGb = double(use->cardMb) / 1024.0;
        char b[240];
        if (needGb > cardGb) {
            std::snprintf(b, sizeof(b), TF("This model takes about %.1f GB of graphics memory, and this card has %.0f GB. Pick a smaller one."), needGb, cardGb);
            note(b, kDanger);
        } else if (needGb > cardGb * 0.6) {
            std::snprintf(b, sizeof(b), TF("This model takes %.1f of this card's %.0f GB, which leaves little for a game."), needGb, cardGb);
            note(b, kBusy);
        }
    }
    if (use && useState && useState->stage == kQwenNone) {
        gap(0.2f);
        char label[120];
        std::snprintf(label, sizeof(label), TF("Download %s %s (%.1f GB)"), use->name, T(use->size), use->gb);
        if (button(label, true, full)) act.qwenGet = use->id;
        note("Needs a graphics card from the last few years (NVIDIA, AMD or Intel) and a hearing model, on the Hearing tab. Nothing is downloaded until you press this.");
    }
    if (profile == 3) {
        fieldLabel("Custom settings");
        toggleRow("Run on the graphics card", &c.qwenOnCard);
        note("Off runs it on the processor, where a line takes longer to make than to say.");
        toggleRow("Continue from my recording", &c.qwenCloser);
        note("The speech picks up where your recording leaves off, which follows your voice more closely. Off clones from the sound of the voice alone, a little faster.");
        sliderF("Variation", &c.qwenTemp, 0.5f, 1.3f, "%.2f");
        note("How freely each sound is picked (temperature). Lower is steadier and slower-spoken; higher is livelier and less predictable.");
        sliderF("Top-p", &c.qwenTopP, 0.5f, 1.f, "%.2f");
        sliderI("Top-k", &c.qwenTopK, 10, 100, "%d");
        note("Both narrow the choice of sounds to the likeliest ones. Lower values are safer and flatter.");
        sliderF("Repetition penalty", &c.qwenRepeat, 1.f, 1.3f, "%.2f");
        note("Keeps it from dwelling on one sound. Raise it a little if lines trail off or stutter.");
        if (button("Back to the makers' settings", false, full)) {
            const QwenSampling d;
            c.qwenTemp = d.temperature;
            c.qwenTopP = d.topP;
            c.qwenTopK = d.topK;
            c.qwenRepeat = d.repeatPenalty;
            c.qwenCloser = c.qwenOnCard = true;
        }
    }
    gap(0.3f);
    note("Speaks Chinese, English, French, German, Italian, Japanese, Korean, Portuguese, Russian and Spanish. "
         "Made by Alibaba's Qwen team, and run by llama.cpp. Clone your own voice, or one you have permission to use.");
}

// One model as a card: its name and size, how much of the graphics card it takes, and the one thing to press.
static void qwenModelCard(UiModel& m, UiActions& act, const QwenModelState& s, const std::string& title, const std::string& sub, int cardMb, const char* blurb) {
    Settings& c = m.cfg;
    const bool inUse = m.qwenUse == s.id, loading = s.stage == kQwenDownloading;
    const float full = ImGui::GetContentRegionAvail().x, px = em() * 0.85f;
    const float h = em() * (s.error.empty() ? 4.5f : 5.7f);
    ImGui::PushID(s.id.c_str());
    const LvTile t = lvTile("##card", full, h, inUse && s.stage == kQwenInstalled, false);
    const ImVec2 after(t.a.x, t.b.y);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const bool hot = ImGui::IsMouseHoveringRect(t.a, t.b) && ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    const float rightX = t.b.x - px, actionsW = em() * 7.5f;
    dl->PushClipRect(t.a, ImVec2(rightX - actionsW, t.b.y), true);
    tileText(ImVec2(t.a.x + px, t.a.y + em() * 0.55f), title.c_str(), kText, 1.f, true);
    tileText(ImVec2(t.a.x + px, t.a.y + em() * 1.85f), sub.c_str(), kMuted, 0.86f);
    dl->PopClipRect();
    const float lineY = t.a.y + em() * 3.15f;
    if (loading) {  // how far the download is
        const float f = s.total ? float(std::min(1.0, double(s.got) / double(s.total))) : 0.f;
        const float bw = full - px * 2.f - em() * 3.f, bh = std::max(3.f, em() * 0.32f);
        dl->AddRectFilled(ImVec2(t.a.x + px, lineY + em() * 0.3f), ImVec2(t.a.x + px + bw, lineY + em() * 0.3f + bh), col(kFieldActive), bh * 0.5f);
        dl->AddRectFilled(ImVec2(t.a.x + px, lineY + em() * 0.3f), ImVec2(t.a.x + px + bw * f, lineY + em() * 0.3f + bh), col(kSignal), bh * 0.5f);
        char pct[16];
        std::snprintf(pct, sizeof(pct), "%d%%", int(f * 100.f));
        tileText(ImVec2(rightX - tileTextSize(pct, 0.86f).x, lineY - em() * 0.05f), pct, kBusy, 0.86f);
    } else if (cardMb > 0) {  // how much of the graphics card's memory it takes
        float x = t.a.x + px;
        if (m.pc.known && m.pc.gpuBytes > 0) {
            const float f = float(double(cardMb) * 1048576.0 / double(m.pc.gpuBytes));
            const float bw = em() * 6.f, bh = std::max(3.f, em() * 0.32f), by = lineY + em() * 0.3f;
            dl->AddRectFilled(ImVec2(x, by), ImVec2(x + bw, by + bh), col(kFieldActive), bh * 0.5f);
            dl->AddRectFilled(ImVec2(x, by), ImVec2(x + bw * std::min(1.f, f), by + bh), col(f > 1.f ? kDanger : f > 0.6f ? kBusy : kVoices[2]), bh * 0.5f);
            x += bw + em() * 0.6f;
        }
        char mem[96];
        std::snprintf(mem, sizeof(mem), TF("%.1f GB of graphics memory"), double(cardMb) / 1024.0);
        dl->PushClipRect(t.a, ImVec2(rightX, t.b.y), true);
        tileText(ImVec2(x, lineY - em() * 0.05f), mem, kMuted, 0.86f);
        dl->PopClipRect();
    }
    if (!s.error.empty()) {
        dl->PushClipRect(t.a, ImVec2(rightX, t.b.y), true);
        tileText(ImVec2(t.a.x + px, t.a.y + em() * 4.3f), T(s.error.c_str()), kDanger, 0.86f);
        dl->PopClipRect();
    }
    // At the right: the one thing to press, and the quiet way out under it.
    const ImVec2 at(rightX, t.a.y + em() * 0.5f);
    if (loading) {
        if (tileButton("Stop", at, false)) act.qwenStop = s.id;
    } else if (s.stage == kQwenInstalled) {
        if (inUse) {
            stateWord(T("In use"), ImVec2(rightX, t.a.y + em() * 0.65f));
        } else if (tileButton("Use", at, true)) {  // (a model picked by hand is the Custom profile)
            c.omniProfile = 3;
            c.qwenModel = s.id;
        }
        if (hot) {
            const char* word = T("Remove");
            if (textLink("##remove", word, ImVec2(rightX - ImGui::CalcTextSize(word).x, t.a.y + em() * 2.85f), false)) act.qwenRemove = s.id;
        }
    } else if (tileButton("Download", at, false)) {
        act.qwenGet = s.id;
    }
    if (blurb && hot && ImGui::GetMousePos().x < rightX - actionsW) tileTip(T(blurb));
    ImGui::PopID();
    ImGui::SetCursorScreenPos(after);
    ImGui::Dummy(ImVec2(full, em() * 0.15f));
}

// Qwen3-TTS: every model there is, the fine-tuned ones that were added, and the way to remove it all.
static void qwenModels(UiModel& m, UiActions& act) {
    const QwenState& q = m.qwen;
    const float full = ImGui::GetContentRegionAvail().x, half = (full - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    note("Download only what you'll use. Press Use to speak with a model.");
    gap(0.2f);
    for (const QwenModel& model : qwenCatalog()) {
        const QwenModelState* s = qwenStateOf(q, model.id);
        if (!s) continue;
        char sub[96];
        std::snprintf(sub, sizeof(sub), TF(s->stage == kQwenInstalled ? "%.1f GB on this PC" : "%.1f GB download"), model.gb);
        qwenModelCard(m, act, *s, qwenTitle(model), sub, model.cardMb, model.blurb);
    }
    if (!q.added.empty()) {
        fieldLabel("Fine-tuned on your recordings");
        for (const QwenModelState& mine : q.added) {
            char sub[96];
            std::snprintf(sub, sizeof(sub), TF("%.1f GB on this PC"), double(mine.bytes) / 1e9);
            qwenModelCard(m, act, mine, mine.id.size() > 6 ? mine.id.substr(6) : mine.id, sub, 0, nullptr);
        }
    }
    if (q.diskBytes > 0) {
        gap(0.4f);
        if (m.qwenAsk) {
            note("Remove Qwen3-TTS from this PC? Every model file and its engine are deleted. Your recordings stay.", kSignal);
            if (button("Remove", true, half)) {
                act.qwenRemoveAll = true;
                m.qwenAsk = false;
            }
            ImGui::SameLine();
            if (button("Keep", false, half)) m.qwenAsk = false;
        } else {
            char label[96];
            std::snprintf(label, sizeof(label), T("Uninstall Qwen3-TTS (%.1f GB)"), double(q.diskBytes) / 1e9);
            if (button(label, false, full)) m.qwenAsk = true;
        }
    }
}

// Qwen3-TTS: the recording it speaks with, what that recording says, and whether your tone picks the take.
static void qwenVoicePanel(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    const float full = ImGui::GetContentRegionAvail().x;
    const QwenModelState* useState = qwenStateOf(m.qwen, m.qwenUse);
    if (!useState || useState->stage != kQwenInstalled) {
        note("Download a model first, on the Voice model tab.", kText);
        return;
    }
    fieldLabel("Voice");
    voiceCombo(m);
    if (button(m.previewing == "local" ? "Stop" : "Preview", true, full)) m.previewWanted = m.previewing == "local" ? "stop" : "local";
    const std::string& voice = m.matchPack.voiceName;
    if (!voice.empty()) {
        // The recording's words: heard by the hearing model, and corrected here when it got them wrong.
        static bool editing = false;  // (as of the frame before)
        if (m.qwenWordsOf != voice || (!editing && m.qwenWordsEdit != m.omniPack.voiceText)) {
            m.qwenWordsOf = voice;
            m.qwenWordsEdit = m.omniPack.voiceText;
        }
        fieldLabel("What the recording says");
        ImGui::PushTextWrapPos(0.f);
        ImGui::InputTextMultiline("##qwenwords", &m.qwenWordsEdit, ImVec2(full, ImGui::GetTextLineHeight() * 4.6f), ImGuiInputTextFlags_WordWrap);
        ImGui::PopTextWrapPos();
        editing = ImGui::IsItemActive();
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            act.qwenWordsOf = voice;
            act.qwenWords = m.qwenWordsEdit;
        }
        note(m.omniPack.voiceText.empty()
                 ? "Not written down yet. The hearing model does it at the first line, or type the words here. With them, the voice follows your recording more closely."
                 : "Correct anything that isn't what you said. The voice follows your recording more closely when these words match it.");
    } else {
        note("Speaking in the model's own voice. Record yours, on the right, to sound like you.");
    }
    gap(0.3f);
    toggleRow("Carry my emotion", &c.emotion);
    note("Your tone picks the matching recording. A line you say loud and bright is spoken from your Excited take, a quiet one from your Quiet take. Record them in the voice studio. Laughs and sighs aren't carried over by this model.");
}

// Fine-tuning, in the order it is done: the recordings, the settings, then the training and adding what it made.
// The training itself runs outside CIMA Box.
static void qwenTuneStep(UiModel& m, UiActions& act, int step, bool& toVoiceTab) {
    Settings& c = m.cfg;
    const QwenState& q = m.qwen;
    const float full = ImGui::GetContentRegionAvail().x, gapX = em() * 0.5f, px = em() * 0.8f;
    const std::string& voice = m.matchPack.voiceName;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (step == 0) {
        if (voice.empty()) {
            note("Pick one of your recordings as the voice first: the training is for that voice.", kBusy);
            if (button("Go to My voice", true, full)) toVoiceTab = true;
            return;
        }
        const std::string family = QwenVoice::voiceFamily(voice);
        std::vector<const std::string*> names;
        for (const std::string& one : m.matchPack.voices)
            if (QwenVoice::voiceFamily(one) == family) names.push_back(&one);
        // The voice and how many recordings it has, large.
        const float h = em() * 4.4f;
        const LvTile t = lvTile("##tunevoice", full, h, false, false);
        char count[16];
        std::snprintf(count, sizeof(count), "%d", int(names.size()));
        tileText(ImVec2(t.a.x + px, t.a.y + em() * 0.55f), count, kText, 2.f, true);
        const float cw = tileTextSize(count, 2.f, true).x + em() * 0.7f;
        dl->PushClipRect(t.a, ImVec2(t.b.x - px * 0.5f, t.b.y), true);
        tileText(ImVec2(t.a.x + px + cw, t.a.y + em() * 0.75f), family.c_str(), kText, 1.f, true);
        tileText(ImVec2(t.a.x + px + cw, t.a.y + em() * 2.05f), T(names.size() == 1 ? "recording of this voice" : "recordings of this voice"), kMuted, 0.86f);
        dl->PopClipRect();
        ImGui::SetCursorScreenPos(ImVec2(t.a.x, t.b.y));
        ImGui::Dummy(ImVec2(full, em() * 0.2f));
        for (size_t i = 0; i < names.size() && i < 6; ++i) {
            ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.9f);
            ImGui::TextColored(*names[i] == voice ? kText : kMuted, "%s", names[i]->c_str());
            ImGui::PopFont();
        }
        if (names.size() > 6) {
            char more[48];
            std::snprintf(more, sizeof(more), TF("and %d more"), int(names.size()) - 6);
            note(more);
        }
        gap(0.2f);
        char b[400];
        std::snprintf(b, sizeof(b), TF("Every recording named after it is used (%s 2, %s 3...), with its Excited and Quiet takes, each with the words heard in it."), family.c_str(), family.c_str());
        note(b);
        note("A few minutes of speech is a good start: the more recordings, the better.");
        if (button("Record more in the voice studio", false, full)) gVoiceStudio = true;
    }
    if (step == 1) {
        fieldLabel("Model to start from");
        static const struct { const char* name; const char* what; } kSizes[] = {
            {"0.6B", "The small model. Needs about 15 GB of free disk space."},
            {"1.7B", "The large model. Needs about 30 GB of free disk space."},
        };
        const float w = std::floor((full - gapX) * 0.5f);
        float whatH = 0.f;
        for (const auto& size : kSizes) whatH = std::max(whatH, tileTextSize(T(size.what), 0.86f, false, w - px * 2.f).y);
        const float h = em() * 2.4f + whatH;
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        for (int i = 0; i < 2; ++i) {
            ImGui::SetCursorScreenPos(ImVec2(p0.x + (w + gapX) * float(i), p0.y));
            ImGui::PushID(i);
            const LvTile t = lvTile("##tunesize", w, h, c.tuneLarge == (i == 1));
            ImGui::PopID();
            if (t.pressed) c.tuneLarge = i == 1;
            dl->PushClipRect(t.a, t.b, true);
            tileText(ImVec2(t.a.x + px, t.a.y + em() * 0.5f), kSizes[i].name, kText, 1.05f, true);
            tileText(ImVec2(t.a.x + px, t.a.y + em() * 1.85f), T(kSizes[i].what), kMuted, 0.86f, false, w - px * 2.f);
            dl->PopClipRect();
        }
        ImGui::SetCursorScreenPos(ImVec2(p0.x, p0.y + h));
        ImGui::Dummy(ImVec2(full, em() * 0.1f));
        sliderI("Times through the recordings", &c.tuneEpochs, 1, 20, "%d");
        sliderI("Recordings per step", &c.tuneBatch, 1, 16, "%d");
        static const char* const kRateWords[5] = {"Gentlest", "Gentle", "Medium", "Default", "Strongest"};
        static const char* const kRateNumbers[5] = {"0.000002", "0.000005", "0.00001", "0.00002", "0.00005"};
        int rate = std::max(0, std::min(4, c.tuneLr));
        sliderHeader("Learning rate", kRateNumbers[rate]);
        if (segmented("##tunerate", kRateWords, 5, &rate, full)) c.tuneLr = rate;
        gap(0.2f);
        note("The settings of the Qwen team's training. More times through and a higher learning rate change the voice more, and past a point make it worse: start with these.");
        const QwenTune d;
        const bool changed = c.tuneEpochs != d.epochs || c.tuneBatch != d.batch || c.tuneLr != 3;
        ImGui::BeginDisabled(!changed);
        if (button("Back to the makers' settings", false, full)) {
            c.tuneEpochs = d.epochs;
            c.tuneBatch = d.batch;
            c.tuneLr = 3;
        }
        ImGui::EndDisabled();
    }
    if (step == 2) {
        note("The training runs outside CIMA Box, with the Qwen team's own training code. CIMA Box prepares the folder it needs, and loads the model that comes out.");
        chip("NVIDIA graphics card", kBusy);
        chip("Python 3.10 or newer", kBusy);
        ImGui::BeginDisabled(q.tuneBusy || voice.empty());
        if (button("Create the training folder", true, full)) act.qwenTuneWrite = true;
        ImGui::EndDisabled();
        if (q.tuneBusy) note("Working on it.", kBusy);
        else if (!q.tuneNote.empty()) note(T(q.tuneNote.c_str()), q.tuneFailed ? kDanger : kText);
        else if (voice.empty()) note("Pick a voice first, in step 1.");
        if (!q.tuneFolder.empty()) {
            if (button("Open the folder", false, full)) act.qwenTuneOpen = true;
            note("\"Read me first\" in that folder has the steps to run the training.");
        }
        gap(0.5f);
        {
            const ImVec2 p = ImGui::GetCursorScreenPos();
            dl->AddLine(p, ImVec2(p.x + full, p.y), col(kLine));
        }
        gap(0.5f);
        note("When the training has finished, add the model it made. It then appears on the Voice model tab.", kText);
        ImGui::BeginDisabled(q.tuneBusy);
        if (button("Add a fine-tuned model", false, full)) act.qwenTuneAdd = true;
        ImGui::EndDisabled();
        if (!q.added.empty()) {
            char b[96];
            std::snprintf(b, sizeof(b), TF(q.added.size() == 1 ? "%d fine-tuned model added." : "%d fine-tuned models added."), int(q.added.size()));
            note(b);
        }
    }
}

// The setup's voice model part: the two models to pick from, then what the picked one needs.
void setupLocalModel(UiModel& m, UiActions& act) {
    localEngineTiles(m);
    if (m.cfg.localEngine == 5) {
        qwenPerformance(m, act);
        const QwenModel* use = findQwenModel(m.qwenUse);
        const QwenModelState* s = qwenStateOf(m.qwen, m.qwenUse);
        if (use && s && s->stage != kQwenNone) {  // downloading, or there already
            char sub[96];
            std::snprintf(sub, sizeof(sub), TF(s->stage == kQwenInstalled ? "%.1f GB on this PC" : "%.1f GB download"), use->gb);
            qwenModelCard(m, act, *s, qwenTitle(*use), sub, use->cardMb, nullptr);
        }
    } else if (m.cfg.localEngine == 4) {
        runOnThisPc(m, act, 1);
    }
}

void localPage(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    enum { kTabModel = 0, kTabVoice = 1, kTabTune = 2, kTabHear = 3 };
    static int tab = kTabModel;
    static const bool forTest = [] {  // (for tests: a picture of one tab)
        if (std::getenv("CIMA_TEST_TUNE")) tab = kTabTune;
        if (const char* v = std::getenv("CIMA_TEST_LOCAL_TAB")) tab = std::max(0, std::min(3, std::atoi(v)));
        return true;
    }();
    (void)forTest;
    const bool qwen = c.localEngine == 5;
    // "Find a setting" opens the tab the setting is on.
    if (gJump.want == "Hearing your words") tab = kTabHear;
    if (gJump.want == "Sounding like you" || gJump.want == "Match my voice") tab = kTabVoice;
    if (!qwen && tab == kTabTune) tab = kTabModel;

    const char* names[4];
    int ids[4], count = 0, at = 0;
    static const char* const kTabNames[] = {"Voice model", "My voice", "Fine-tuning", "Hearing"};
    names[count] = kTabNames[kTabModel]; ids[count++] = kTabModel;
    names[count] = kTabNames[kTabVoice]; ids[count++] = kTabVoice;
    if (qwen) { names[count] = kTabNames[kTabTune]; ids[count++] = kTabTune; }
    names[count] = kTabNames[kTabHear]; ids[count++] = kTabHear;
    for (int i = 0; i < count; ++i)
        if (ids[i] == tab) at = i;
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float tabsW = std::min(avail.x, em() * (qwen ? 30.f : 23.f)), rowH = ImGui::GetFrameHeight();
    if (segmented("##localtab", names, count, &at, tabsW)) tab = ids[at];
    {   // At the right of the tabs: how the voice model is doing.
        ImVec4 color;
        const std::string status = localStatus(m, color);
        // (At the far right: the way out when a model is stuck.)
        const float outW = ImGui::CalcTextSize(T("Press again to close CIMA Box")).x + ImGui::GetStyle().FramePadding.x * 2.f + em() * 0.8f;
        const bool outFits = avail.x - tabsW > outW + em() * 1.5f;
        if (outFits) {
            ImGui::SetCursorScreenPos(ImVec2(origin.x + avail.x - outW, origin.y));
            unloadAndCloseButton(act, outW);
            if (ImGui::IsItemHovered()) tileTip(T("Ends every model and engine CIMA Box runs on this PC, saves your settings, and closes. Everything loads afresh the next time you start it."));
            ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + rowH));
            ImGui::Dummy(ImVec2(0, 0));
        }
        const float room = avail.x - tabsW - em() * 2.4f - (outFits ? outW + em() * 1.2f : 0.f);
        if (!status.empty() && room > em() * 7.f) {
            const ImVec2 ts = tileTextSize(status.c_str(), 0.92f);
            const float w = std::min(ts.x, room), x = origin.x + avail.x - w - (outFits ? outW + em() * 1.2f : 0.f);
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddCircleFilled(ImVec2(x - em() * 0.75f, origin.y + rowH * 0.5f), em() * 0.24f, col(color), 16);
            dl->PushClipRect(ImVec2(x, origin.y), ImVec2(x + w, origin.y + rowH), true);
            tileText(ImVec2(x, origin.y + (rowH - ts.y) * 0.5f), status.c_str(), color.x == kMuted.x && color.y == kMuted.y && color.z == kMuted.z ? kMuted : kText, 0.92f);
            dl->PopClipRect();
        }
    }
    gap(0.5f);

    const float gapW = em() * 1.2f;
    ImVec2 top = ImGui::GetCursorScreenPos();
    // A panel is as tall as what is in it, up to the bottom of the page; past that it scrolls.
    static std::map<std::string, float> heights;  // how tall each panel's contents were, the frame before
    const char* open = "";
    const auto panel = [&](const char* id, float x, float w, const char* title) {
        ImGui::SetCursorScreenPos(ImVec2(top.x + x, top.y));
        const float room = std::max(em() * 8.f, origin.y + avail.y - top.y);
        const bool tall = heights[id] > room;
        beginPanel(id, ImVec2(w, room), title, !tall);
        open = id;
    };
    const auto endPanel = [&] {
        heights[open] = ImGui::GetCursorPosY() + em() * 0.9f;
        ImGui::EndChild();
    };
    bool toVoiceTab = false;
    if (tab == kTabModel) {
        const float leftW = std::floor((avail.x - gapW) * 0.5f), rightW = avail.x - leftW - gapW;
        panel("lvmodel", 0, leftW, "Voice model");
        note("The voice model Local Voice speaks with. Press one to use it.");
        gap(0.2f);
        localEngineTiles(m);
        if (qwen) qwenPerformance(m, act);
        endPanel();
        panel("lvmodels", leftW + gapW, rightW, qwen ? "Models" : "OmniVoice");
        if (qwen) qwenModels(m, act);
        else runOnThisPc(m, act, 1);
        endPanel();
    } else if (tab == kTabVoice) {
        const float leftW = std::floor((avail.x - gapW) * 0.5f), rightW = avail.x - leftW - gapW;
        if (qwen) {
            panel("lvvoice", 0, leftW, "The voice it speaks with");
            qwenVoicePanel(m, act);
            endPanel();
        }
        panel("lvmatch", qwen ? leftW + gapW : 0, qwen ? rightW : leftW, "Sounding like you");
        if (kCloneLocally || clonesVoice(c.localEngine)) runOnThisPc(m, act, 2);
        else note("The quick voices can't be made to sound like you. Pick OmniVoice on the Voice model tab to clone a recording of your voice.", kText);
        endPanel();
    } else if (tab == kTabTune) {
        note("Cloning copies your voice from one recording, at once. Fine-tuning goes further: it trains the model itself on many recordings of you.", kText);
        gap(0.3f);
        top = ImGui::GetCursorScreenPos();
        const float colW = std::floor((avail.x - gapW * 2.f) / 3.f);
        static const char* const kSteps[] = {"1. Your recordings", "2. Training settings", "3. Train and add"};
        static const char* const kStepIds[] = {"lvtune0", "lvtune1", "lvtune2"};
        for (int i = 0; i < 3; ++i) {
            panel(kStepIds[i], (colW + gapW) * float(i), i == 2 ? avail.x - (colW + gapW) * 2.f : colW, kSteps[i]);
            qwenTuneStep(m, act, i, toVoiceTab);
            endPanel();
        }
    } else {
        const float leftW = std::floor((avail.x - gapW) * 0.5f), rightW = avail.x - leftW - gapW;
        panel("lvhear", 0, leftW, "Hearing your words");
        runOnThisPc(m, act, 0);
        endPanel();
        panel("lvhearmore", leftW + gapW, rightW, "Good to know");
        runOnThisPc(m, act, 3);
        endPanel();
    }
    if (toVoiceTab) tab = kTabVoice;
    voiceStudio(m, act);
}

void featuresPage(UiModel& m, UiActions& act) {
    const float gapW = em() * 1.6f;
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float colW = std::floor((avail.x - gapW * 2) / 3.f);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    beginPanel("fxtalk", ImVec2(colW, avail.y), "Talking");
    featuresTalking(m, act);
    ImGui::EndChild();
    ImGui::SetCursorScreenPos(ImVec2(origin.x + colW + gapW, origin.y));
    beginPanel("fxhear", ImVec2(colW, avail.y), "Hearing and reading");
    featuresHearing(m, act);
    ImGui::EndChild();
    ImGui::SetCursorScreenPos(ImVec2(origin.x + (colW + gapW) * 2, origin.y));
    beginPanel("fxmore", ImVec2(avail.x - (colW + gapW) * 2, avail.y), "Handy");
    featuresMore(m, act);
    ImGui::EndChild();
}


// ---------------------------------------------------------------- screen translation windows

// The notice before screen translation is first switched on. The box must be ticked.
void screenNoticeWindow(UiModel& m) {
    if (!m.screenNotice) return;
    if (!ImGui::IsPopupOpen("##screennotice")) ImGui::OpenPopup("##screennotice");
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowSize(ImVec2(std::min(em() * 40.f, vp->Size.x * 0.94f), vp->Size.y * 0.9f));
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x * 0.5f, vp->Pos.y + vp->Size.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(em() * 1.4f, em() * 1.1f));
    if (ImGui::BeginPopupModal("##screennotice", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove)) {
        ImGui::BeginChild("noticebody", ImVec2(0, ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeight() * 2.6f), 0,
                          ImGuiWindowFlags_NoBackground);
        heading("Before you use screen translation", 1.45f);
        gap(0.4f);
        ImGui::PushStyleColor(ImGuiCol_Text, kDanger);
        heading("Never capture private or sensitive information", 1.12f);
        ImGui::PopStyleColor();
        auto para = [](const char* t, const ImVec4& c = kText) {
            ImGui::PushStyleColor(ImGuiCol_Text, c);
            ImGui::PushTextWrapPos(0.f);
            ImGui::TextUnformatted(T(t));
            ImGui::PopTextWrapPos();
            ImGui::PopStyleColor();
        };
        auto bullet = [](const char* t) {
            ImGui::TextColored(kDanger, "  -");
            ImGui::SameLine();
            ImGui::PushTextWrapPos(0.f);
            ImGui::TextUnformatted(T(t));
            ImGui::PopTextWrapPos();
        };
        para("Screen translation takes a picture of the app you choose. Anything visible in that app can end up in the picture, including things you didn't mean to capture.");
        gap(0.2f);
        para("Do NOT use it on anything showing:");
        bullet("Passwords, keys, codes or login screens");
        bullet("Bank, card or payment details");
        bullet("Private messages, DMs or emails");
        bullet("Your real name, address, phone number or other personal details");
        bullet("Anyone else's personal or private information");
        gap(0.2f);
        para("If you use AI reading, the picture is sent to that AI service (Claude, Gemini or OpenAI) and handled under their privacy rules, not CIMA Box's. Once it's sent, CIMA Box can't take it back. If you wouldn't post it publicly, don't capture it.", kBusy);
        subheading("It can use extra tokens");
        bullet("Windows reader (the default): reads the text on your PC. Free; only the translation uses tokens, like normal.");
        bullet("AI reading: the picture itself is sent to the AI, and pictures cost much more than text. One capture can cost as much as dozens of spoken lines.");
        bullet("Watch a chat box with AI reading keeps sending pictures as long as it's on. It can use up a free plan's daily limit quickly and adds to your spending. Your spending limit still applies.");
        subheading("The Windows reader only knows some languages");
        para("It can read: Arabic, Bosnian, Bulgarian, Chinese (Simplified and Traditional), Croatian, Czech, Danish, Dutch, English, Finnish, French, German, Greek, Hungarian, Italian, Japanese, Korean, Norwegian, Polish, Portuguese, Romanian, Russian, Serbian, Slovak, Slovenian, Spanish, Swedish and Turkish.");
        para("It can't read Hindi, Thai, Vietnamese, Indonesian, Hebrew, Ukrainian, Persian or Tagalog, among others. For those, use AI reading. Each language also has to be installed in Windows first (Settings > Time & language > Language).", kMuted);
        subheading("Good to know");
        bullet("It only captures the app you picked, only when you press the button or key (or while Watch is on).");
        bullet("Pictures are never saved or written to the log.");
        bullet("It never touches the game's files or memory. For competitive games, check their rules about screen capture.");
        bullet("Respect other people's privacy: their messages are theirs.");
        ImGui::EndChild();
        gap(0.2f);
        ImGui::Checkbox(T("I understand. I won't capture private or sensitive information."), &m.screenNoticeTicked);
        bool ok = false, cancel = false;
        const float bw = em() * 9.f;
        ImGui::BeginDisabled(!m.screenNoticeTicked);
        ok = button("I understand", true, bw);
        ImGui::EndDisabled();
        ImGui::SameLine();
        cancel = button("Cancel##notice", false, bw);
        if (ok) {
            m.cfg.screen.agreed = true;
            m.cfg.screen.on = true;
        }
        if (ok || cancel) {
            m.screenNotice = false;
            m.screenNoticeTicked = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
}

// Once, after the setup (or after updating from a version that didn't have it): CIMA Box runs on
// the person's own accounts, so what it uses is theirs to watch. Friendly, short, and one button.
void usageNoticeWindow(UiModel& m, bool inSetup) {
    const bool due = m.cfg.usageNotice < kUsageNotice && !inSetup;
    if (!due && !m.showUsageNotice) return;
    if (!ImGui::IsPopupOpen("##usagenotice")) ImGui::OpenPopup("##usagenotice");
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowSize(ImVec2(std::min(em() * 36.f, vp->Size.x * 0.92f), 0.f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(vp->Size.x * 0.92f, vp->Size.y * 0.92f));
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x * 0.5f, vp->Pos.y + vp->Size.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(em() * 1.6f, em() * 1.3f));
    if (ImGui::BeginPopupModal("##usagenotice", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove)) {
        auto para = [](const char* t, const ImVec4& c = kText) {
            ImGui::PushStyleColor(ImGuiCol_Text, c);
            ImGui::PushTextWrapPos(0.f);
            ImGui::TextUnformatted(T(t));
            ImGui::PopTextWrapPos();
            ImGui::PopStyleColor();
        };
        auto bullet = [](const char* t) {
            ImGui::TextColored(kSignal, "  -");
            ImGui::SameLine();
            ImGui::PushTextWrapPos(0.f);
            ImGui::TextUnformatted(T(t));
            ImGui::PopTextWrapPos();
        };
        heading("One thing before you start", 1.45f);
        gap(0.5f);
        para("CIMA Box is free, and it runs on your own accounts: ElevenLabs, and DeepL, Claude, Gemini or OpenAI if you add them. Whatever it uses is charged by those services to your keys.");
        gap(0.4f);
        para("So please keep an eye on it:");
        bullet("Voices, captions and translations use credits or tokens for as long as they're switched on. Switch off what you aren't using.");
        bullet("Some settings use a lot more: Listen left running, Captions while they talk, Hear them in my ear, Best translations and AI screen reading.");
        bullet("Set a spending limit in Settings > Accounts, and look at what's left at the bottom left now and then.");
        bullet("If you share a key with friends, what they use counts on your account too.");
        gap(0.4f);
        para("The maker of CIMA Box isn't responsible for charges, used-up credits or tokens, or anything else that comes from using it. You choose the settings, so you use it at your own risk.", kMuted);
        gap(0.7f);
        const bool ok = button("Got it", true, em() * 8.f);
        ImGui::SameLine();
        const bool limit = button("Set a spending limit", false, std::max(em() * 11.f, ImGui::CalcTextSize(T("Set a spending limit")).x + em() * 1.6f));
        if (ok || limit) {
            m.cfg.usageNotice = kUsageNotice;
            m.showUsageNotice = false;
            if (limit) findJumpTo(m, "Spending limit");
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
}

// The picture that was taken: drag on it to pick the part to read, then translate.
void screenPreviewWindow(UiModel& m, UiActions& act) {
    ScreenShot& s = m.shot;
    if (!s.show) return;
    if (!ImGui::IsPopupOpen("##screenpreview")) ImGui::OpenPopup("##screenpreview");
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowSize(ImVec2(vp->Size.x * 0.92f, vp->Size.y * 0.9f));
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x * 0.5f, vp->Pos.y + vp->Size.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(em() * 1.2f, em() * 1.0f));
    if (ImGui::BeginPopupModal("##screenpreview", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove)) {
        heading("Screen translation", 1.3f);
        ImGui::SameLine();
        ImGui::TextColored(kMuted, "%s", s.app.c_str());
        note("Drag on the picture to pick the part to read, like the chat box. Nothing is sent until you press Translate.");
        const float sideW = std::max(em() * 18.f, ImGui::GetContentRegionAvail().x * 0.34f);
        const float footH = ImGui::GetFrameHeight() + em() * 0.6f;
        const ImVec2 room(ImGui::GetContentRegionAvail().x - sideW - em(), ImGui::GetContentRegionAvail().y - footH);
        // ---- the picture, with the chosen part outlined
        float w = room.x, h = s.width > 0 ? w * float(s.height) / float(s.width) : 0.f;
        if (h > room.y) { h = room.y; w = s.height > 0 ? h * float(s.width) / float(s.height) : 0.f; }
        const ImVec2 top = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("##pic", ImVec2(std::max(1.f, room.x), std::max(1.f, room.y)));
        const ImVec2 a(top.x + (room.x - w) * 0.5f, top.y + (room.y - h) * 0.5f);  // centred in its room
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (s.texture) dl->AddImage(ImTextureRef(ImTextureID(s.texture)), a, ImVec2(a.x + w, a.y + h));
        static ImVec2 dragFrom;
        if (ImGui::IsItemActivated()) dragFrom = ImGui::GetIO().MousePos;
        if (ImGui::IsItemActive() && w > 0 && h > 0) {
            const ImVec2 b = ImGui::GetIO().MousePos;
            auto nx = [&](float x) { return clamp01((x - a.x) / w); };
            auto ny = [&](float y) { return clamp01((y - a.y) / h); };
            const float x0 = std::min(nx(dragFrom.x), nx(b.x)), x1 = std::max(nx(dragFrom.x), nx(b.x));
            const float y0 = std::min(ny(dragFrom.y), ny(b.y)), y1 = std::max(ny(dragFrom.y), ny(b.y));
            if (x1 - x0 > 0.02f && y1 - y0 > 0.02f) { s.crop[0] = x0; s.crop[1] = y0; s.crop[2] = x1; s.crop[3] = y1; }
        }
        const ImVec2 c0(a.x + s.crop[0] * w, a.y + s.crop[1] * h), c1(a.x + s.crop[2] * w, a.y + s.crop[3] * h);
        const ImU32 shade = IM_COL32(0, 0, 0, 140);  // dim what won't be read
        dl->AddRectFilled(a, ImVec2(a.x + w, c0.y), shade);
        dl->AddRectFilled(ImVec2(a.x, c1.y), ImVec2(a.x + w, a.y + h), shade);
        dl->AddRectFilled(ImVec2(a.x, c0.y), ImVec2(c0.x, c1.y), shade);
        dl->AddRectFilled(ImVec2(c1.x, c0.y), ImVec2(a.x + w, c1.y), shade);
        dl->AddRect(c0, c1, col(kSignal), 0, 0, 2.f);
        // ---- what was found
        ImGui::SetCursorScreenPos(ImVec2(top.x + room.x + em(), top.y));
        ImGui::BeginChild("found", ImVec2(sideW, room.y), ImGuiChildFlags_Borders);
        if (s.busy) ImGui::TextColored(kBusy, TF("Reading%s"), dots().c_str());
        else if (s.lines.empty()) note(m.screenStatus.empty() ? "The text it finds and its translation show up here." : m.screenStatus);
        for (const ScreenLine& l : s.lines) {
            ImGui::PushTextWrapPos(0.f);
            ImGui::TextUnformatted(l.translated.c_str());
            if (l.translated != l.text) ImGui::TextColored(kMuted, "%s", l.text.c_str());
            ImGui::PopTextWrapPos();
            gap(0.3f);
        }
        if (!s.lines.empty() && !s.busy && button("Copy them all")) {
            std::string all;
            for (const ScreenLine& l : s.lines) all += l.translated + "\n";
            ImGui::SetClipboardText(all.c_str());
        }
        if (m.cfg.screen.reader == kReadAi && s.width > 0) {  // what the chosen part costs, not the whole picture
            const int pw = std::min(1280, int(float(s.width) * (s.crop[2] - s.crop[0])));
            const int ph = std::min(1280, int(float(s.height) * (s.crop[3] - s.crop[1])));
            char b[160];
            std::snprintf(b, sizeof(b), TF("AI reading: about %d tokens for this picture."), pictureTokens(m.cfg.captionService(), pw, ph));
            note(b, kBusy);
        }
        ImGui::EndChild();
        // ---- buttons
        ImGui::SetCursorScreenPos(ImVec2(top.x, top.y + room.y + em() * 0.5f));
        const float bw = em() * 8.5f;
        ImGui::BeginDisabled(s.busy);
        if (button("Translate", true, bw)) act.screenTranslate = true;
        ImGui::SameLine();
        if (button("Retake", false, bw)) act.screenSnapshot = true;
        ImGui::SameLine();
        if (button("Whole window", false, bw)) { s.crop[0] = s.crop[1] = 0.f; s.crop[2] = s.crop[3] = 1.f; }
        ImGui::SameLine();
        if (button("Watch this area", false, std::max(bw, ImGui::CalcTextSize(T("Watch this area")).x + em() * 1.6f))) act.screenUseArea = true;
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", T("Keeps looking at this part and translates new lines as they appear."));
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (button("Close##preview", false, bw) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            act.screenClose = true;
            s.show = false;
            ImGui::CloseCurrentPopup();
        }
        if (ImGui::GetContentRegionAvail().x - ImGui::GetItemRectSize().x > ImGui::CalcTextSize(T("Don't capture private info.")).x + em() * 2.f) ImGui::SameLine();
        ImGui::TextColored(kDanger, "%s", T("Don't capture private info."));
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
}


}  // namespace

// ---------------------------------------------------------------- public

// ---------------------------------------------------------------- the look (Settings > Look)

void styleColors() {
    ImVec4* c = ImGui::GetStyle().Colors;
    c[ImGuiCol_Text] = kText;
    c[ImGuiCol_TextDisabled] = kMuted;
    c[ImGuiCol_WindowBg] = kBg;
    c[ImGuiCol_ChildBg] = kPanel;
    c[ImGuiCol_PopupBg] = kPopup;
    c[ImGuiCol_Border] = kLine;
    c[ImGuiCol_FrameBg] = kField;
    c[ImGuiCol_FrameBgHovered] = kFieldHover;
    c[ImGuiCol_FrameBgActive] = kFieldActive;
    c[ImGuiCol_Button] = kField;
    c[ImGuiCol_ButtonHovered] = kFieldHover;
    c[ImGuiCol_ButtonActive] = kFieldActive;
    c[ImGuiCol_Header] = kFieldHover;
    c[ImGuiCol_HeaderHovered] = kFieldHover;
    c[ImGuiCol_HeaderActive] = kFieldActive;
    c[ImGuiCol_SliderGrab] = kSignal;
    c[ImGuiCol_SliderGrabActive] = kSignalHover;
    c[ImGuiCol_CheckMark] = kSignal;
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = kLine;
    c[ImGuiCol_ScrollbarGrabHovered] = kFieldActive;
    c[ImGuiCol_ScrollbarGrabActive] = kMuted;
    c[ImGuiCol_Separator] = kLine;
    c[ImGuiCol_TextSelectedBg] = ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.32f);
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0.03f, 0.04f, 0.06f, 0.62f);
    c[ImGuiCol_NavCursor] = kSignal;

    c[ImGuiCol_ChildBg] = ImVec4(kPanel.x, kPanel.y, kPanel.z, gPanelAlpha);
}

ImVec4 rgbOf(uint32_t v) { return rgb(v); }
float luminance(const ImVec4& c) { return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z; }
ImVec4 toward(const ImVec4& a, const ImVec4& b, float t) { return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, 1.f); }

// Recolours the whole app from the four colours someone picked. The original look keeps its exact
// hand-tuned shades; anything else gets its in-between shades worked out from the four.
static float gStyleScale = 1.f;  // the screen's scale, which the corner sizes are multiplied by
void applyLook(const LookSettings& l, bool picture) {
    static LookSettings last;
    static bool lastPicture = false, first = true;
    if (!first && std::memcmp(&last.accent, &l.accent, sizeof(uint32_t) * 4) == 0 && last.textScale == l.textScale &&
        lastPicture == picture && last.pictureShow == l.pictureShow && last.panelSee == l.panelSee && last.roundness == l.roundness)
        return;
    first = false;
    last.accent = l.accent; last.background = l.background; last.panel = l.panel; last.text = l.text;
    last.textScale = l.textScale; last.pictureShow = l.pictureShow; lastPicture = picture;
    last.panelSee = l.panelSee; last.roundness = l.roundness;
    LookSettings d;
    const bool original = l.accent == d.accent && l.background == d.background && l.panel == d.panel && l.text == d.text;
    if (original) {
        kBg = rgb(0x14171E); kPanel = rgb(0x1C212B); kField = rgb(0x272D3A); kFieldHover = rgb(0x303747);
        kFieldActive = rgb(0x394154); kLine = rgb(0x2B3240); kText = rgb(0xDDE2EB); kMuted = rgb(0x8D98AD);
        kSignal = rgb(0xE8B05E); kSignalHover = rgb(0xF0C07A); kSignalDown = rgb(0xCF9A48); kOnSignal = rgb(0x1E1707);
        kPopup = rgb(0x222834);
    } else {
        kBg = rgbOf(l.background);
        kPanel = rgbOf(l.panel);
        kText = rgbOf(l.text);
        kField = toward(kPanel, kText, 0.07f);
        kFieldHover = toward(kPanel, kText, 0.11f);
        kFieldActive = toward(kPanel, kText, 0.16f);
        kLine = toward(kPanel, kText, 0.08f);
        kMuted = toward(kPanel, kText, 0.62f);
        kPopup = toward(kPanel, kText, 0.04f);
        kSignal = rgbOf(l.accent);
        const bool dark = luminance(kBg) < 0.5f;
        kSignalHover = toward(kSignal, dark ? ImVec4(1, 1, 1, 1) : ImVec4(0, 0, 0, 1), 0.18f);
        kSignalDown = toward(kSignal, ImVec4(0, 0, 0, 1), 0.12f);
        kOnSignal = luminance(kSignal) > 0.45f ? toward(kSignal, ImVec4(0, 0, 0, 1), 0.88f) : ImVec4(1, 1, 1, 1);
    }
    kLabel = kMuted;
    kVoices[0] = kSignal;
    gPanelAlpha = !picture ? 1.f : l.panelSee >= 0.f ? 1.f - std::min(0.6f, l.panelSee) : std::max(0.55f, 1.f - l.pictureShow * 0.6f);
    styleColors();
    {
        ImGuiStyle& s = ImGui::GetStyle();
        const float r = gStyleScale * std::min(2.f, std::max(0.f, l.roundness));
        s.ChildRounding = 12 * r; s.FrameRounding = 7 * r; s.PopupRounding = 10 * r; s.GrabRounding = 6 * r; s.ScrollbarRounding = 6 * r;
    }
    // ImGui 1.92 takes a new base size at the start of the next frame (the same way its own style editor does).
    ImGui::GetStyle().FontSizeBase = ImGui::GetStyle()._NextFrameFontSizeBase = 16.f * std::min(1.3f, std::max(0.85f, l.textScale));
}

void uiSetup(float scale) {
    ImGuiStyle& s = ImGui::GetStyle();
    s = ImGuiStyle();
    s.WindowPadding = ImVec2(16, 14);
    s.FramePadding = ImVec2(10, 7);
    s.ItemSpacing = ImVec2(10, 8);
    s.ItemInnerSpacing = ImVec2(8, 6);
    s.WindowRounding = 0;
    s.ChildRounding = 12;
    s.FrameRounding = 7;
    s.PopupRounding = 10;
    s.GrabRounding = 6;
    s.ScrollbarRounding = 6;
    s.WindowBorderSize = 0;
    s.ChildBorderSize = 1;
    s.PopupBorderSize = 1;
    s.FrameBorderSize = 0;
    s.GrabMinSize = 14;
    s.ScrollbarSize = 8;
    s.DisabledAlpha = 0.4f;

    styleColors();

    s.ScaleAllSizes(scale);
    gStyleScale = scale;
    s.FontSizeBase = 16.0f;  // Settings > Look > Text size scales this (applyLook)
    s.FontScaleDpi = scale;
    loadFonts();
}

void findJump(UiModel& m, const char* label) { findJumpTo(m, label); }

void lookPreset(LookSettings& l, int preset) {
    struct P { uint32_t accent, background, panel, text; };
    static const P kPresets[kLookCount] = {
        {0xE8B05E, 0x14171E, 0x1C212B, 0xDDE2EB},  // Default: the original amber on slate
        {0x7AA2F7, 0x0B0D13, 0x141822, 0xDCE3F2},  // Midnight: blue on near-black
        {0x7FD6A4, 0x0F1512, 0x17201B, 0xDCE8E0},  // Forest: green on dark green-grey
        {0xE59AD0, 0x17121A, 0x221A26, 0xEDE0EA},  // Rose: pink on plum
        {0x5CC8D8, 0x0C1418, 0x142027, 0xDAE8EC},  // Ocean: teal on deep blue-grey
        {0xF08A5D, 0x1A1310, 0x261C17, 0xF0E4DC},  // Sunset: orange on warm brown
        {0xB79CF5, 0x131019, 0x1D1826, 0xE6E0F2},  // Grape: violet on dark purple
        {0xD9D9D9, 0x101010, 0x1A1A1A, 0xE6E6E6},  // Mono: grey on black
    };
    if (preset < 0 || preset >= kLookCount) return;
    l.preset = preset;
    l.accent = kPresets[preset].accent;
    l.background = kPresets[preset].background;
    l.panel = kPresets[preset].panel;
    l.text = kPresets[preset].text;
}

#include "ui3.inl"

UiActions uiDraw(UiModel& m) {

    UiActions act;
    gUi = &m;
    gAct = &act;
    const bool picture = m.pictureTexture != 0 && m.pictureW > 0 && m.pictureH > 0;
    applyLook(m.cfg.look, picture);
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    if (picture) {
        // The picture fills the window (cropped, never stretched), under a wash of the background
        // colour so text on top stays readable.
        ImDrawList* bg = ImGui::GetBackgroundDrawList();
        const ImVec2 a = vp->Pos, b(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y);
        const float sx = vp->Size.x / m.pictureW, sy = vp->Size.y / m.pictureH, sc = std::max(sx, sy);
        const float u = (vp->Size.x / sc) / m.pictureW, v = (vp->Size.y / sc) / m.pictureH;
        const ImVec2 uv0((1.f - u) * 0.5f, (1.f - v) * 0.5f), uv1(uv0.x + u, uv0.y + v);
        bg->AddImage(ImTextureRef(ImTextureID(m.pictureTexture)), a, b, uv0, uv1);
        bg->AddRectFilled(a, b, ImGui::GetColorU32(ImVec4(kBg.x, kBg.y, kBg.z, 1.f - m.cfg.look.pictureShow)));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
    }
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    const bool framed = !m.captionsOnly && !m.mini && m.setupStep < 0;  // sidebar and pages
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, framed ? ImVec2(0, 0) : ImVec2(em() * 1.1f, em() * 0.8f));
    ImGui::Begin("root", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar();
    if (picture) ImGui::PopStyleColor();  // only the root window is see-through; popups keep their colour

    const bool pictureOpen = m.bigPicture >= 0;  // a picture shown big: nothing underneath reacts to clicks
    if (pictureOpen) ImGui::BeginDisabled();
    if (m.captionsOnly) {
        captionsOnlyView(m, act);
    } else if (m.mini) {
        miniView(m, act);
    } else if (m.setupStep >= 0) {
        setupView(m, act);
    } else {
        appFrame(m, act, picture);
    }
    if (m.checkOpen && !m.captionsOnly) checkWindow(m, act);
    noticeToast(m);

    findWindow(m);
    usageNoticeWindow(m, m.setupStep >= 0 || m.captionsOnly);
    changesWindow(m);
    if (pictureOpen) ImGui::EndDisabled();
    guideWindow(m, act);
    screenNoticeWindow(m);
    screenPreviewWindow(m, act);
    bigPictureWindow(m);
    ImGui::End();
    return act;
}
