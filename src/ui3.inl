// CIMA Box 3.0: the sidebar, each page's title bar, the Home page, My voice's layout and the mini
// window. Included into ui.cpp's anonymous namespace (it uses its widgets and colours).

// ---------------------------------------------------------------- icons
// Simple line icons drawn with the draw list, in a box of side `s` centred on `c`.

enum IconKind {
    kIcHome, kIcMic, kIcText, kIcHeadphones, kIcVR, kIcGrid, kIcSliders, kIcMini, kIcWave, kIcFace, kIcChat,
    kIcSpeaker, kIcScreen, kIcCaptions, kIcBookmark, kIcSwap, kIcClock, kIcBook, kIcStar, kIcBeep, kIcCancel, kIcWords,
    kIcCheck, kIcBars
};

void drawIcon(ImDrawList* dl, int kind, ImVec2 c, float s, ImU32 color) {
    const float t = std::max(1.3f, s * 0.085f);
    auto P = [&](float x, float y) { return ImVec2(c.x + (x - 0.5f) * s, c.y + (y - 0.5f) * s); };
    auto L = [&](float x1, float y1, float x2, float y2) { dl->AddLine(P(x1, y1), P(x2, y2), color, t); };
    auto R = [&](float x1, float y1, float x2, float y2, float r) { dl->AddRect(P(x1, y1), P(x2, y2), color, r * s, 0, t); };
    const float pi = 3.14159265f;
    switch (kind) {
    case kIcHome:
        L(0.12f, 0.5f, 0.5f, 0.16f); L(0.5f, 0.16f, 0.88f, 0.5f);
        L(0.24f, 0.42f, 0.24f, 0.86f); L(0.76f, 0.42f, 0.76f, 0.86f); L(0.24f, 0.86f, 0.76f, 0.86f);
        break;
    case kIcMic:
        R(0.38f, 0.1f, 0.62f, 0.58f, 0.12f);
        dl->PathArcTo(P(0.5f, 0.46f), 0.27f * s, 0.f, pi, 16); dl->PathStroke(color, 0, t);
        L(0.5f, 0.73f, 0.5f, 0.9f);
        break;
    case kIcText:
        L(0.15f, 0.25f, 0.85f, 0.25f); L(0.15f, 0.5f, 0.65f, 0.5f); L(0.15f, 0.75f, 0.5f, 0.75f);
        break;
    case kIcHeadphones:
        dl->PathArcTo(P(0.5f, 0.58f), 0.36f * s, pi, 2 * pi, 18); dl->PathStroke(color, 0, t);
        R(0.12f, 0.56f, 0.28f, 0.86f, 0.06f); R(0.72f, 0.56f, 0.88f, 0.86f, 0.06f);
        break;
    case kIcVR:
        R(0.08f, 0.3f, 0.92f, 0.72f, 0.12f);
        L(0.42f, 0.72f, 0.5f, 0.6f); L(0.5f, 0.6f, 0.58f, 0.72f);
        break;
    case kIcGrid:
        R(0.14f, 0.14f, 0.44f, 0.44f, 0.06f); R(0.56f, 0.14f, 0.86f, 0.44f, 0.06f);
        R(0.14f, 0.56f, 0.44f, 0.86f, 0.06f); R(0.56f, 0.56f, 0.86f, 0.86f, 0.06f);
        break;
    case kIcSliders:
        L(0.12f, 0.3f, 0.88f, 0.3f); L(0.12f, 0.7f, 0.88f, 0.7f);
        dl->AddCircleFilled(P(0.66f, 0.3f), 0.1f * s, color, 12); dl->AddCircleFilled(P(0.34f, 0.7f), 0.1f * s, color, 12);
        break;
    case kIcMini:
        R(0.1f, 0.18f, 0.9f, 0.82f, 0.08f);
        dl->AddRectFilled(P(0.52f, 0.52f), P(0.82f, 0.74f), color, 0.04f * s);
        break;
    case kIcWave:
        L(0.08f, 0.5f, 0.24f, 0.5f); L(0.24f, 0.5f, 0.36f, 0.18f); L(0.36f, 0.18f, 0.52f, 0.84f);
        L(0.52f, 0.84f, 0.64f, 0.5f); L(0.64f, 0.5f, 0.92f, 0.5f);
        break;
    case kIcFace:
        dl->AddCircle(P(0.5f, 0.5f), 0.4f * s, color, 24, t);
        dl->PathArcTo(P(0.5f, 0.5f), 0.22f * s, 0.2f * pi, 0.8f * pi, 12); dl->PathStroke(color, 0, t);
        dl->AddCircleFilled(P(0.36f, 0.4f), 0.05f * s, color, 8); dl->AddCircleFilled(P(0.64f, 0.4f), 0.05f * s, color, 8);
        break;
    case kIcChat:
        R(0.12f, 0.16f, 0.88f, 0.66f, 0.1f);
        L(0.3f, 0.66f, 0.22f, 0.86f); L(0.22f, 0.86f, 0.48f, 0.66f);
        break;
    case kIcSpeaker:
        L(0.14f, 0.38f, 0.3f, 0.38f); L(0.3f, 0.38f, 0.5f, 0.2f); L(0.5f, 0.2f, 0.5f, 0.8f);
        L(0.5f, 0.8f, 0.3f, 0.62f); L(0.3f, 0.62f, 0.14f, 0.62f); L(0.14f, 0.62f, 0.14f, 0.38f);
        dl->PathArcTo(P(0.5f, 0.5f), 0.2f * s, -0.3f * pi, 0.3f * pi, 10); dl->PathStroke(color, 0, t);
        dl->PathArcTo(P(0.5f, 0.5f), 0.36f * s, -0.3f * pi, 0.3f * pi, 12); dl->PathStroke(color, 0, t);
        break;
    case kIcScreen:
        R(0.1f, 0.16f, 0.9f, 0.66f, 0.06f);
        L(0.5f, 0.66f, 0.5f, 0.82f); L(0.32f, 0.84f, 0.68f, 0.84f);
        break;
    case kIcCaptions:
        R(0.1f, 0.2f, 0.9f, 0.8f, 0.1f);
        L(0.24f, 0.46f, 0.44f, 0.46f); L(0.54f, 0.46f, 0.76f, 0.46f); L(0.24f, 0.62f, 0.76f, 0.62f);
        break;
    case kIcBookmark:
        L(0.26f, 0.12f, 0.74f, 0.12f); L(0.74f, 0.12f, 0.74f, 0.88f); L(0.74f, 0.88f, 0.5f, 0.68f);
        L(0.5f, 0.68f, 0.26f, 0.88f); L(0.26f, 0.88f, 0.26f, 0.12f);
        break;
    case kIcSwap:
        L(0.14f, 0.36f, 0.84f, 0.36f); L(0.84f, 0.36f, 0.68f, 0.2f);
        L(0.86f, 0.64f, 0.16f, 0.64f); L(0.16f, 0.64f, 0.32f, 0.8f);
        break;
    case kIcClock:
        dl->AddCircle(P(0.5f, 0.5f), 0.4f * s, color, 24, t);
        L(0.5f, 0.5f, 0.5f, 0.26f); L(0.5f, 0.5f, 0.68f, 0.6f);
        break;
    case kIcBook:
        R(0.12f, 0.18f, 0.5f, 0.84f, 0.04f); R(0.5f, 0.18f, 0.88f, 0.84f, 0.04f);
        break;
    case kIcStar: {
        ImVec2 pts[10];
        for (int i = 0; i < 10; ++i) {
            const float a = -pi / 2 + i * pi / 5, r = (i % 2 == 0 ? 0.42f : 0.18f) * s;
            pts[i] = ImVec2(c.x + std::cos(a) * r, c.y + 0.04f * s + std::sin(a) * r);
        }
        dl->AddPolyline(pts, 10, color, ImDrawFlags_Closed, t);
        break;
    }
    case kIcBeep:
        L(0.5f, 0.14f, 0.5f, 0.86f); L(0.18f, 0.32f, 0.82f, 0.68f); L(0.18f, 0.68f, 0.82f, 0.32f);
        break;
    case kIcCancel:
        dl->AddCircle(P(0.5f, 0.5f), 0.4f * s, color, 24, t);
        L(0.36f, 0.36f, 0.64f, 0.64f); L(0.64f, 0.36f, 0.36f, 0.64f);
        break;
    case kIcCheck:
        dl->AddCircle(P(0.5f, 0.5f), 0.4f * s, color, 24, t);
        L(0.32f, 0.52f, 0.45f, 0.65f); L(0.45f, 0.65f, 0.7f, 0.37f);
        break;
    case kIcWords:
        R(0.1f, 0.24f, 0.9f, 0.76f, 0.12f);
        L(0.26f, 0.5f, 0.42f, 0.5f); L(0.5f, 0.5f, 0.74f, 0.5f);
        break;
    case kIcBars:  // a small bar chart
        L(0.22f, 0.86f, 0.22f, 0.5f); L(0.5f, 0.86f, 0.5f, 0.18f); L(0.78f, 0.86f, 0.78f, 0.62f);
        L(0.1f, 0.86f, 0.9f, 0.86f);
        break;
    }
}

// ---------------------------------------------------------------- what's on

// The state of the half a page belongs to, for its title bar and the sidebar's dots.
struct PageState { const char* text; ImVec4 color; };
PageState voiceState(const UiModel& m) {
    if (!m.cfg.enabled) return {m.passing ? "Your mic" : "Off", m.passing ? kText : kMuted};
    if (m.recording) return {"Recording", kSignal};
    if (m.busy) return {"Converting", kBusy};
    if (m.holding) return {"Waiting for more", kBusy};
    if (m.passing) return {"Your mic", kText};
    return {"Listening", kText};
}
PageState listenState(const UiModel& m) {
    if (!m.cfg.listen.on) return {"Off", kMuted};
    if (!m.listen.error.empty()) return {"Problem", kDanger};
    if (m.listen.hearing) return {"Hearing speech", kSignal};
    if (m.listen.busy) return {"Translating", kBusy};
    return {"Listening", kText};
}
PageState vrState(const UiModel& m) {
    if (!m.cfg.vr.on) return {"Off", kMuted};
    if (m.vr.visible) return {"Showing", kSignal};
    if (m.vr.connected) return {"Connected", kText};
    return {"Waiting for SteamVR", kBusy};
}

// ---------------------------------------------------------------- sidebar

struct NavItem { int page; const char* label; const char* sub; int icon; };
const NavItem kNav[] = {
    {kPageHome, "Home", "At a glance", kIcHome},
    {kPageVoice, "My voice", "Voice, language, dialect", kIcMic},
    {kPageText, "Text", "Type, the voice says it", kIcText},
    {kPageListen, "Listen", "Captions of others", kIcHeadphones},
    {kPageVR, "VR", "Captions in your headset", kIcVR},
    {kPageFeatures, "Extra features", "Optional add-ons", kIcGrid},
    {kPageLocal, "Local Voice", "Hearing and speaking on your PC", kIcWave},
    {kPageUsage, "Usage", "Credits and costs", kIcBars},
};

// One sidebar row: icon, name, a line saying what's there, and a dot when that part is on.
bool navRow(const char* id, int icon, const char* label, const char* sub, bool current, const ImVec4* dot) {
    const float w = ImGui::GetContentRegionAvail().x, h = em() * (sub ? 2.85f : 2.2f);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool pressed = ImGui::InvisibleButton(id, ImVec2(w, h));
    const bool hot = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (current || hot) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), col(current ? kPanel : ImVec4(kPanel.x, kPanel.y, kPanel.z, 0.55f)), em() * 0.55f);
    if (current) dl->AddRectFilled(ImVec2(p.x, p.y + h * 0.25f), ImVec2(p.x + em() * 0.18f, p.y + h * 0.75f), col(kSignal), em() * 0.1f);
    const ImVec4 fg = current ? kText : hot ? kText : kMuted;
    drawIcon(dl, icon, ImVec2(p.x + em() * 1.25f, p.y + (sub ? em() * 1.05f : h * 0.5f)), em() * 1.15f, col(current ? kSignal : fg));
    const float tx = p.x + em() * 2.3f, right = p.x + w - (dot ? em() * 1.3f : em() * 0.5f);
    dl->PushClipRect(ImVec2(tx, p.y), ImVec2(right, p.y + h), true);
    ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase);
    dl->AddText(ImVec2(tx, p.y + (sub ? em() * 0.45f : (h - em()) * 0.5f)), col(fg), T(label));
    ImGui::PopFont();
    if (sub) {
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.8f);
        dl->AddText(ImVec2(tx, p.y + em() * 1.7f), col(kMuted), T(sub));
        ImGui::PopFont();
    }
    dl->PopClipRect();
    if (dot) dl->AddCircleFilled(ImVec2(p.x + w - em() * 0.75f, p.y + (sub ? em() * 1.05f : h * 0.5f)), em() * 0.24f, col(*dot), 14);
    if (hot && sub) ImGui::SetTooltip("%s", T(sub));
    gap(0.1f);
    return pressed;
}

void sidebar(UiModel& m, UiActions& act) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    // Logo, name, version.
    {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float side = std::floor(em() * 2.3f);
        float x = p.x + em() * 0.3f;
        if (m.logoTexture != 0 && m.logoSize > 0) {
            dl->AddImageRounded(ImTextureRef(ImTextureID(m.logoTexture)), ImVec2(x, p.y), ImVec2(x + side, p.y + side), ImVec2(0, 0),
                                ImVec2(1, 1), IM_COL32_WHITE, side * 0.25f);
            x += side + em() * 0.6f;
        }
        ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 1.15f);
        dl->AddText(ImVec2(x, p.y + side * 0.5f - ImGui::GetFontSize() * 0.92f), col(kText), "CIMA Box");
        ImGui::PopFont();
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.82f);
        dl->AddText(ImVec2(x, p.y + side * 0.5f + em() * 0.12f), col(kMuted), CIMA_VERSION);
        ImGui::PopFont();
        ImGui::Dummy(ImVec2(0, side + em() * 0.7f));
    }
    {   // The one switch: who does the voice work. Everything else follows from it.
        Settings& c = m.cfg;
        // One row that says which, with a dot in its own colour; a click opens the three with a line about each.
        struct Way { int mode; const char* name; const char* what; ImVec4 color; };
        static const Way kWays[] = {{kModeEleven, "ElevenLabs", "Online. The most voices and features.", rgb(0xE8B05E)},
                                    {kModeFish, "Fish Audio", "Online. Lower cost, with your own key.", rgb(0x8EC5FF)},
                                    {kModeLocal, "Local Voice", "On this PC. Free and private.", rgb(0x7FD6A4)}};
        const int was = c.runMode;
        const Way& now = kWays[was == kModeFish ? 1 : was == kModeLocal ? 2 : 0];
        const float pickW = ImGui::GetContentRegionAvail().x, pickH = ImGui::GetFrameHeight();
        const ImVec2 at = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##runmode", ImVec2(pickW, pickH))) ImGui::OpenPopup("##runmodes");
        const bool pickHot = ImGui::IsItemHovered();
        {
            ImDrawList* d = ImGui::GetWindowDrawList();
            const float round = ImGui::GetStyle().FrameRounding;
            d->AddRectFilled(at, ImVec2(at.x + pickW, at.y + pickH), col(pickHot ? kFieldHover : kField), round);
            d->AddRect(at, ImVec2(at.x + pickW, at.y + pickH), col(ImVec4(now.color.x, now.color.y, now.color.z, 0.55f)), round);
            d->AddCircleFilled(ImVec2(at.x + em() * 0.85f, at.y + pickH * 0.5f), em() * 0.26f, col(now.color), 20);
            const float textY = at.y + (pickH - ImGui::GetTextLineHeight()) * 0.5f;
            d->AddText(gSemibold ? gSemibold : ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(at.x + em() * 1.5f, textY), col(kText), T(now.name));
            const ImVec2 tip(at.x + pickW - em() * 0.95f, at.y + pickH * 0.5f + em() * 0.12f);  // a small arrow: there's more to pick
            d->AddTriangleFilled(ImVec2(tip.x - em() * 0.28f, tip.y - em() * 0.26f), ImVec2(tip.x + em() * 0.28f, tip.y - em() * 0.26f), tip, col(kMuted));
        }
        ImGui::SetNextWindowPos(ImVec2(at.x, at.y + pickH + em() * 0.25f));
        ImGui::SetNextWindowSize(ImVec2(std::max(pickW, em() * 17.f), 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(em() * 0.4f, em() * 0.4f));
        if (ImGui::BeginPopup("##runmodes")) {
            for (const Way& w : kWays) {
                const ImVec2 r = ImGui::GetCursorScreenPos();
                const float rowW = ImGui::GetContentRegionAvail().x, rowH = em() * 2.9f;
                ImGui::PushID(w.mode);
                if (ImGui::InvisibleButton("##way", ImVec2(rowW, rowH))) {
                    c.runMode = w.mode;
                    ImGui::CloseCurrentPopup();
                }
                const bool hot = ImGui::IsItemHovered();
                ImGui::PopID();
                ImDrawList* d = ImGui::GetWindowDrawList();
                const bool on = w.mode == was;
                if (hot || on) d->AddRectFilled(r, ImVec2(r.x + rowW, r.y + rowH), col(on ? ImVec4(w.color.x, w.color.y, w.color.z, 0.14f) : ImVec4(1, 1, 1, 0.06f)), em() * 0.5f);
                d->AddCircleFilled(ImVec2(r.x + em() * 0.9f, r.y + em() * 0.95f), em() * 0.26f, col(w.color), 20);
                d->AddText(gSemibold ? gSemibold : ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(r.x + em() * 1.6f, r.y + em() * 0.4f), col(kText), T(w.name));
                d->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 0.9f, ImVec2(r.x + em() * 1.6f, r.y + em() * 1.6f), col(kMuted), T(w.what));
                if (on) {
                    const char* word = T("Active");
                    d->AddText(ImVec2(r.x + rowW - ImGui::CalcTextSize(word).x - em() * 0.6f, r.y + em() * 0.4f), col(w.color), word);
                }
                // Its status page, when it has one that's being read: said here, where the choice is made.
                std::vector<ServiceStatus> known = m.services;
                known.push_back(fishService(m));
                for (const ServiceStatus& st : known)
                    if (st.name == w.name && (st.health != kHealthUnknown || !st.word.empty())) {
                        const char* word = T(st.word.empty() ? healthWord(st.health) : st.word.c_str());
                        d->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 0.9f, ImVec2(r.x + rowW - ImGui::CalcTextSize(word).x * 0.9f - em() * 0.6f, r.y + em() * 1.6f),
                                   col(healthColor(st.health)), word);
                    }
            }
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar();
        if (c.runMode != was) {
            // Each service keeps its own voice and model: the ones in use are put away, the new mode's taken out.
            if (was == kModeEleven) { c.elevenVoiceId = c.voiceId; c.elevenTtsModel = c.ttsModel; c.engineEleven = c.engine; }
            if (was == kModeFish) { c.fishVoiceId = c.voiceId; c.fishModel = c.ttsModel; }
            if (c.runMode == kModeEleven) {
                if (was == kModeFish) { c.voiceId = c.elevenVoiceId; c.ttsModel = c.elevenTtsModel; }
                c.engine = c.engineEleven;
            }
            if (c.runMode == kModeFish) {
                if (was == kModeLocal) { c.elevenVoiceId = c.voiceId; c.elevenTtsModel = c.ttsModel; }
                c.voiceId = c.fishVoiceId;
                c.ttsModel = c.fishModel.empty() ? "s3-pro" : c.fishModel;
                if (c.engine == kVoiceChanger) c.engine = kTranslate;  // Fish Audio has no voice changer
                if (c.fishKey.empty()) c.page = kPageSettings;         // straight to where its key goes
            }
            if (c.runMode == kModeLocal) {
                if (was == kModeFish) { c.voiceId = c.elevenVoiceId; c.ttsModel = c.elevenTtsModel; }  // (Local Voice has its own; ElevenLabs' wait in their usual place)
                // Straight to its page when there's still something to download.
                if (!m.hearPack.installed() || m.speakPack.stage != kSpeakInstalled) c.page = kPageLocal;
            } else if (c.page == kPageLocal) {
                c.page = kPageHome;
            }
        }
        if (pickHot)
            ImGui::SetTooltip("%s", T(c.runMode == kModeLocal  ? "Hearing and speaking happen on this PC. Nothing goes to ElevenLabs or Fish Audio."
                                      : c.runMode == kModeFish ? "Hearing and speaking are done by Fish Audio. Nothing goes to ElevenLabs."
                                                               : "Hearing and speaking are done by ElevenLabs."));
        gap(0.3f);
    }

    static int tight = 0;  // 0 roomy, 1 rows without their second line, 2 no credits box either; set below from the last frame's room
    int rows = 0;
    for (const NavItem& n : kNav) {
        if (n.page == kPageLocal && m.cfg.runMode != kModeLocal) continue;  // ElevenLabs mode has nothing to set up there
        ++rows;
        ImVec4 dot;
        bool hasDot = false;
        if (n.page == kPageVoice && m.cfg.enabled) { dot = voiceState(m).color; hasDot = true; }
        if (n.page == kPageListen && m.cfg.listen.on) { dot = listenState(m).color; hasDot = true; }
        if (n.page == kPageVR && m.cfg.vr.on) { dot = vrState(m).color; hasDot = true; }
        if (hasDot && dot.x == kMuted.x && dot.y == kMuted.y) hasDot = false;
        ImGui::PushID(n.page);
        if (navRow("##nav", n.icon, n.label, tight > 0 ? nullptr : n.sub, m.cfg.page == n.page, hasDot ? &dot : nullptr)) m.cfg.page = n.page;
        ImGui::PopID();
    }

    // The bottom: what needs attention, the mini window, what's left to spend, Settings.
    float bottomH = ImGui::GetFrameHeightWithSpacing() * 1.2f + em() * 2.6f;  // mini window + Settings
    bottomH += ImGui::GetFrameHeight() * 1.15f + em() * 0.35f + ImGui::GetStyle().ItemSpacing.y;  // Join our Discord
    const bool usageBox = !m.usage.empty() && tight < 2;
    const float usageH = em() * (1.4f + 1.25f * float(m.usage.size()));
    if (usageBox) bottomH += usageH;
    // The version you went back from isn't offered here again (Settings still shows it); a newer one is.
    const bool update = (m.update.stage == kUpdateAvailable && m.update.latest != m.cfg.skipUpdate) ||
                        m.update.stage == kUpdateDownloading || m.update.stage == kUpdateReady;
    if (update) bottomH += ImGui::GetFrameHeightWithSpacing();
    if (!m.capturing.empty()) bottomH += ImGui::GetFrameHeightWithSpacing();
    const float y = ImGui::GetWindowPos().y + ImGui::GetWindowHeight() - ImGui::GetStyle().WindowPadding.y - bottomH;
    {   // No room left: Settings would fall off the bottom, so the rows lose their second line. Back when there's room for it again.
        const float room = y - ImGui::GetCursorScreenPos().y, saved = float(rows) * em() * 0.65f;
        if (tight < 2 && room < 0) ++tight;
        else if (tight == 2 && room > usageH + em()) tight = 1;
        else if (tight == 1 && room > saved + em()) tight = 0;
    }
    if (y > ImGui::GetCursorScreenPos().y) ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, y));

    if (update) {
        char label[160];
        std::snprintf(label, sizeof(label), TF("Update to %s"), m.update.latest.c_str());
        if (button((std::string(label) + "##updatepill").c_str(), true)) m.cfg.page = kPageSettings;
    }
    if (!m.capturing.empty()) {  // screen translation is watching a window: never running unnoticed
        char label[200];
        std::snprintf(label, sizeof(label), TF("Capturing: %s"), m.capturing.c_str());
        const ImVec2 a = ImGui::GetCursorScreenPos();
        const float w = ImGui::GetContentRegionAvail().x, h = ImGui::GetFrameHeight();
        if (ImGui::InvisibleButton("##capturepill", ImVec2(w, h))) m.cfg.page = kPageFeatures;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", T("Screen translation is watching this window. Click to change it."));
        dl->AddRect(a, ImVec2(a.x + w, a.y + h), col(ImVec4(kDanger.x, kDanger.y, kDanger.z, 0.6f)), ImGui::GetStyle().FrameRounding);
        dl->AddCircleFilled(ImVec2(a.x + em() * 0.7f, a.y + h * 0.5f), em() * 0.24f, col(kDanger), 16);
        dl->PushClipRect(a, ImVec2(a.x + w - em() * 0.4f, a.y + h), true);
        dl->AddText(ImVec2(a.x + em() * 1.2f, a.y + (h - em()) * 0.5f), col(kText), label);
        dl->PopClipRect();
        gap(0.25f);
    }
    // The Discord server: one click from any page.
    {
        const ImVec2 a = ImGui::GetCursorScreenPos();
        const float w = ImGui::GetContentRegionAvail().x, h = ImGui::GetFrameHeight() * 1.15f;
        if (ImGui::InvisibleButton("##discord", ImVec2(w, h))) act.openUrl = kDiscordUrl;
        const bool hot = ImGui::IsItemHovered();
        if (hot) ImGui::SetTooltip("%s", T("Questions, tips and news about updates, with other people who use CIMA Box. Opens in your browser."));
        dl->AddRectFilled(a, ImVec2(a.x + w, a.y + h), col(ImVec4(kSignal.x, kSignal.y, kSignal.z, hot ? 0.22f : 0.12f)), ImGui::GetStyle().FrameRounding);
        dl->AddRect(a, ImVec2(a.x + w, a.y + h), col(ImVec4(kSignal.x, kSignal.y, kSignal.z, hot ? 0.9f : 0.5f)), ImGui::GetStyle().FrameRounding, 0, 1.3f);
        drawIcon(dl, kIcChat, ImVec2(a.x + em() * 1.1f, a.y + h * 0.5f), em() * 1.0f, col(kSignal));
        dl->PushClipRect(a, ImVec2(a.x + w - em() * 0.4f, a.y + h), true);
        dl->AddText(ImVec2(a.x + em() * 2.1f, a.y + (h - em()) * 0.5f), col(kText), T("Join our Discord"));
        dl->PopClipRect();
        gap(0.35f);
    }
    // The mini window: My voice at a glance while you play.
    {
        const ImVec2 a = ImGui::GetCursorScreenPos();
        const float w = ImGui::GetContentRegionAvail().x, h = ImGui::GetFrameHeight() * 1.15f;
        if (ImGui::InvisibleButton("##mini", ImVec2(w, h))) act.setMini = 1;
        const bool hot = ImGui::IsItemHovered();
        if (hot) ImGui::SetTooltip("%s", T("A small window that stays on top of your game: what you said, what they heard, and the switch."));
        dl->AddRect(a, ImVec2(a.x + w, a.y + h), col(hot ? kMuted : kLine), ImGui::GetStyle().FrameRounding, 0, 1.3f);
        drawIcon(dl, kIcMini, ImVec2(a.x + em() * 1.1f, a.y + h * 0.5f), em() * 1.0f, col(hot ? kSignal : kMuted));
        dl->AddText(ImVec2(a.x + em() * 2.1f, a.y + (h - em()) * 0.5f), col(hot ? kText : kMuted), T("Mini window"));
        gap(0.35f);
    }
    if (usageBox) {
        const ImVec2 a = ImGui::GetCursorScreenPos();
        const float w = ImGui::GetContentRegionAvail().x, h = em() * (0.9f + 1.25f * float(m.usage.size()));
        dl->AddRectFilled(a, ImVec2(a.x + w, a.y + h), col(kPanel), em() * 0.55f);
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.86f);
        for (size_t i = 0; i < m.usage.size(); ++i) {
            const UsageItem& u = m.usage[i];
            const float ly = a.y + em() * 0.45f + em() * 1.25f * float(i);
            ImGui::SetCursorScreenPos(ImVec2(a.x, ly - em() * 0.1f));
            ImGui::PushID(int(i));
            if (ImGui::InvisibleButton("##usage", ImVec2(w, em() * 1.2f))) m.cfg.page = kPageUsage;  // the whole picture
            const bool hot = ImGui::IsItemHovered();
            ImGui::PopID();
            const ImVec4 vc = u.level == kUsageOut ? kDanger : u.level == kUsageLow ? kSignal : u.level == kUsageUnknown ? kMuted : kText;
            dl->AddText(ImVec2(a.x + em() * 0.7f, ly), col(kMuted), u.name.c_str());
            const ImVec2 vs = ImGui::CalcTextSize(u.text.c_str());
            dl->AddText(ImVec2(std::max(a.x + em() * 0.7f + ImGui::CalcTextSize(u.name.c_str()).x + em() * 0.5f, a.x + w - em() * 0.7f - vs.x), ly), col(vc), u.text.c_str());
            if (hot && !u.detail.empty()) {
                ImGui::PopFont();
                ImGui::BeginTooltip();
                ImGui::PushTextWrapPos(em() * 24.f);
                ImGui::TextUnformatted(u.detail.c_str());
                ImGui::PopTextWrapPos();
                ImGui::EndTooltip();
                ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.86f);
            }
        }
        ImGui::PopFont();
        ImGui::SetCursorScreenPos(ImVec2(a.x, a.y + h));
        gap(0.35f);
    }
    if (navRow("##navsettings", kIcSliders, "Settings", nullptr, m.cfg.page == kPageSettings, nullptr)) m.cfg.page = kPageSettings;
}

// ---------------------------------------------------------------- each page's title bar

const char* pageTitle(int page) {
    switch (page) {
    case kPageHome: return "Home";
    case kPageVoice: return "My voice";
    case kPageText: return "Text";
    case kPageListen: return "Listen";
    case kPageVR: return "VR";
    case kPageFeatures: return "Extra features";
    case kPageUsage: return "Usage";
    case kPageLocal: return "Local Voice";
    default: return "Settings";
    }
}

void pageHeader(UiModel& m, UiActions& act) {
    const float h = em() * 2.4f, w = ImGui::GetContentRegionAvail().x;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 1.5f);
    const char* title = T(pageTitle(m.cfg.page));
    const float titleW = ImGui::CalcTextSize(title).x;
    dl->AddText(ImVec2(p.x, p.y + (h - ImGui::GetFontSize()) * 0.5f), col(kText), title);
    ImGui::PopFont();
    float leftEnd = p.x + titleW + em() * 1.2f;

    // Right to left: the switch and the state of the half this page belongs to.
    float right = p.x + w;
    if (m.cfg.page != kPageSettings) {
        const bool listen = m.cfg.page == kPageListen || m.cfg.page == kPageText, vrPage = m.cfg.page == kPageVR;
        bool& on = vrPage ? m.cfg.vr.on : listen ? m.cfg.listen.on : m.cfg.enabled;
        const PageState st = vrPage ? vrState(m) : listen ? listenState(m) : voiceState(m);
        // One button holds the state and the switch, and all of it can be clicked: a small switch on
        // its own in the corner was easy to miss, and a page left off looked like a page that was on.
        const float ph = std::floor(em() * 2.3f), sh = std::floor(em() * 1.6f), sw = sh * 1.8f, q = (ph - sh) * 0.5f;
        const char* state = T(st.text);
        ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 1.05f);
        const ImVec2 ts = ImGui::CalcTextSize(state);
        const float lead = em() * 0.85f, dotW = em() * 0.95f, between = em() * 0.8f;
        const float full = lead + dotW + ts.x + between + sw + q;
        const bool wide = right - full > leftEnd + em() * 8.f;  // too narrow for the word: the switch alone
        const float pw = wide ? full : sw + q * 2.f;
        const ImVec2 a(right - pw, p.y + (h - ph) * 0.5f), b(a.x + pw, a.y + ph);
        ImGui::SetCursorScreenPos(a);
        if (ImGui::InvisibleButton("##master", ImVec2(pw, ph))) on = !on;
        const bool hot = ImGui::IsItemHovered();
        const ImVec4 edge = on ? kSignal : kMuted;
        dl->AddRectFilled(a, b, col(on ? ImVec4(kSignal.x, kSignal.y, kSignal.z, hot ? 0.24f : 0.15f) : hot ? kFieldHover : kPanel), ph * 0.5f);
        dl->AddRect(a, b, col(ImVec4(edge.x, edge.y, edge.z, on ? (hot ? 0.9f : 0.6f) : (hot ? 0.8f : 0.45f))), ph * 0.5f, 0, 1.5f);
        if (wide) {
            dl->AddCircleFilled(ImVec2(a.x + lead + em() * 0.28f, a.y + ph * 0.5f), em() * 0.28f, col(st.color), 16);
            dl->AddText(ImVec2(a.x + lead + dotW, a.y + (ph - ts.y) * 0.5f), col(on ? st.color : kText), state);
        }
        ImGui::PopFont();
        drawSwitch(ImVec2(b.x - q - sw, a.y + q), sh, on, hot, ImGui::GetID(vrPage ? "##vranim" : listen ? "##listenanim" : "##masteranim"));
        if (hot)
            ImGui::SetTooltip("%s", T(vrPage ? (on ? "Stop showing captions in VR" : "Show captions in VR")
                                      : listen ? (on ? "Stop captioning" : "Start captioning")
                                               : (on ? "Turn the voice changer off" : "Turn the voice changer on")));
        right = a.x - em() * 0.8f;
    }

    // A service you use reports problems on its status page: say so, so it isn't mistaken for the app.
    if (const ServiceStatus* bad = troubleInUse(m)) {
        char label[160];
        std::snprintf(label, sizeof(label), TF("%s: problems"), bad->name.c_str());
        if (ImGui::CalcTextSize(label).x + em() * 2.f > right - leftEnd - em() * 12.f) std::snprintf(label, sizeof(label), "%s", bad->name.c_str());
        const ImVec2 ls = ImGui::CalcTextSize(label);
        const float pw = ls.x + em() * 2.0f, ph = ImGui::GetFrameHeight();
        const ImVec2 a(right - pw, p.y + (h - ph) * 0.5f);
        ImGui::SetCursorScreenPos(a);
        if (ImGui::InvisibleButton("##servicepill", ImVec2(pw, ph))) act.openUrl = bad->page;
        const bool hot = ImGui::IsItemHovered();
        const ImVec4 c = healthColor(bad->health);
        dl->AddRect(a, ImVec2(a.x + pw, a.y + ph), col(ImVec4(c.x, c.y, c.z, hot ? 0.9f : 0.5f)), ImGui::GetStyle().FrameRounding);
        dl->AddCircleFilled(ImVec2(a.x + em() * 0.7f, a.y + ph * 0.5f), em() * 0.24f, col(c), 16);
        dl->AddText(ImVec2(a.x + em() * 1.2f, a.y + (ph - ls.y) * 0.5f), col(hot ? kText : c), label);
        if (hot) {
            ImGui::BeginTooltip();
            ImGui::PushTextWrapPos(em() * 26.f);
            ImGui::TextUnformatted(T(bad->detail));
            ImGui::TextColored(kMuted, "%s", T("This is on their side, not in CIMA Box. Click to open their status page."));
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
        right = a.x - em() * 0.8f;
    }

    // Listen is on: what it's listening to, from any page ("Listening to VRChat"). Lights up while
    // someone talks; click to open the Listen page.
    if (m.cfg.listen.on) {
        const ListenSettings& ls = m.cfg.listen;
        std::string what;
        if (ls.source == kSrcApp) {
            what = ls.app;
            if (what.size() > 4 && (what.compare(what.size() - 4, 4, ".exe") == 0 || what.compare(what.size() - 4, 4, ".EXE") == 0))
                what.resize(what.size() - 4);
            if (!what.empty() && what[0] >= 'a' && what[0] <= 'z') what[0] = char(what[0] - 32);
        } else if (ls.source == kSrcSpeakers) {
            what = ls.speakers.empty() ? std::string(T("your speakers")) : ls.speakers;
        } else {
            what = ls.input.empty() ? std::string(T("your microphone")) : ls.input;
        }
        const bool problem = !m.listen.error.empty();
        const bool waiting = !problem && m.listen.status.rfind("Waiting", 0) == 0;
        const bool hearing = !problem && !waiting && m.listen.hearing;
        const char* fmt = problem ? TF("Listen has a problem") : waiting ? TF("Waiting for %s") : TF("Listening to %s");
        const float room = right - leftEnd - em() * 12.f;  // leave the search box some room
        char label[200];
        std::string shown = what;
        for (;;) {  // shorten a long device name until it fits
            std::snprintf(label, sizeof(label), fmt, shown.c_str());
            if (ImGui::CalcTextSize(label).x + em() * 2.6f <= std::min(room, em() * 20.f) || shown.size() <= 6) break;
            // The mark of an earlier pass comes off first: otherwise it is the "letter" that gets removed and put
            // back, for ever, and the window stops answering.
            if (shown.size() > 3 && shown.compare(shown.size() - 3, 3, "\xE2\x80\xA6") == 0) shown.resize(shown.size() - 3);
            size_t cut = shown.empty() ? 0 : shown.size() - 1;
            while (cut > 0 && (static_cast<unsigned char>(shown[cut]) & 0xC0) == 0x80) --cut;  // whole letters only
            shown = shown.substr(0, cut);
            while (!shown.empty() && shown.back() == ' ') shown.pop_back();
            if (shown.empty()) break;
            shown += "\xE2\x80\xA6";  // …
        }
        const ImVec2 lsz = ImGui::CalcTextSize(label);
        const float pw = lsz.x + em() * 2.6f, ph = ImGui::GetFrameHeight();
        if (pw <= room) {
            const ImVec2 a(right - pw, p.y + (h - ph) * 0.5f);
            ImGui::SetCursorScreenPos(a);
            if (ImGui::InvisibleButton("##listenpill", ImVec2(pw, ph))) m.cfg.page = kPageListen;
            const bool hot = ImGui::IsItemHovered();
            const ImVec4 c = problem ? kDanger : waiting ? kBusy : hearing ? kSignal : kText;
            const float r = ImGui::GetStyle().FrameRounding;
            // While someone talks the pill glows softly, pulsing with time.
            const float pulse = hearing ? 0.10f + 0.06f * std::sin(float(ImGui::GetTime()) * 5.f) : 0.05f;
            dl->AddRectFilled(a, ImVec2(a.x + pw, a.y + ph), col(ImVec4(c.x, c.y, c.z, hot ? pulse + 0.06f : pulse)), r);
            dl->AddRect(a, ImVec2(a.x + pw, a.y + ph), col(ImVec4(c.x, c.y, c.z, hot ? 0.8f : 0.35f)), r);
            drawIcon(dl, kIcHeadphones, ImVec2(a.x + em() * 0.95f, a.y + ph * 0.5f), em() * 0.95f, col(c));
            dl->AddText(ImVec2(a.x + em() * 1.75f, a.y + (ph - lsz.y) * 0.5f), col(hot ? kText : ImVec4(c.x, c.y, c.z, 1.f)), label);
            if (hot) {
                ImGui::BeginTooltip();
                ImGui::PushTextWrapPos(em() * 26.f);
                if (problem) ImGui::TextColored(kDanger, "%s", T(m.listen.error));
                else if (shown != what) ImGui::TextUnformatted(what.c_str());
                ImGui::TextColored(kMuted, "%s", T("Captions are on. Click to open the Listen page."));
                ImGui::PopTextWrapPos();
                ImGui::EndTooltip();
            }
            right = a.x - em() * 0.8f;
        }
    }

    // Find a setting or feature: looks like a search box, opens the search (Ctrl+F too).
    {
        const float fw = std::min(em() * 17.f, right - leftEnd);
        if (fw > em() * 2.4f) {
            const float fh = ImGui::GetFrameHeight();
            const ImVec2 a(right - fw, p.y + (h - fh) * 0.5f);
            ImGui::SetCursorScreenPos(a);
            if (ImGui::InvisibleButton("##find", ImVec2(fw, fh))) m.findOpen = true;
            const bool hot = ImGui::IsItemHovered();
            dl->AddRectFilled(a, ImVec2(a.x + fw, a.y + fh), col(hot ? kFieldHover : kPanel), ImGui::GetStyle().FrameRounding);
            const ImVec2 c(a.x + em() * 0.85f, a.y + fh * 0.47f);
            const ImU32 ic = col(hot ? kText : kMuted);
            dl->AddCircle(c, em() * 0.32f, ic, 16, 1.6f);
            dl->AddLine(ImVec2(c.x + em() * 0.23f, c.y + em() * 0.23f), ImVec2(c.x + em() * 0.5f, c.y + em() * 0.5f), ic, 1.8f);
            if (fw > em() * 8.f) {
                const char* hint = T("Find a setting or feature");
                const char* keys = "Ctrl F";
                ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.8f);
                const ImVec2 ks = ImGui::CalcTextSize(keys);
                const ImVec2 ka(a.x + fw - ks.x - em() * 0.9f, a.y + (fh - ks.y) * 0.5f);
                dl->AddRect(ImVec2(ka.x - em() * 0.3f, ka.y - em() * 0.08f), ImVec2(ka.x + ks.x + em() * 0.3f, ka.y + ks.y + em() * 0.08f), col(kLine), em() * 0.25f);
                dl->AddText(ka, col(kMuted), keys);
                ImGui::PopFont();
                dl->PushClipRect(a, ImVec2(ka.x - em() * 0.6f, a.y + fh), true);
                dl->AddText(ImVec2(a.x + em() * 1.6f, a.y + (fh - em()) * 0.5f), ic, hint);
                dl->PopClipRect();
            }
            if (hot) ImGui::SetTooltip("%s", T("Find a setting (Ctrl+F)"));
        }
    }
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h));
    ImGui::Dummy(ImVec2(w, em() * 0.5f));
}

// ---------------------------------------------------------------- notices and fixes

// A notice for a couple of seconds at the bottom of the window (any view: the full window, the
// mini window, the caption window over the game), so a hotkey pressed in a game shows it worked.
void noticeToast(const UiModel& m) {
    static int seen = 0;
    static double at = -100.0;
    if (m.noticeSerial != seen) { seen = m.noticeSerial; at = ImGui::GetTime(); }
    const double age = ImGui::GetTime() - at;
    if (m.notice.empty() || age > 2.6) return;
    const float alpha = age < 0.15 ? float(age / 0.15) : age > 2.1 ? float((2.6 - age) / 0.5) : 1.f;
    char text[256];
    std::snprintf(text, sizeof(text), TF(m.notice.c_str()), T(m.noticeArg.c_str()));
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const ImVec2 ws = ImGui::GetMainViewport()->Size, wp = ImGui::GetMainViewport()->Pos;
    ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase);
    const ImVec2 ts = ImGui::CalcTextSize(text, nullptr, false, ws.x - em() * 4.f);
    const ImVec2 pad(em() * 1.1f, em() * 0.6f);
    // The mini window has its controls at the bottom: the notice goes near the top there.
    const float y = m.mini ? wp.y + em() * 2.6f : wp.y + ws.y - ts.y - pad.y * 2 - em() * 1.2f;
    const ImVec2 a(wp.x + (ws.x - ts.x) * 0.5f - pad.x, y);
    const ImVec2 b(a.x + ts.x + pad.x * 2, a.y + ts.y + pad.y * 2);
    dl->AddRectFilled(a, b, col(ImVec4(kPanel.x, kPanel.y, kPanel.z, 0.97f * alpha)), em() * 0.6f);
    dl->AddRect(a, b, col(ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.8f * alpha)), em() * 0.6f, 0, 1.4f);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(a.x + pad.x, a.y + pad.y), col(ImVec4(kText.x, kText.y, kText.z, alpha)),
                text, nullptr, ws.x - em() * 4.f);
    ImGui::PopFont();
}

// What fixes a problem: the setting to go to, or looking for devices again. Never a payment page.
struct ErrorFix { const char* label; const char* jumpTo; bool rescan; };
ErrorFix errorFix(const std::string& e) {
    auto has = [&e](const char* s) { return e.find(s) != std::string::npos; };
    if (has("microphone")) return {"Pick a microphone", "Microphone", true};
    if (has("output device")) return {"Pick where it goes", "Send the new voice to", true};
    if (has("API key") || has("Add your ") || (has("key") && (has("rejected") || has("refused") || has("didn't accept"))))
        return {"Open Accounts", "Accounts", false};
    if (has("no credit left") || has("No credit left") || has("free characters are used up")) return {"Open Accounts", "Accounts", false};
    if (has("translation service") || has("Switch to DeepL") || has("DeepL key")) return {"Change the service", "Translation service", false};
    if (has("Pick a voice")) return {"Pick a voice", "Voice", false};
    if (has("spoken language")) return {"Pick your language", "I speak", false};
    return {nullptr, nullptr, false};
}
void errorFixButtons(UiModel& m, UiActions& act, const std::string& e) {
    const ErrorFix f = errorFix(e);
    if (!f.label) return;
    auto w = [](const char* l) { return ImGui::CalcTextSize(T(l)).x + em() * 2.4f; };
    if (button(f.label, true, w(f.label))) findJumpTo(m, f.jumpTo);
    if (f.rescan) {
        ImGui::SameLine(0, em() * 0.5f);
        if (button("Look for devices again", false, w("Look for devices again"))) act.rescanDevices = true;
    }
}

// ---------------------------------------------------------------- Check my setup

void checkWindow(UiModel& m, UiActions& act) {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x * 0.5f, vp->Pos.y + vp->Size.y * 0.5f), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(em() * 38.f, vp->Size.x - em() * 2.f), 0), ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, vp->Size.y - em() * 2.f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, kPopup);
    ImGui::PushStyleColor(ImGuiCol_TitleBg, kPanel);
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, kPanel);
    ImGui::PushStyleColor(ImGuiCol_Border, kLine);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(em() * 1.4f, em() * 1.2f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, em() * 0.8f);
    bool open = true;
    char title[96];
    std::snprintf(title, sizeof(title), "%s###checksetup", T("Check my setup"));
    if (ImGui::Begin(title, &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::PushTextWrapPos(0.f);
        note("Each step says what to do. It takes about a minute.");
        if (!m.checkPrompt.empty()) {  // what to do now, in a box that's hard to miss
            gap(0.3f);
            const ImVec2 a = ImGui::GetCursorScreenPos();
            const float w = ImGui::GetContentRegionAvail().x;
            ImGui::GetWindowDrawList()->ChannelsSplit(2);
            ImGui::GetWindowDrawList()->ChannelsSetCurrent(1);
            ImGui::SetCursorScreenPos(ImVec2(a.x + em() * 0.8f, a.y + em() * 0.55f));
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + w - em() * 1.6f);
            ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 1.05f);
            ImGui::TextUnformatted(T(m.checkPrompt));
            ImGui::PopFont();
            ImGui::PopTextWrapPos();
            const float h = ImGui::GetItemRectMax().y - a.y + em() * 0.55f;
            ImGui::GetWindowDrawList()->ChannelsSetCurrent(0);
            ImGui::GetWindowDrawList()->AddRectFilled(a, ImVec2(a.x + w, a.y + h), col(ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.16f)), em() * 0.5f);
            ImGui::GetWindowDrawList()->AddRect(a, ImVec2(a.x + w, a.y + h), col(kSignal), em() * 0.5f, 0, 1.4f);
            ImGui::GetWindowDrawList()->ChannelsMerge();
            ImGui::SetCursorScreenPos(ImVec2(a.x, a.y + h));
            ImGui::Dummy(ImVec2(w, 0));
        }
        gap(0.4f);
        const ImVec4 kGood = kVoices[2];
        for (size_t i = 0; i < m.check.size(); ++i) {
            const CheckItem& c = m.check[i];
            ImGui::PushID(int(i));
            const ImVec2 p = ImGui::GetCursorScreenPos();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec2 dot(p.x + em() * 0.6f, p.y + em() * 0.65f);
            const float r = em() * 0.5f;
            switch (c.state) {
            case kCheckNow: {
                const float pulse = 0.55f + 0.45f * std::sin(float(ImGui::GetTime()) * 5.f);
                dl->AddCircleFilled(dot, r, col(ImVec4(kSignal.x, kSignal.y, kSignal.z, pulse)), 20);
                break;
            }
            case kCheckOk:
                dl->AddCircleFilled(dot, r, col(kGood), 20);
                dl->AddLine(ImVec2(dot.x - r * 0.45f, dot.y), ImVec2(dot.x - r * 0.1f, dot.y + r * 0.38f), col(kBg), 2.f);
                dl->AddLine(ImVec2(dot.x - r * 0.1f, dot.y + r * 0.38f), ImVec2(dot.x + r * 0.5f, dot.y - r * 0.38f), col(kBg), 2.f);
                break;
            case kCheckProblem:
                dl->AddCircleFilled(dot, r, col(kDanger), 20);
                dl->AddLine(ImVec2(dot.x, dot.y - r * 0.5f), ImVec2(dot.x, dot.y + r * 0.12f), col(kBg), 2.2f);
                dl->AddCircleFilled(ImVec2(dot.x, dot.y + r * 0.45f), 1.4f, col(kBg));
                break;
            case kCheckNote:
                dl->AddCircle(dot, r, col(kMuted), 20, 1.5f);
                dl->AddLine(ImVec2(dot.x - r * 0.4f, dot.y), ImVec2(dot.x + r * 0.4f, dot.y), col(kMuted), 1.8f);
                break;
            default:
                dl->AddCircle(dot, r, col(kLine), 20, 1.5f);
                break;
            }
            ImGui::SetCursorScreenPos(ImVec2(p.x + em() * 1.7f, p.y));
            ImGui::BeginGroup();
            ImGui::PushTextWrapPos(0.f);
            ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase);
            ImGui::TextColored(c.state == kCheckWaiting ? kMuted : kText, "%s", T(c.title));
            ImGui::PopFont();
            if (!c.detail.empty()) {
                char b[1200];
                std::snprintf(b, sizeof(b), TF(c.detail.c_str()), c.arg1.c_str(), c.arg2.c_str());
                ImGui::TextColored(c.state == kCheckProblem ? kDanger : kMuted, "%s", b);
            }
            if (!c.fix.empty()) {
                if (button(c.fix.c_str(), true, ImGui::CalcTextSize(T(c.fix)).x + em() * 2.4f)) {
                    if (c.fixJump == "sound") act.openSoundPanel = true;
                    else {
                        m.checkOpen = false;
                        if (m.mini) act.setMini = 0;
                        findJumpTo(m, c.fixJump.c_str());
                    }
                }
            }
            ImGui::PopTextWrapPos();
            ImGui::EndGroup();
            ImGui::PopID();
            gap(0.45f);
        }
        gap(0.2f);
        if (m.checkRunning) {
            if (button("Stop the check", false, em() * 9.f)) act.stopCheck = true;
        } else {
            int problems = 0;
            for (const CheckItem& c : m.check) problems += c.state == kCheckProblem;
            if (!m.check.empty() && m.check.back().state != kCheckWaiting) {
                ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase);
                ImGui::TextColored(problems ? kDanger : kGood, "%s", T(problems ? "Fix the red ones, then run it again." : "Everything looks good."));
                ImGui::PopFont();
                gap(0.2f);
            }
            if (button("Run it again", true, em() * 9.f)) act.startCheck = true;
            ImGui::SameLine(0, em() * 0.6f);
            if (button("Close", false, em() * 7.f)) { m.checkOpen = false; act.stopCheck = true; }
        }
        ImGui::PopTextWrapPos();
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(4);
    if (!open) { m.checkOpen = false; act.stopCheck = true; }
}

// ---------------------------------------------------------------- Home

// A rounded card that grows to fit what's in it.
bool beginCard(const char* id, float width = 0.f) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(em() * 1.3f, em() * 1.1f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, em() * 0.9f);
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
    const bool open = ImGui::BeginChild(id, ImVec2(width, 0),
                                        ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding,
                                        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    return open;
}
void endCard() { ImGui::EndChild(); }

// The mic level as bars, newest on the right, kept for the last couple of seconds.
void levelBars(const UiModel& m, ImVec2 a, ImVec2 size, int count) {
    static float hist[64] = {};
    static double next = 0;
    if (ImGui::GetTime() >= next) {
        next = ImGui::GetTime() + 0.05;
        std::memmove(hist, hist + 1, sizeof(float) * 63);
        hist[63] = m.cfg.enabled ? clamp01((m.levelDb + 60.f) / 55.f) : 0.f;
    }
    count = std::max(8, std::min(64, count));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float slot = size.x / float(count), bw = std::max(2.f, slot * 0.55f);
    for (int i = 0; i < count; ++i) {
        const float v = hist[64 - count + i];
        const float bh = std::max(bw, v * size.y);
        const float x = a.x + slot * float(i) + (slot - bw) * 0.5f, cy = a.y + size.y * 0.5f;
        const bool loud = v > clamp01((m.cfg.thresholdDb + 60.f) / 55.f);
        dl->AddRectFilled(ImVec2(x, cy - bh * 0.5f), ImVec2(x + bw, cy + bh * 0.5f), col(loud && m.cfg.enabled ? kSignal : kFieldActive), bw * 0.5f);
    }
}

// Text with clickable words in it ("You speak [English], they hear [Japanese]..."), wrapped to
// the width. `format` has %1, %2, %3 where the chips go, so translations can put them anywhere.
// Returns the chip that was clicked (1..3), or 0.
int sentenceWithChips(const char* format, const std::vector<std::string>& chips, float scale) {
    ImGui::PushID(format);  // each sentence's words have their own IDs (two sentences can share a window)
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * scale);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float avail = ImGui::GetContentRegionAvail().x;
    const float lineH = ImGui::GetFontSize() * 1.75f, padX = em() * 0.3f;
    const char* s = T(format);
    const bool rtl = bidi::hasRtl(s, s + std::strlen(s));  // Arabic: lay the pieces out from the right

    // Split into words, spaces and chips, then place them one after another, wrapping as needed.
    struct Piece { std::string text; int chip; float w; };  // chip: -1 = word, -2 = space, else index
    std::vector<Piece> pieces;
    std::string word;
    auto flush = [&]() { if (!word.empty()) pieces.push_back({word, -1, ImGui::CalcTextSize(word.c_str()).x}); word.clear(); };
    for (const char* q = s; *q; ++q) {
        if (*q == '%' && q[1] >= '1' && q[1] <= '9') {
            flush();
            const size_t i = size_t(q[1] - '1');
            ++q;
            if (i >= chips.size()) continue;
            ImGui::PushFont(gSemibold, ImGui::GetFontSize());
            pieces.push_back({chips[i], int(i), ImGui::CalcTextSize(chips[i].c_str()).x + padX * 2});
            ImGui::PopFont();
        } else if (*q == ' ') {
            flush();
            pieces.push_back({" ", -2, ImGui::CalcTextSize(" ").x});
        } else {
            word += *q;
        }
    }
    flush();

    int clicked = 0;
    float used = 0.f, y = start.y;
    for (const Piece& pc : pieces) {
        if (pc.chip == -2 && used == 0.f) continue;  // no space at the start of a line
        if (used + pc.w > avail && used > 0.f) { used = 0.f; y += lineH; if (pc.chip == -2) continue; }
        const float x = rtl ? start.x + avail - used - pc.w : start.x + used;
        used += pc.w;
        if (pc.chip == -2) continue;
        if (pc.chip == -1) {
            dl->AddText(ImVec2(x, y + (lineH - ImGui::GetFontSize()) * 0.5f), col(kText), pc.text.c_str());
            continue;
        }
        const ImVec2 a(x, y + lineH * 0.08f), b(x + pc.w, y + lineH * 0.92f);
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(pc.chip);
        if (ImGui::InvisibleButton("##chip", ImVec2(pc.w, b.y - a.y))) clicked = pc.chip + 1;
        const bool hot = ImGui::IsItemHovered();
        ImGui::PopID();
        dl->AddRectFilled(a, b, col(hot ? kFieldHover : kField), em() * 0.3f, ImDrawFlags_RoundCornersTop);
        dl->AddRectFilled(ImVec2(a.x, b.y - 2.f), b, col(kSignal));
        ImGui::PushFont(gSemibold, ImGui::GetFontSize());
        dl->AddText(ImVec2(a.x + padX, y + (lineH - ImGui::GetFontSize()) * 0.5f), col(kText), pc.text.c_str());
        ImGui::PopFont();
    }
    ImGui::PopFont();
    ImGui::PopID();
    ImGui::SetCursorScreenPos(ImVec2(start.x, y + lineH));
    ImGui::Dummy(ImVec2(0, 0));
    return clicked;
}

std::string languageName(const std::string& code, const char* none) {
    if (code.empty()) return T(none);
    const Language* l = findLanguage(code);
    return l ? T(l->name) : code;
}
std::string voiceName(const UiModel& m) {
    if (m.cfg.runMode == kModeLocal && clonesVoice(m.cfg.localEngine))
        return !m.matchPack.voiceName.empty() ? m.matchPack.voiceName : T(m.cfg.localEngine == 5 ? "Qwen3-TTS's voice" : "OmniVoice's voice");
    if (m.cfg.runMode == kModeLocal && m.cfg.localEngine == 1) return m.cfg.localTtsVoice.empty() ? T("your voice program") : m.cfg.localTtsVoice;
    if (m.cfg.runMode == kModeLocal) {  // one of Local Voice's own
        return T(kLocalVoices[std::max(0, std::min(Speak::kVoices - 1, m.cfg.localVoice))]);
    }
    if (m.cfg.runMode == kModeFish)
        for (const auto& added : m.cfg.fishVoices)
            if (added.first == m.cfg.voiceId) return added.second;
    for (const Voice& v : m.voices)
        if (v.id == m.cfg.voiceId) return v.name;
    return m.cfg.voiceId.empty() ? T("a voice you pick") : m.cfg.voiceId;
}
std::string deviceName(const std::string& d) {
    if (d.empty()) return T("the default speakers");
    const size_t paren = d.find(" (");
    return paren != std::string::npos && paren > 3 ? d.substr(0, paren) : d;
}

// The quick toggles: shortcuts to the extras people use most. Each knows how to show and switch
// itself, and where its full settings are.
struct Tile {
    const char* id;
    int icon;
    const char* name;
    const char* what;
    const char* settingsLabel;  // the setting "Find a setting" jumps to for its full settings
};
const Tile kTiles[] = {
    {"live", kIcWave, "Live transcription", "Voice starts sooner after you talk", "Live transcription"},
    {"emotion", kIcFace, "Carry my emotion", "Laughs, whispers and excitement come through", "Carry my emotion"},
    {"chatbox", kIcChat, "VRChat chatbox", "Your words above your head", "Show in VRChat chatbox"},
    {"chatonly", kIcChat, "Chatbox only, no voice", "Translated above your head, in your own voice", "Chatbox only, no voice"},
    {"listen", kIcHeadphones, "Captions of others", "Read what people say, translated", "Listen to"},
    {"ear", kIcSpeaker, "Hear them in my ear", "Others, translated, in your headphones", "Hear them in my ear"},
    {"screen", kIcScreen, "Screen translation", "Read game text in your language", "Screen translation"},
    {"overlay", kIcCaptions, "Captions over the game", "Subtitles on top of your game", "Caption window over the game"},
    {"meaning", kIcCheck, "What my line means", "Checks your line. Uses extra characters", "Show what my translated line means"},
    {"answer", kIcSwap, "Answer in their language", "Follows who you talk to", "Answer in their language"},
    {"cancel", kIcCancel, "Cancel before it's spoken", "A moment to stop a misheard line", "Cancel before it's spoken"},
    {"swear", kIcBeep, "Clean up my swearing", "Soften or beep your swear words", "Clean up my swearing"},
    {"vr", kIcVR, "Captions in VR", "Captions inside your headset", "Where"},
    {"best", kIcStar, "Best translations", "Bigger AI models, a bit slower", "Best translations"},
    {"history", kIcClock, "Keep a history", "Saves the conversation each day", "Keep a history"},
    {"learn", kIcBook, "Learning mode", "See how to read what's said", "Learning mode"},
    {"deeplwords", kIcWords, "Words for DeepL", "Words the AI softens, kept as said", "Words for DeepL"},
    {"phrases", kIcBookmark, "Quick phrases", "One click for lines you say a lot", "Quick phrases"},
    {"check", kIcCheck, "Check my setup", "A one-minute test of your mic, cable and keys", "Check my setup"},
    {"words", kIcWords, "My word list", "Names written your way, never translated", "My word list"},
    {"share", kIcChat, "Share a setup", "Copy your setup for a friend, without your keys", "Profiles"},
};
const char* const kDefaultTiles[] = {"live", "emotion", "chatbox", "chatonly", "listen", "ear", "screen", "overlay", "answer", "meaning"};

// -1 = not an on/off feature (it opens something), else 0 / 1.
int tileOn(const UiModel& m, const std::string& id) {
    const Settings& c = m.cfg;
    if (id == "live") return c.liveStt;
    if (id == "emotion") return c.emotion;
    if (id == "chatbox") return c.chatbox;
    if (id == "chatonly") return c.chatbox && c.chatOnly && c.engine != kVoiceChanger;
    if (id == "listen") return c.listen.on;
    if (id == "ear") return c.fx.hearThem;
    if (id == "screen") return c.screen.on;
    if (id == "meaning") return c.showMeaning;
    if (id == "answer") return c.fx.answerTheirs;
    if (id == "cancel") return c.fx.previewMs > 0;
    if (id == "swear") return c.fx.voiceSwear != kSwearKeep;
    if (id == "vr") return c.vr.on;
    if (id == "best") return c.fx.best;
    if (id == "history") return c.fx.keepHistory;
    if (id == "learn") return c.fx.learning;
    if (id == "deeplwords") return c.fx.deeplWordsOn;
    return -1;
}

// Clicking a tile: switches it, or (when it needs a choice first) opens its settings.
void tileClick(UiModel& m, UiActions& act, const Tile& t) {
    Settings& c = m.cfg;
    const std::string id = t.id;
    if (id == "live") c.liveStt = !c.liveStt;
    else if (id == "emotion") c.emotion = !c.emotion;
    else if (id == "chatbox") c.chatbox = !c.chatbox;
    else if (id == "chatonly") setChatOnly(c, !(c.chatbox && c.chatOnly));
    else if (id == "listen") c.listen.on = !c.listen.on;
    else if (id == "ear") {
        c.fx.hearThem = !c.fx.hearThem;
        if (c.fx.hearThem) c.listen.on = true;  // it reads out the captions, so they need to be on
    }
    else if (id == "screen") {
        if (!c.screen.agreed || c.screen.on) { if (c.screen.on) c.screen.on = false; else findJumpTo(m, t.settingsLabel); }
        else c.screen.on = true;
    }
    else if (id == "meaning") c.showMeaning = !c.showMeaning;
    else if (id == "answer") c.fx.answerTheirs = !c.fx.answerTheirs;
    else if (id == "cancel") c.fx.previewMs = c.fx.previewMs > 0 ? 0 : 1200;
    else if (id == "swear") c.fx.voiceSwear = c.fx.voiceSwear == kSwearKeep ? kSwearSoften : kSwearKeep;
    else if (id == "vr") c.vr.on = !c.vr.on;
    else if (id == "best") c.fx.best = !c.fx.best;
    else if (id == "history") c.fx.keepHistory = !c.fx.keepHistory;
    else if (id == "learn") c.fx.learning = !c.fx.learning;
    else if (id == "deeplwords") { if (c.fx.deeplWords.empty() && !c.fx.deeplWordsOn) findJumpTo(m, t.settingsLabel); else c.fx.deeplWordsOn = !c.fx.deeplWordsOn; }
    else if (id == "overlay") act.openCaptionWindow = true;
    else if (id == "phrases") m.cfg.page = kPageText;
    else if (id == "check") act.startCheck = true;
    else if (id == "words" || id == "share") findJumpTo(m, t.settingsLabel);
}

// Why a tile can't do anything right now (nullptr = it can). `locked`: clicking it would change nothing.
const char* tileNeeds(const UiModel& m, const std::string& id, bool& locked) {
    const Settings& c = m.cfg;
    locked = true;
    if (id == "live" && c.runMode != kModeEleven) return "Only with ElevenLabs";
    if (id == "emotion" && c.runMode == kModeLocal) return "Not in Local Voice";
    locked = false;
    if ((id == "meaning" || id == "answer") && c.engine != kTranslate) return "Only in Translate mode";
    if (id == "chatonly" && c.engine == kVoiceChanger) return "Not in Changer mode";
    if ((id == "best" || id == "learn") && !isAiService(c.translateService)) return "Needs an AI translator";
    return nullptr;
}

std::vector<const Tile*> homeTiles(const UiModel& m) {
    std::vector<const Tile*> out;
    const bool picked = !m.cfg.homeTiles.empty();
    auto add = [&](const std::string& id) {
        bool locked = false;
        // The usual set leaves out what this voice service doesn't have. A tile you picked yourself always shows, and says why.
        if (!picked && tileNeeds(m, id, locked) && locked) return;
        for (const Tile& t : kTiles)
            if (id == t.id && std::find(out.begin(), out.end(), &t) == out.end()) out.push_back(&t);
    };
    if (!picked) for (const char* id : kDefaultTiles) add(id);
    else for (const std::string& id : m.cfg.homeTiles) add(id);
    return out;
}

void tileGrid(UiModel& m, UiActions& act) {
    std::vector<const Tile*> tiles = homeTiles(m);
    if (!m.cfg.showAll && m.cfg.homeTiles.empty() && tiles.size() > 6) tiles.resize(6);  // Simple view: the first two rows of the usual set
    const float w = ImGui::GetContentRegionAvail().x, gapW = em() * 0.7f;
    const int cols = std::max(2, std::min(4, int((w + gapW) / (em() * 12.5f + gapW))));
    const float tw = std::floor((w - gapW * float(cols - 1)) / float(cols)), th = em() * 6.8f, armW = em() * 1.9f;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    for (size_t i = 0; i < tiles.size(); ++i) {
        const Tile& t = *tiles[i];
        const int r = int(i) / cols, cIdx = int(i) % cols;
        const ImVec2 a(origin.x + float(cIdx) * (tw + gapW), origin.y + float(r) * (th + gapW)), b(a.x + tw, a.y + th);
        bool locked = false;
        const char* needs = tileNeeds(m, t.id, locked);
        const int on = locked ? 0 : tileOn(m, t.id);
        const bool lit = on == 1 && !needs;  // switched on and doing something
        ImGui::PushID(t.id);
        ImGui::SetCursorScreenPos(a);
        const bool pressed = ImGui::InvisibleButton("##tile", ImVec2(tw - armW, th)) && !locked;
        const bool hot = ImGui::IsItemHovered();
        if (hot && !locked) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::SetCursorScreenPos(ImVec2(b.x - armW, a.y));
        const bool more = ImGui::InvisibleButton("##arm", ImVec2(armW, th));
        const bool armHot = ImGui::IsItemHovered();
        if (armHot) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("%s", T("Its full settings"));
        }
        ImGui::PopID();
        const ImVec4 wash(kSignal.x, kSignal.y, kSignal.z, hot || armHot ? 0.20f : 0.13f);
        dl->AddRectFilled(a, b, col((hot && !locked) || armHot ? kFieldHover : kPanel), em() * 0.8f);
        if (lit) dl->AddRectFilled(a, b, col(wash), em() * 0.8f);
        dl->AddRect(a, b, col(lit ? kSignal : on == 1 ? kBusy : kLine), em() * 0.8f, 0, lit ? 2.f : 1.f);
        dl->AddLine(ImVec2(b.x - armW, a.y + em() * 0.7f), ImVec2(b.x - armW, b.y - em() * 0.7f), col(kLine), 1.f);
        const ImVec2 cc(b.x - armW * 0.5f, a.y + th * 0.5f);
        const float cs = em() * 0.28f;
        dl->AddLine(ImVec2(cc.x - cs * 0.4f, cc.y - cs), ImVec2(cc.x + cs * 0.4f, cc.y), col(armHot ? kSignal : kMuted), 1.8f);
        dl->AddLine(ImVec2(cc.x + cs * 0.4f, cc.y), ImVec2(cc.x - cs * 0.4f, cc.y + cs), col(armHot ? kSignal : kMuted), 1.8f);
        // Icon in a soft square, the state in a pill on the right, then the name and what it does.
        const float pad = em() * 0.8f, isz = em() * 2.05f;
        const ImVec2 ia(a.x + pad, a.y + pad);
        dl->AddRectFilled(ia, ImVec2(ia.x + isz, ia.y + isz), col(lit ? kSignal : kField), em() * 0.45f);
        drawIcon(dl, t.icon, ImVec2(ia.x + isz * 0.5f, ia.y + isz * 0.5f), isz * 0.58f, col(lit ? kOnSignal : locked ? kLine : kMuted));
        const char* state = locked ? T("Not here") : on == 1 ? T("On") : on == 0 ? T("Off") : t.icon == kIcCaptions ? T("Open") : t.icon == kIcCheck ? T("Run") : T("Edit");
        ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 0.86f);
        const ImVec2 ss = ImGui::CalcTextSize(state);
        const float pillH = ss.y + em() * 0.3f, pillW = ss.x + em() * 1.0f;
        const ImVec2 pa(b.x - armW - pad * 0.6f - pillW, ia.y + (isz - pillH) * 0.5f);
        dl->AddRectFilled(pa, ImVec2(pa.x + pillW, pa.y + pillH), col(lit ? kSignal : kField), pillH * 0.5f);
        dl->AddText(ImVec2(pa.x + em() * 0.5f, pa.y + em() * 0.15f), col(lit ? kOnSignal : on == 1 ? kBusy : kMuted), state);
        ImGui::PopFont();
        dl->PushClipRect(a, ImVec2(b.x - armW - em() * 0.3f, b.y), true);
        {
            const float room = tw - armW - pad * 1.4f, base = ImGui::GetStyle().FontSizeBase;
            ImGui::PushFont(gSemibold, base);
            const float nw = ImGui::CalcTextSize(T(t.name)).x;
            ImGui::PopFont();
            ImGui::PushFont(gSemibold, nw > room ? base * std::max(0.72f, room / nw) : base);
            dl->AddText(ImVec2(a.x + pad, ia.y + isz + em() * 0.35f), col(locked ? kMuted : kText), T(t.name));
            ImGui::PopFont();
        }
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.82f);
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(a.x + pad, ia.y + isz + em() * 1.55f), col(needs ? kBusy : kMuted), T(needs ? needs : t.what), nullptr,
                    tw - armW - pad * 1.5f);
        ImGui::PopFont();
        dl->PopClipRect();
        if (hot) {
            if (needs) ImGui::SetTooltip("%s\n%s", T(t.what), T(needs));
            else ImGui::SetTooltip("%s", T(t.what));
        }
        if (pressed) tileClick(m, act, t);
        if (more) findJumpTo(m, t.settingsLabel);
    }
    const int rows = (int(tiles.size()) + cols - 1) / cols;
    ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + float(rows) * (th + gapW) - gapW));
    ImGui::Dummy(ImVec2(w, 0));
}

// Pick which quick toggles Home shows.
void editTilesPopup(UiModel& m) {
    if (!ImGui::BeginPopup("##edittiles")) return;
    ImGui::PushTextWrapPos(em() * 22.f);
    heading("Quick toggles", 1.05f);
    note("Pick the shortcuts Home shows (up to 12). Everything is still on its own page.");
    ImGui::PopTextWrapPos();
    gap(0.3f);
    std::vector<std::string> ids;
    for (const Tile* t : homeTiles(m)) ids.push_back(t->id);
    bool changed = false;
    for (const Tile& t : kTiles) {
        bool shownNow = std::find(ids.begin(), ids.end(), t.id) != ids.end();
        bool locked = false;
        const char* needs = tileNeeds(m, t.id, locked);
        ImGui::BeginDisabled(!shownNow && ids.size() >= 12);
        const std::string boxLabel = std::string(T(t.name)) + (needs && locked ? std::string("  (") + T(needs) + ")" : std::string()) + "###" + t.id;
        if (ImGui::Checkbox(boxLabel.c_str(), &shownNow)) {
            changed = true;
            if (shownNow) ids.push_back(t.id);
            else ids.erase(std::find(ids.begin(), ids.end(), t.id));
        }
        ImGui::EndDisabled();
    }
    if (changed) m.cfg.homeTiles = ids;
    gap(0.3f);
    if (button("Back to the usual ones")) m.cfg.homeTiles.clear();
    ImGui::EndPopup();
}

// The extras someone hasn't tried, one at a time, so new people find what makes the app useful.
// Home, beside "Around you": hear the voice before anyone else does, and the guided check.
void testCard(UiModel& m, UiActions& act) {
    ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 0.86f);
    ImGui::TextColored(kSignal, "%s", T("Test it"));
    ImGui::PopFont();
    const bool local = m.cfg.runMode == kModeLocal;
    // shortcut: in ElevenLabs mode this is ElevenLabs' own free sample of the voice, not a line made for you (that would cost credits); clones have none.
    const std::string id = local ? std::string("local") : m.cfg.voiceId;
    note(local ? "Hear the voice people will hear. Only you hear this." : "Hear a sample of your voice. Only you hear this.");
    ImGui::BeginDisabled(id.empty());
    const bool playing = !id.empty() && m.previewing == id;
    if (button(playing ? "Stop" : "Hear my voice", true)) m.previewWanted = playing ? std::string("stop") : id;
    ImGui::EndDisabled();
    if (button("Check my setup")) act.startCheck = true;
}

void newToYou(UiModel& m, UiActions& act) {
    static int at = 0;
    static const char* const kIdeas[] = {"screen", "words", "ear", "listen", "share", "chatbox", "live", "emotion", "overlay", "answer", "cancel", "check", "learn", "history", "phrases"};
    const int n = int(sizeof(kIdeas) / sizeof(kIdeas[0]));
    const Tile* pick = nullptr;
    for (int k = 0; k < n && !pick; ++k) {
        const char* id = kIdeas[(at + k) % n];
        if (tileOn(m, id) == 1) continue;
        if (std::strcmp(id, "phrases") == 0 && !m.cfg.fx.quickPhrases.empty()) continue;
        if (std::strcmp(id, "words") == 0 && !m.cfg.fx.words.empty()) continue;
        for (const Tile& t : kTiles)
            if (std::strcmp(t.id, id) == 0) pick = &t;
        if (pick) at = (at + k) % n;
    }
    ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 0.86f);
    ImGui::TextColored(kSignal, "%s", T(pick ? "New to you" : "You've tried everything here"));
    ImGui::PopFont();
    if (!pick) {
        note("Extra features has even more, and Settings has your keys and the look.");
        return;
    }
    heading(pick->name, 1.08f);
    note(pick->what);
    gap(0.4f);
    if (button(std::strcmp(pick->id, "check") == 0 ? "Run it" : "Show me", true, em() * 7.f)) {
        if (std::strcmp(pick->id, "check") == 0) act.startCheck = true;
        else findJumpTo(m, pick->settingsLabel);
    }
    ImGui::SameLine(0, em() * 0.6f);
    if (button("Another", false, em() * 6.f)) at = (at + 1) % n;
}

// What others are saying, from Listen.
void aroundYou(UiModel& m) {
    const ListenSettings& l = m.cfg.listen;
    ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 1.05f);
    ImGui::TextUnformatted(T("Around you"));
    ImGui::PopFont();
    if (!l.on) {
        ImGui::SameLine(0, em() * 0.8f);
        ImGui::TextColored(kMuted, "%s", T("Listen is off"));
        note("Turn it on to read what people around you say, in your language.");
        gap(0.3f);
        if (button("Turn on Listen", true, em() * 9.f)) m.cfg.listen.on = true;
        ImGui::SameLine(0, em() * 0.6f);
        if (button("Open Listen", false, em() * 8.f)) m.cfg.page = kPageListen;
        return;
    }
    ImGui::SameLine(0, em() * 0.8f);
    ImGui::TextColored(kMuted, "%s", listenState(m).text[0] ? T(listenState(m).text) : "");
    gap(0.2f);
    int shownCount = 0;
    for (auto it = m.captions.rbegin(); it != m.captions.rend() && shownCount < 3; ++it) {
        if (it->pending || it->lines.empty()) continue;
        for (const CaptionLine& line : it->lines) {
            if (shownCount >= 3 || line.text.empty()) continue;
            const ImVec4 who = line.voiceId >= 0 && m.cfg.fx.voiceIds ? kPeople[line.voiceId % 12] : kMuted;
            const ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + em() * 0.3f, p.y + em() * 0.62f), em() * 0.22f, col(who), 12);
            ImGui::SetCursorScreenPos(ImVec2(p.x + em() * 0.9f, p.y));
            ImGui::PushTextWrapPos(0.f);
            ImGui::TextUnformatted(line.text.c_str());
            ImGui::PopTextWrapPos();
            ++shownCount;
        }
    }
    if (shownCount == 0) note("Captions show up here when someone speaks.");
    gap(0.3f);
    if (button("Open Listen", false, em() * 8.f)) m.cfg.page = kPageListen;
}

void homePage(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    ImGui::BeginChild("home", ImVec2(0, 0), 0, ImGuiWindowFlags_NoBackground);

    if (m.firstRun) {  // the voice service in use isn't set up yet
        if (beginCard("welcome")) {
            heading("Welcome to CIMA Box", 1.3f);
            note(c.runMode == kModeLocal  ? "Set up Local Voice to start. The setup walks you through it in a couple of minutes, then this page shows everything at a glance."
                 : c.runMode == kModeFish ? "Add your Fish Audio key to start. The setup walks you through it in a couple of minutes, then this page shows everything at a glance."
                                          : "Add your ElevenLabs key to start. The setup walks you through it in a couple of minutes, then this page "
                                            "shows everything at a glance.");
            gap(0.4f);
            if (button("Start the setup", true, em() * 10.f)) m.setupStep = 0;
        }
        endCard();
        gap(0.6f);
    }

    // ---- You right now: the mic, the mode, your setup in one sentence, what was just said
    if (beginCard("you")) {
        const float w = ImGui::GetContentRegionAvail().x;
        const bool wide = w > em() * 46.f;
        const float speedW = wide ? em() * 14.f : 0.f, leftW = wide ? w - speedW - em() * 2.f : w;
        ImGui::BeginGroup();
        ImGui::PushItemWidth(leftW);
        {
            const float modeW = std::min(em() * 18.f, leftW * 0.55f), barH = em() * 1.6f;
            const ImVec2 p = ImGui::GetCursorScreenPos();
            levelBars(m, ImVec2(p.x, p.y + (ImGui::GetFrameHeight() - barH) * 0.5f), ImVec2(leftW - modeW - em(), barH), int((leftW - modeW) / (em() * 0.55f)));
            ImGui::SetCursorScreenPos(ImVec2(p.x + leftW - modeW, p.y));
            static const char* const kEngines[] = {"Changer", "Re-speak", "Translate"};
            if ((c.runMode == kModeLocal && !kCloneLocally) || c.runMode == kModeFish) {  // neither has a voice changer
                int e = c.engine == kRespeak ? 0 : 1;
                if (segmented("##homeengine", kEngines + 1, 2, &e, modeW)) c.engine = e == 0 ? kRespeak : kTranslate;
            } else {
                segmented("##homeengine", kEngines, 3, &c.engine, modeW);
            }
        }
        gap(0.5f);
        ImGui::BeginChild("sentence", ImVec2(leftW, 0), ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar);
        int chip = 0;
        if (c.engine == kTranslate)
            chip = sentenceWithChips("You speak %1, they hear %2 in %3.",
                                     {languageName(c.spokenLang, "any language"), languageName(c.targetLang, "Pick a language"), voiceName(m)}, 1.3f);
        else if (c.engine == kRespeak)
            chip = sentenceWithChips("You speak %1, they hear it in %2.", {languageName(c.spokenLang, "any language"), voiceName(m)}, 1.3f);
        else
            chip = sentenceWithChips("You talk, they hear you as %1.", {voiceName(m)}, 1.3f);
        const char* const popupFor[3][3] = {{"##pickvoice", nullptr, nullptr},
                                            {"##pickspoken", "##pickvoice", nullptr},
                                            {"##pickspoken", "##picktarget", "##pickvoice"}};
        if (chip > 0 && popupFor[c.engine][chip - 1]) ImGui::OpenPopup(popupFor[c.engine][chip - 1]);
        ImGui::SetNextWindowSizeConstraints(ImVec2(em() * 18.f, 0), ImVec2(em() * 26.f, FLT_MAX));
        if (ImGui::BeginPopup("##pickspoken")) {
            fieldLabel("I speak");
            languageCombo("##homespoken", c.spokenLang, true);
            ImGui::EndPopup();
        }
        ImGui::SetNextWindowSizeConstraints(ImVec2(em() * 18.f, 0), ImVec2(em() * 26.f, FLT_MAX));
        if (ImGui::BeginPopup("##picktarget")) {
            fieldLabel("Translate to");
            languageCombo("##hometarget", c.targetLang, false, c.ttsModel);
            dialectPicker(c);
            ImGui::EndPopup();
        }
        ImGui::SetNextWindowSizeConstraints(ImVec2(em() * 18.f, 0), ImVec2(em() * 26.f, FLT_MAX));
        if (ImGui::BeginPopup("##pickvoice")) {
            fieldLabel("Voice");
            voiceCombo(m);
            ImGui::EndPopup();
        }
        // Where it comes out.
        const std::string dev = deviceName(c.outDevice);
        if (sentenceWithChips(c.monitor ? "Comes out of %1, and your headphones." : "Comes out of %1.", {dev}, 1.0f) == 1)
            ImGui::OpenPopup("##pickout");
        ImGui::SetNextWindowSizeConstraints(ImVec2(em() * 20.f, 0), ImVec2(em() * 30.f, FLT_MAX));
        if (ImGui::BeginPopup("##pickout")) {
            fieldLabel("Send the new voice to");
            if (deviceCombo("##homeout", m.outputDevices, c.outDevice)) act.reopenOutput = true;
            note("For Discord or a game, pick a virtual cable here and choose the same cable as the microphone there.");
            ImGui::EndPopup();
        }
        ImGui::EndChild();

        // The way into everything else.
        gap(0.35f);
        {
            const char* label = T("All voice settings");
            ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase);
            const ImVec2 ls = ImGui::CalcTextSize(label);
            ImGui::PopFont();
            const float bw = ls.x + em() * 3.0f, bh = ImGui::GetFrameHeight() * 1.15f;
            const ImVec2 a = ImGui::GetCursorScreenPos();
            if (ImGui::InvisibleButton("##allvoice", ImVec2(bw, bh))) c.page = kPageVoice;
            const bool hot = ImGui::IsItemHovered();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRect(a, ImVec2(a.x + bw, a.y + bh), col(kSignal), ImGui::GetStyle().FrameRounding, 0, hot ? 2.2f : 1.5f);
            if (hot) dl->AddRectFilled(a, ImVec2(a.x + bw, a.y + bh), col(ImVec4(kSignal.x, kSignal.y, kSignal.z, 0.08f)), ImGui::GetStyle().FrameRounding);
            drawIcon(dl, kIcSliders, ImVec2(a.x + em() * 1.1f, a.y + bh * 0.5f), em() * 1.0f, col(kSignal));
            ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase);
            dl->AddText(ImVec2(a.x + em() * 2.1f, a.y + (bh - em()) * 0.5f), col(kText), label);
            ImGui::PopFont();
            ImGui::SameLine(0, em() * 0.8f);
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (bh - em()) * 0.5f);
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + std::max(em() * 6.f, leftW - bw - em() * 0.8f));
            ImGui::TextColored(kMuted, "%s", T("Dialect, how you talk, model, translation service, mic and more"));
            ImGui::PopTextWrapPos();
        }

        // What was just said.
        gap(0.5f);
        ImGui::GetWindowDrawList()->AddLine(ImGui::GetCursorScreenPos(),
                                            ImVec2(ImGui::GetCursorScreenPos().x + leftW, ImGui::GetCursorScreenPos().y), col(kLine));
        gap(0.5f);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + leftW);
        if (!m.lastError.empty()) {
            statusLine("Problem", T(m.lastError), kDanger);
            errorFixButtons(m, act, m.lastError);
        } else if (!m.pendingSay.empty()) {
            statusLine("About to say", m.pendingSay, kSignal);
        } else if (!m.heardText.empty()) {
            statusLine("You said", m.heardText, kText);
            if (c.engine != kVoiceChanger && !m.sentText.empty()) statusLine("They heard", m.sentText, kSignal);
            if (c.engine != kVoiceChanger && !m.sentText.empty() && !m.meaningText.empty())
                statusLine("Which means", m.meaningText, kMuted);
            else if (c.engine != kVoiceChanger && !m.sentText.empty() && !m.meaningProblem.empty())
                statusLine("Which means", std::string(T("Couldn't be checked: ")) + T(m.meaningProblem), kBusy);
        } else {
            ImGui::TextColored(kMuted, "%s", T(c.engine == kVoiceChanger ? "Changer mode sends your voice straight through, without text."
                                                                         : "What you say will show up here."));
        }
        ImGui::PopTextWrapPos();
        ImGui::PopItemWidth();
        ImGui::EndGroup();

        // Speed: from your last word to their ears.
        if (wide) {
            ImGui::SameLine(0, em() * 2.f);
            const ImVec2 top = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddLine(ImVec2(top.x - em(), top.y), ImVec2(top.x - em(), top.y + em() * 9.f), col(kLine));
            ImGui::BeginGroup();
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + speedW);
            ImGui::TextColored(kMuted, "%s", T("Last word to their ears"));
            if (m.totalMs > 0) {
                char b[32];
                std::snprintf(b, sizeof(b), "%.2f s", m.totalMs / 1000.0);
                ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 2.2f);
                ImGui::TextUnformatted(b);
                ImGui::PopFont();
                // Where the time went.
                const ImVec2 p = ImGui::GetCursorScreenPos();
                const float total = float(std::max(1, m.sttMs + m.translateMs + m.voiceMs)), bh = em() * 0.45f;
                float x = p.x;
                const ImVec4 parts[3] = {kBusy, kSignal, ImVec4(0.72f, 0.64f, 1.f, 1.f)};
                const int ms[3] = {m.sttMs, m.translateMs, m.voiceMs};
                for (int i = 0; i < 3; ++i) {
                    if (ms[i] <= 0) continue;
                    const float segW = std::max(3.f, speedW * float(ms[i]) / total - 2.f);
                    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(x, p.y), ImVec2(x + segW, p.y + bh), col(parts[i]), bh * 0.5f);
                    x += segW + 2.f;
                }
                ImGui::Dummy(ImVec2(speedW, bh + em() * 0.3f));
                const char* names[3] = {m.sttLive ? "Heard (live)" : "Heard", m.earlyUsed ? "Translated (early)" : "Translated", "Voice started"};
                char by[96];  // which service translated it
                if (!m.translateVia.empty()) std::snprintf(by, sizeof(by), TF("Translated by %s"), m.translateVia.c_str());
                ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.88f);
                for (int i = 0; i < 3; ++i) {
                    if (ms[i] <= 0) continue;
                    ImDrawList* ldl = ImGui::GetWindowDrawList();
                    const ImVec2 q = ImGui::GetCursorScreenPos();
                    const float rowH = ImGui::GetTextLineHeightWithSpacing();
                    char v[24];
                    std::snprintf(v, sizeof(v), "%.2f s", ms[i] / 1000.0);
                    const float vw = ImGui::CalcTextSize(v).x;
                    ldl->AddRectFilled(ImVec2(q.x, q.y + em() * 0.3f), ImVec2(q.x + em() * 0.6f, q.y + em() * 0.9f), col(parts[i]), em() * 0.15f);
                    ldl->PushClipRect(q, ImVec2(q.x + speedW - vw - em() * 0.4f, q.y + rowH), true);
                    ldl->AddText(ImVec2(q.x + em() * 1.0f, q.y), col(kMuted), i == 1 && !m.translateVia.empty() ? by : T(names[i]));
                    ldl->PopClipRect();
                    ldl->AddText(ImVec2(q.x + speedW - vw, q.y), col(kText), v);
                    ImGui::Dummy(ImVec2(speedW, rowH));
                }
                ImGui::PopFont();
            } else {
                note("Say something to see how quickly people hear it.");
            }
            gap(0.4f);
            if (!m.pendingSay.empty()) {
                if (button("Cancel##home", true, speedW)) act.cancelPending = true;
            } else if (m.busy || m.queued > 0) {
                if (button("Stop speaking##home", false, speedW)) act.stopSpeaking = true;
            }
            ImGui::PopTextWrapPos();
            ImGui::EndGroup();
        }
    }
    endCard();

    // ---- Quick toggles
    gap(0.8f);
    {
        const bool glow = jumpAnchor("Quick toggles");
        const float rowY = ImGui::GetCursorPosY();
        cardTitle("Quick toggles");
        if (glow) jumpGlow(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        const ImGuiStyle& st = ImGui::GetStyle();
        const float b1 = ImGui::CalcTextSize(T("All features")).x + st.FramePadding.x * 2 + em() * 1.2f,
                    b2 = ImGui::CalcTextSize(T("Edit tiles")).x + st.FramePadding.x * 2 + em() * 1.2f;
        const float afterY = ImGui::GetCursorPosY();
        ImGui::SameLine(0, 0);
        ImGui::SetCursorPos(ImVec2(ImGui::GetWindowContentRegionMax().x - b1 - b2 - em() * 0.6f, rowY));
        if (button("All features", false, b1)) c.page = kPageFeatures;
        ImGui::SameLine(0, em() * 0.6f);
        ImGui::SetCursorPosY(rowY);  // SameLine drops it to the title's text line, lower than the first
        if (button("Edit tiles", true, b2)) ImGui::OpenPopup("##edittiles");
        editTilesPopup(m);
        ImGui::SetCursorPosY(std::max(afterY, ImGui::GetCursorPosY()));
        ImGui::PushTextWrapPos(0.f);
        ImGui::TextColored(kMuted, "%s", T("Shortcuts for the extras you use most. Their full settings are a click away."));
        ImGui::PopTextWrapPos();
    }
    gap(0.4f);
    tileGrid(m, act);

    // ---- Around you, and something new to try
    gap(0.9f);
    {
        const float w = ImGui::GetContentRegionAvail().x, gapW = em() * 0.9f;
        const bool side = w > em() * 40.f;
        const float rightW = side ? std::max(em() * 16.f, w * 0.32f) : w;
        if (beginCard("around", side ? w - rightW - gapW : 0.f)) aroundYou(m);
        endCard();
        if (side) ImGui::SameLine(0, gapW);
        else gap(0.6f);
        if (beginCard("testit", rightW)) testCard(m, act);  // where the "New to you" suggestions were
        endCard();
    }
    gap(0.6f);
    ImGui::EndChild();
}

// ---------------------------------------------------------------- My voice

void sectionCard(const char* id, const char* title, void (*body)(UiModel&, UiActions&), UiModel& m, UiActions& act) {
    if (beginCard(id)) {
        const bool glow = jumpAnchor(title);
        cardTitle(title);
        if (glow) jumpGlow(ImGui::GetItemRectMin(), ImVec2(ImGui::GetItemRectMin().x + ImGui::GetContentRegionAvail().x, ImGui::GetItemRectMax().y));
        gap(0.25f);
        body(m, act);
    }
    endCard();
}

// What was just said, and the buttons to stop it.
void lastLineCard(UiModel& m, UiActions& act) {
    cardTitle("Last line", 1.15f);
    gap(0.2f);
    ImGui::PushTextWrapPos(0.f);
    if (!m.lastError.empty()) {
        ImGui::TextColored(kDanger, "%s", T(m.lastError));
        if (const ServiceStatus* bad = troubleInUse(m)) {
            char b[400];
            std::snprintf(b, sizeof(b), TF("%s's status page reports: %s"), bad->name.c_str(), bad->detail.c_str());
            ImGui::TextColored(healthColor(bad->health), "%s", b);
        }
        errorFixButtons(m, act, m.lastError);
    } else if (!m.pendingSay.empty()) {
        ImGui::TextColored(kMuted, "%s", T("About to say"));
        ImGui::TextColored(kSignal, "%s", m.pendingSay.c_str());
    } else if (!m.heardText.empty()) {
        ImGui::TextColored(kMuted, "%s", T("You said"));
        ImGui::TextUnformatted(m.heardText.c_str());
        if (m.cfg.engine != kVoiceChanger && !m.sentText.empty()) {
            gap(0.2f);
            ImGui::TextColored(kMuted, "%s", T("They heard"));
            ImGui::TextColored(kSignal, "%s", m.sentText.c_str());
            if (!m.meaningText.empty()) {
                gap(0.2f);
                ImGui::TextColored(kMuted, "%s", T("Which means"));
                ImGui::TextColored(kMuted, "%s", m.meaningText.c_str());
            } else if (!m.meaningProblem.empty()) {
                gap(0.2f);
                ImGui::TextColored(kMuted, "%s", T("Which means"));
                ImGui::TextColored(kBusy, "%s%s", T("Couldn't be checked: "), T(m.meaningProblem));
            }
        }
        if (m.cfg.engine != kVoiceChanger && m.cfg.emotion && !m.delivery.empty()) note(m.delivery);
    } else {
        ImGui::TextColored(kMuted, "%s", T(m.cfg.engine == kVoiceChanger ? "Changer mode sends your voice straight through, without text."
                                                                          : "What you say will show up here."));
    }
    ImGui::PopTextWrapPos();
    gap(0.2f);
    note(timingLine(m));
    gap(0.3f);
    if (!m.pendingSay.empty()) {
        if (button("Cancel##strip", true)) act.cancelPending = true;
    } else if (button("Stop speaking")) {
        act.stopSpeaking = true;
    }
    if (m.queued > 0) ImGui::TextColored(kMuted, TF("%d waiting"), m.queued);
}

void tryLineCard(UiModel& m, UiActions& act) {
    const Settings& c = m.cfg;
    cardTitle("Try a line", 1.15f);
    note("See how each style would say something, before anyone hears it.");
    gap(0.25f);
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##trytextvoice", T("Type something to say"), &m.tryText);
    ImGui::BeginDisabled(m.tryBusy || m.tryText.find_first_not_of(" ") == std::string::npos || !isAiService(c.translateService) ||
                         c.engine != kTranslate);
    if (button(m.tryBusy ? "Translating" : "Try it", true)) act.tryLine = m.tryText;
    ImGui::EndDisabled();
    if (c.engine != kTranslate) note("For Translate mode.");
    else if (!isAiService(c.translateService)) note("Needs Claude, Gemini or OpenAI as the translation service.");
    static const char* const kNames[] = {"Polite", "Casual", "Very casual", "My own"};
    for (int i = 0; i < 4; ++i) {
        if (m.tryResults[i].empty()) continue;
        ImGui::TextColored(kSignal, "%s", T(kNames[i]));
        ImGui::PushTextWrapPos(0.f);
        ImGui::TextUnformatted(m.tryResults[i].c_str());
        ImGui::PopTextWrapPos();
    }
}

void voicePage(UiModel& m, UiActions& act) {
    // Your settings in three tabs. Voice and language come first: they're what the page is named
    // for and what gets changed most. Then the microphone, then where the sound goes. On the right,
    // the last line and (with everything shown) a way to try one.
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float gapW = em() * 1.2f;
    const bool side = avail.x > em() * 46.f;
    const float rightW = side ? std::min(em() * 20.f, avail.x * 0.34f) : 0.f;
    ImGui::BeginChild("voicecol", ImVec2(side ? avail.x - rightW - gapW : 0.f, 0), 0, ImGuiWindowFlags_NoBackground);
    static const char* const kTabs[] = {"Voice and language", "Microphone", "Where it goes"};
    static int tab = 0;
    pageTabs("##voicetab", kPageVoice, kTabs, 3, tab, std::min(ImGui::GetContentRegionAvail().x, em() * 34.f));
    if (tab == 0) sectionCard("voice", kTabs[0], voicePanel, m, act);
    else if (tab == 1) sectionCard("mic", kTabs[1], inputPanel, m, act);
    else sectionCard("out", kTabs[2], outputPanel, m, act);
    if (!side) {
        gap(0.7f);
        if (beginCard("lastline")) lastLineCard(m, act);
        endCard();
    }
    gap(0.5f);
    ImGui::EndChild();
    if (!side) return;
    ImGui::SameLine(0, gapW);
    ImGui::BeginChild("voiceside", ImVec2(rightW, 0), 0, ImGuiWindowFlags_NoBackground);
    if (beginCard("lastline")) lastLineCard(m, act);
    endCard();
    gap(0.7f);
    if (!m.cfg.showAll) {  // Simple view: the last line is all the side shows
        ImGui::EndChild();
        return;
    }
    if (beginCard("trybox")) tryLineCard(m, act);
    endCard();
    gap(0.7f);
    if (beginCard("voiceextras")) {
        cardTitle("Extras for this page", 1.15f);
        gap(0.3f);
        extrasFor(m, {"Cancel before it's spoken", "Answer in their language", "Languages", "Clean up my swearing", "Best translations", "Words for DeepL", "My word list", "More hotkeys", "Profiles"}, false);
    }
    endCard();
    ImGui::EndChild();
}

// ---------------------------------------------------------------- the mini window
// Your own line, and under it what others are saying when Listen is on.

void miniView(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float w = ImGui::GetContentRegionAvail().x, rowH = ImGui::GetFrameHeight();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    float x = p.x;
    if (m.logoTexture != 0 && m.logoSize > 0) {
        const float side = rowH;
        dl->AddImageRounded(ImTextureRef(ImTextureID(m.logoTexture)), ImVec2(x, p.y), ImVec2(x + side, p.y + side), ImVec2(0, 0),
                            ImVec2(1, 1), IM_COL32_WHITE, side * 0.25f);
        x += side + em() * 0.6f;
    }
    const PageState st = voiceState(m);
    dl->AddCircleFilled(ImVec2(x + em() * 0.3f, p.y + rowH * 0.5f), em() * 0.26f, col(st.color), 14);
    x += em() * 0.85f;
    const char* stText = T(st.text);
    dl->AddText(ImVec2(x, p.y + (rowH - em()) * 0.5f), col(st.color), stText);
    x += ImGui::CalcTextSize(stText).x + em() * 0.8f;
    const float backW = rowH * 2 + em() * 0.2f;  // the pin, and the way back to the full window
    std::string pair;
    {   // your own two languages while you are translated, otherwise the two Listen works with
        const bool voice = c.engine == kTranslate;
        const Language* from = findLanguage(voice ? c.spokenLang : c.listen.fromLang);
        const Language* to = findLanguage(voice ? c.targetLang : c.listen.toLang);
        pair = std::string(from ? from->code : "auto") + " > " + (to ? to->code : "?");
        for (char& ch : pair) ch = char(std::toupper(static_cast<unsigned char>(ch)));
    }
    const float pairW = pair.empty() ? 0.f : ImGui::CalcTextSize(pair.c_str()).x + em() * 1.0f;
    const float barsW = std::max(0.f, p.x + w - backW - pairW - em() * 1.4f - x);
    if (barsW > em() * 3.f) levelBars(m, ImVec2(x, p.y + rowH * 0.2f), ImVec2(barsW, rowH * 0.6f), int(barsW / (em() * 0.5f)));
    if (!pair.empty()) {
        const ImVec2 a(p.x + w - backW - em() * 0.6f - pairW, p.y);
        dl->AddRectFilled(a, ImVec2(a.x + pairW, a.y + rowH), col(kField), rowH * 0.5f);
        dl->AddText(ImVec2(a.x + em() * 0.5f, a.y + (rowH - em()) * 0.5f), col(kText), pair.c_str());
    }
    {   // No title bar here: this row moves the window, and two small buttons do the rest.
        const float dragW = w - backW - (pair.empty() ? 0.f : pairW + em() * 0.6f) - em() * 0.3f;
        ImGui::SetCursorScreenPos(p);
        if (dragW > 1.f) {
            ImGui::InvisibleButton("##minidrag", ImVec2(dragW, rowH));
            if (ImGui::IsItemActivated()) act.miniDrag = true;
        }
        {   // the language pill opens the pickers, so the full window isn't needed to change them
            const ImVec2 a(p.x + w - backW - em() * 0.6f - pairW, p.y);
            ImGui::SetCursorScreenPos(a);
            if (ImGui::InvisibleButton("##minipair", ImVec2(pairW, rowH))) ImGui::OpenPopup("##minilang");
            if (ImGui::IsItemHovered()) {
                dl->AddRect(a, ImVec2(a.x + pairW, a.y + rowH), col(kSignal), rowH * 0.5f);
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("%s", T("Change languages"));
            }
            ImGui::SetNextWindowPos(ImVec2(p.x, p.y + rowH + em() * 0.3f));
            ImGui::SetNextWindowSize(ImVec2(w, 0.f));
            if (ImGui::BeginPopup("##minilang")) {
                if (c.engine != kVoiceChanger) {
                    ImGui::TextColored(kSignal, "%s", T("My voice"));
                    fieldLabel("I speak");
                    languageCombo("##minispoken", c.spokenLang, true);
                    if (c.engine == kTranslate) {
                        fieldLabel("Translate to");
                        languageCombo("##minitarget", c.targetLang, false, c.ttsModel);
                    }
                    gap(0.3f);
                }
                ImGui::TextColored(kSignal, "%s", T("Listen"));
                fieldLabel("They speak");
                languageCombo("##minilistenfrom", c.listen.fromLang, true);
                fieldLabel("Translate into");
                languageCombo("##minilistento", c.listen.toLang, false);
                ImGui::EndPopup();
            }
        }
        const auto iconButton = [&](const char* id, ImVec2 at, const char* tip) {
            ImGui::SetCursorScreenPos(at);
            const bool hit = ImGui::InvisibleButton(id, ImVec2(rowH, rowH));
            if (ImGui::IsItemHovered()) {
                dl->AddRectFilled(at, ImVec2(at.x + rowH, at.y + rowH), col(kFieldHover), rowH * 0.25f);
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("%s", tip);
            }
            return hit;
        };
        const float pen = std::max(1.f, em() * 0.09f);
        const ImVec2 pinAt(p.x + w - backW, p.y), fullAt(p.x + w - rowH, p.y);
        if (iconButton("##minipin", pinAt, T(c.fx.miniTop ? "Stays on top of other windows. Click to let it go behind." : "Keep on top of other windows")))
            c.fx.miniTop = !c.fx.miniTop;
        {   // a pin: its head is filled while the window stays on top
            const ImVec2 o(pinAt.x + rowH * 0.5f, pinAt.y + rowH * 0.4f);
            const ImU32 ink = col(c.fx.miniTop ? kSignal : kMuted);
            if (c.fx.miniTop) dl->AddCircleFilled(o, rowH * 0.16f, ink, 16);
            else dl->AddCircle(o, rowH * 0.16f, ink, 16, pen);
            dl->AddLine(ImVec2(o.x, o.y + rowH * 0.16f), ImVec2(o.x, o.y + rowH * 0.4f), ink, pen);
        }
        if (iconButton("##minifull", fullAt, T("Back to the full window"))) act.setMini = 0;
        {   // a window: an outline with its top bar
            const float s = rowH * 0.2f;
            const ImVec2 o(fullAt.x + rowH * 0.5f, fullAt.y + rowH * 0.5f);
            dl->AddRect(ImVec2(o.x - s, o.y - s), ImVec2(o.x + s, o.y + s), col(kText), em() * 0.1f, 0, pen);
            dl->AddLine(ImVec2(o.x - s, o.y - s * 0.4f), ImVec2(o.x + s, o.y - s * 0.4f), col(kText), pen);
        }
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + rowH + ImGui::GetStyle().ItemSpacing.y));
    }
    gap(0.25f);

    // What they just heard.
    const float bottomH = ImGui::GetFrameHeightWithSpacing() + em() * 0.2f;
    if (beginCard("miniline")) {
        ImGui::PushTextWrapPos(0.f);
        if (!m.lastError.empty()) {
            ImGui::TextColored(kDanger, "%s", T(m.lastError));
            if (const ErrorFix f = errorFix(m.lastError); f.label && button(f.label, true)) {
                act.setMini = 0;
                findJumpTo(m, f.jumpTo);
            }
        } else if (!m.pendingSay.empty()) {
            ImGui::TextColored(kMuted, "%s", T("About to say"));
            ImGui::TextColored(kSignal, "%s", m.pendingSay.c_str());
        } else if (!m.heardText.empty()) {
            if (c.engine != kVoiceChanger && !m.sentText.empty()) {
                ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 1.05f);
                ImGui::TextUnformatted(m.sentText.c_str());
                ImGui::PopFont();
            }
            ImGui::TextColored(kMuted, "%s", m.heardText.c_str());
        } else {
            ImGui::TextColored(kMuted, "%s", T("What you say will show up here."));
        }
        ImGui::PopTextWrapPos();
    }
    endCard();
    // What others are saying (Listen), under your own line: one small window for the whole
    // conversation. It takes the room between your line and the controls, newest first, and what
    // doesn't fit is simply not shown (make the window taller to see more).
    {
        const float floorY = ImGui::GetWindowPos().y + ImGui::GetWindowHeight() - ImGui::GetStyle().WindowPadding.y - bottomH;
        const float room = floorY - ImGui::GetCursorScreenPos().y - em() * 0.2f;
        if (room > ImGui::GetFrameHeight()) {
            ImGui::BeginChild("##minithem", ImVec2(0, room), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground);
            const ImVec2 hp = ImGui::GetCursorScreenPos();
            const float hw = ImGui::GetContentRegionAvail().x, lsh = std::floor(em() * 1.2f), lsw = lsh * 1.8f;
            ImDrawList* ldl = ImGui::GetWindowDrawList();
            ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.85f);
            ImGui::SetCursorScreenPos(ImVec2(hp.x, hp.y + (lsh - ImGui::GetFontSize()) * 0.5f));
            ImGui::TextColored(kMuted, "%s", T("Around you"));
            const PageState ls = listenState(m);
            ImGui::SameLine(0, em() * 0.6f);
            if (!c.listen.on) ImGui::TextColored(kMuted, "%s", T("Listen is off"));
            else if (ls.text[0]) ImGui::TextColored(ls.color, "%s", T(ls.text));
            // The Listen switch, at the right of this line, whatever Listen is doing.
            const char* lname = T("Listen");
            const float lnameW = ImGui::CalcTextSize(lname).x;
            ldl->AddText(ImVec2(hp.x + hw - lsw - em() * 0.5f - lnameW, hp.y + (lsh - ImGui::GetFontSize()) * 0.5f), col(c.listen.on ? kText : kMuted), lname);
            if (c.listen.on || m.sampleCaptions) {  // the size of the captions below: each click is the next of four
                const float aw = ImGui::CalcTextSize("Aa").x + em() * 0.8f;
                const ImVec2 ap(hp.x + hw - lsw - em() * 0.5f - lnameW - em() * 0.5f - aw, hp.y);
                ImGui::SetCursorScreenPos(ap);
                if (ImGui::InvisibleButton("##minitext", ImVec2(aw, lsh))) c.fx.miniText = (c.fx.miniText + 1) % 4;
                const bool ahot = ImGui::IsItemHovered();
                if (ahot) {
                    ldl->AddRectFilled(ap, ImVec2(ap.x + aw, ap.y + lsh), col(kFieldHover), lsh * 0.3f);
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                    ImGui::SetTooltip("%s", T("Caption text size"));
                }
                ldl->AddText(ImVec2(ap.x + em() * 0.4f, hp.y + (lsh - ImGui::GetFontSize()) * 0.5f), col(ahot ? kText : kMuted), "Aa");
            }
            ImGui::PopFont();
            const ImVec2 lsp(hp.x + hw - lsw, hp.y);
            ImGui::SetCursorScreenPos(ImVec2(lsp.x - em() * 0.5f - lnameW, lsp.y));
            if (ImGui::InvisibleButton("##minilisten", ImVec2(lsw + em() * 0.5f + lnameW, lsh))) c.listen.on = !c.listen.on;
            const bool lhot = ImGui::IsItemHovered();
            drawSwitch(lsp, lsh, c.listen.on, lhot, ImGui::GetID("##minilistenanim"));
            if (lhot) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("%s", T(c.listen.on ? "Turn Listen off" : "Turn Listen on"));
            }
            const float top = hp.y + lsh + em() * 0.35f, bottom = hp.y + room;
            if ((c.listen.on || m.sampleCaptions) && bottom - top > em() * 1.2f) {
                // The newest lines that fit, measured from the newest backwards, then drawn oldest first so the newest
                // sits at the bottom. The mouse wheel goes back through earlier ones; a new caption returns to now.
                static const float kSizes[] = {1.f, 1.18f, 1.4f, 0.88f};
                ImFont* const font = ImGui::GetFont();
                const float fs = ImGui::GetFontSize() * kSizes[c.fx.miniText % 4];
                const float barW = em() * 0.75f, wrapW = std::max(em() * 4.f, hw - barW), lineGap = fs * 0.45f;
                static int back = 0;       // how many of the newest lines are scrolled past
                static uint64_t newest = 0;
                uint64_t newestNow = 0;
                for (auto it = m.captions.rbegin(); it != m.captions.rend(); ++it)
                    if (!it->pending && !it->lines.empty()) { newestNow = it->id; break; }
                if (newestNow != newest) { newest = newestNow; back = 0; }
                if (ImGui::IsWindowHovered()) back = std::max(0, back + int(ImGui::GetIO().MouseWheel));
                std::vector<const CaptionLine*> fit;
                float used = 0.f;
                bool full = false;
                int skip = back, shown = 0;
                for (auto it = m.captions.rbegin(); it != m.captions.rend() && !full; ++it) {
                    if (it->pending || it->lines.empty()) continue;
                    for (auto ln = it->lines.rbegin(); ln != it->lines.rend(); ++ln) {
                        if (ln->text.empty()) continue;
                        const bool person = ln->voiceId >= 0 && c.fx.voiceIds;
                        if (person && std::find(m.mutedVoices.begin(), m.mutedVoices.end(), ln->voiceId) != m.mutedVoices.end()) continue;
                        ++shown;
                        if (skip > 0) { --skip; continue; }
                        const float h = font->CalcTextSizeA(fs, FLT_MAX, wrapW, ln->text.c_str()).y + lineGap;
                        if (!fit.empty() && used + h > bottom - top) { full = true; break; }
                        fit.push_back(&*ln);
                        used += h;
                    }
                }
                if (fit.empty() && back > 0) back = std::max(0, shown - 1);  // wheeled past the oldest one
                if (fit.empty()) {
                    ImGui::SetCursorScreenPos(ImVec2(hp.x, bottom - ImGui::GetTextLineHeight()));
                    ImGui::TextColored(kMuted, "%s", T("Captions show up here when someone speaks."));
                } else {
                    float yAt = std::max(top, bottom - used + lineGap);
                    ldl->PushClipRect(ImVec2(hp.x, top), ImVec2(hp.x + hw, bottom), true);
                    int before = -1;  // the voice of the line above
                    for (size_t i = fit.size(); i-- > 0;) {
                        const CaptionLine& line = *fit[i];
                        const bool person = line.voiceId >= 0 && c.fx.voiceIds;
                        const float h = font->CalcTextSizeA(fs, FLT_MAX, wrapW, line.text.c_str()).y;
                        // A bar in the voice's colour down the left of what it said. The same voice carrying on keeps one bar.
                        const bool carriesOn = person && line.voiceId == before;
                        ldl->AddRectFilled(ImVec2(hp.x, yAt - (carriesOn ? lineGap : 0.f)), ImVec2(hp.x + std::max(2.f, em() * 0.2f), yAt + h),
                                           col(person ? kPeople[line.voiceId % 12] : kLine));
                        ImVec4 ink = kText;
                        if (i != 0 || back > 0) ink.w = 0.8f;  // the newest stands out a little, the rest stay easy to read
                        ldl->AddText(font, fs, ImVec2(hp.x + barW, yAt), col(ink), line.text.c_str(), nullptr, wrapW);
                        yAt += h + lineGap;
                        before = person ? line.voiceId : -1;
                    }
                    ldl->PopClipRect();
                }
            }
            ImGui::EndChild();
        }
    }
    const float y = ImGui::GetWindowPos().y + ImGui::GetWindowHeight() - ImGui::GetStyle().WindowPadding.y - bottomH + em() * 0.2f;
    if (y > ImGui::GetCursorScreenPos().y) ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, y));
    // The mode, stop, and the switch.
    const float sh = std::floor(em() * 1.4f), sw = sh * 1.8f, stopW = em() * 6.5f;
    static const char* const kEngines[] = {"Changer", "Re-speak", "Translate"};
    const ImVec2 r = ImGui::GetCursorScreenPos();
    if ((c.runMode == kModeLocal && !kCloneLocally) || c.runMode == kModeFish) {  // neither has a voice changer
        int e = c.engine == kRespeak ? 0 : 1;
        if (segmented("##miniengine", kEngines + 1, 2, &e, std::max(em() * 10.f, w - stopW - sw - em() * 1.6f))) c.engine = e == 0 ? kRespeak : kTranslate;
    } else {
        segmented("##miniengine", kEngines, 3, &c.engine, std::max(em() * 10.f, w - stopW - sw - em() * 1.6f));
    }
    ImGui::SetCursorScreenPos(ImVec2(p.x + w - sw - em() * 0.8f - stopW, r.y));
    if (!m.pendingSay.empty()) {
        if (button("Cancel##mini", true, stopW)) act.cancelPending = true;
    } else if (button("Stop##mini", false, stopW)) {
        act.stopSpeaking = true;
    }
    const ImVec2 sp(p.x + w - sw, r.y + (rowH - sh) * 0.5f);
    ImGui::SetCursorScreenPos(sp);
    if (ImGui::InvisibleButton("##minimaster", ImVec2(sw, sh))) c.enabled = !c.enabled;
    drawSwitch(sp, sh, c.enabled, ImGui::IsItemHovered(), ImGui::GetID("##masteranim"));
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", T(c.enabled ? "Turn the voice changer off" : "Turn the voice changer on"));
    {   // There is no frame to pull on, so the corner sizes the window.
        const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
        const float grip = em() * 0.75f;
        const ImVec2 corner(wp.x + ws.x, wp.y + ws.y);
        ImGui::SetCursorScreenPos(ImVec2(corner.x - grip, corner.y - grip));
        ImGui::InvisibleButton("##minisize", ImVec2(grip, grip));
        if (ImGui::IsItemActive()) {
            act.miniGrowX = ImGui::GetIO().MouseDelta.x;
            act.miniGrowY = ImGui::GetIO().MouseDelta.y;
        }
        const bool on = ImGui::IsItemActive() || ImGui::IsItemHovered();
        if (on) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNWSE);
        for (int k = 1; k <= 2; ++k)
            dl->AddLine(ImVec2(corner.x - grip * 0.42f * k - 2.f, corner.y - 3.f), ImVec2(corner.x - 3.f, corner.y - grip * 0.42f * k - 2.f),
                        col(on ? kText : kMuted), 1.f);
    }
}

// ---------------------------------------------------------------- Usage

// "1,234" for counts.
std::string usageCount(long long n) {
    std::string s = std::to_string(n < 0 ? -n : n), out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i > 0 && (s.size() - i) % 3 == 0) out += ',';
        out += s[i];
    }
    return n < 0 ? "-" + out : out;
}
// "12.4k" for big counts.
std::string usageShort(double n) {
    char b[32];
    if (n >= 1e6) std::snprintf(b, sizeof(b), "%.1fM", n / 1e6);
    else if (n >= 10000) std::snprintf(b, sizeof(b), "%.0fk", n / 1e3);
    else if (n >= 1000) std::snprintf(b, sizeof(b), "%.1fk", n / 1e3);
    else std::snprintf(b, sizeof(b), "%.0f", n);
    return b;
}
std::string usageMoney(double d) {
    char b[32];
    if (d <= 0) return "$0";
    if (d < 0.001) std::snprintf(b, sizeof(b), "$%.5f", d);
    else if (d < 1) std::snprintf(b, sizeof(b), "$%.3f", d);
    else std::snprintf(b, sizeof(b), "$%.2f", d);
    return b;
}
std::string usageMinutes(long long ms) {
    char b[32];
    if (ms < 60000) std::snprintf(b, sizeof(b), TF("%.0f s"), double(ms) / 1000.0);
    else std::snprintf(b, sizeof(b), TF("%.0f min"), double(ms) / 60000.0);
    return b;
}

// A few large numbers side by side, each with a small line under it.
void usageBigNumbers(const std::vector<std::pair<std::string, const char*>>& items) {
    const float w = ImGui::GetContentRegionAvail().x / float(std::max<size_t>(1, items.size()));
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    for (size_t i = 0; i < items.size(); ++i) {
        const float x = p.x + w * float(i);
        ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 1.55f);
        dl->AddText(ImVec2(x, p.y), col(kText), items[i].first.c_str());
        const float big = ImGui::GetFontSize();
        ImGui::PopFont();
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.85f);
        dl->PushClipRect(ImVec2(x, p.y), ImVec2(x + w - em() * 0.4f, p.y + big + em() * 2.f), true);
        dl->AddText(ImVec2(x, p.y + big * 1.08f), col(kMuted), T(items[i].second));
        dl->PopClipRect();
        ImGui::PopFont();
    }
    ImGui::Dummy(ImVec2(0, ImGui::GetStyle().FontSizeBase * 1.55f + em() * 1.25f));
}

// A bar made of coloured parts (fractions of the whole width).
void usageBar(const std::vector<std::pair<float, ImVec4>>& parts, float h = 0.f) {
    const float w = ImGui::GetContentRegionAvail().x;
    h = h > 0 ? h : std::floor(em() * 0.5f);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), col(kField), h * 0.5f);
    float x = p.x;
    for (const auto& part : parts) {
        const float pw = w * std::max(0.f, std::min(1.f, part.first));
        if (pw <= 0) continue;
        dl->AddRectFilled(ImVec2(x, p.y), ImVec2(std::min(p.x + w, x + pw), p.y + h), col(part.second), h * 0.5f);
        x += pw;
    }
    ImGui::Dummy(ImVec2(w, h));
}

// A small coloured square and a label, on one line.
void usageKey(const ImVec4& c, const char* label) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float s = std::floor(em() * 0.6f);
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y + (ImGui::GetTextLineHeight() - s) * 0.5f),
                                              ImVec2(p.x + s, p.y + (ImGui::GetTextLineHeight() + s) * 0.5f), col(c), s * 0.25f);
    ImGui::SetCursorScreenPos(ImVec2(p.x + s + em() * 0.4f, p.y));
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.88f);
    ImGui::TextColored(kText, "%s", T(label));
    ImGui::PopFont();
}

const char* const kUseFeatureNames[] = {"My voice and Text", "Listen: finished captions", "Listen: while they talk",
                                        "What my translated line means", "Hear them in my ear", "Changer and Re-speak",
                                        "Other (Try a line, screen, learning)"};
const ImVec4 kUseFeatureColors[] = {rgb(0x8FB2F2), rgb(0xE59AD0), rgb(0xE8B05E), rgb(0x7FD6A4), rgb(0xB9A3FF), rgb(0xFF9E8A), rgb(0x6B7385)};

// What a service does in this setup, in a few words.
std::string usageRole(const Settings& c, int svc) {
    const int mine = c.translateService, theirs = c.captionService();
    if (mine == svc && theirs == svc) return T("Translates My voice, Text and Listen");
    if (mine == svc) return T("Translates My voice and Text");
    if (theirs == svc) return T("Translates Listen");
    return std::string();
}

// The days as a line with the area under it filled; several parts are stacked on each other.
// Returns the day under the pointer (-1: none), so the caller can say more about it.
int usageLine(int days, int parts, const std::function<double(int, int)>& at, const ImVec4* colors,
              const std::function<std::string(int)>& dayName, const std::function<std::string(double)>& say, float chartH) {
    days = std::max(1, days);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x, slot = w / float(days), labelH = ImGui::GetTextLineHeight();
    const float floorY = p.y + labelH + chartH;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    std::vector<double> total(size_t(days), 0.0), low(size_t(days), 0.0);
    double most = 0;
    for (int i = 0; i < days; ++i) {
        for (int k = 0; k < parts; ++k) total[size_t(i)] += std::max(0.0, at(i, k));
        most = std::max(most, total[size_t(i)]);
    }
    for (int line = 0; line <= 2; ++line) {  // the floor of the chart, and two faint lines at half and full height
        const float ly = floorY - chartH * 0.5f * float(line);
        dl->AddLine(ImVec2(p.x, ly), ImVec2(p.x + w, ly), col(ImVec4(kLine.x, kLine.y, kLine.z, line == 0 ? 1.f : 0.45f)));
    }
    const auto xOf = [&](int i) { return p.x + slot * (float(i) + 0.5f); };
    const auto yOf = [&](double v) { return most > 0 ? floorY - float(v / most) * chartH : floorY; };
    const ImDrawListFlags was = dl->Flags;
    dl->Flags &= ~ImDrawListFlags_AntiAliasedFill;  // (soft edges would show as seams between one day's piece and the next)
    for (int k = 0; k < parts; ++k) {
        for (int i = 0; i + 1 < days; ++i) {
            const double a0 = low[size_t(i)], a1 = a0 + std::max(0.0, at(i, k));
            const double b0 = low[size_t(i) + 1], b1 = b0 + std::max(0.0, at(i + 1, k));
            if (a1 <= a0 && b1 <= b0) continue;
            dl->AddQuadFilled(ImVec2(xOf(i), yOf(a0)), ImVec2(xOf(i), yOf(a1)), ImVec2(xOf(i + 1), yOf(b1)), ImVec2(xOf(i + 1), yOf(b0)),
                              col(ImVec4(colors[k].x, colors[k].y, colors[k].z, 0.30f)));
        }
        for (int i = 0; i < days; ++i) low[size_t(i)] += std::max(0.0, at(i, k));
    }
    dl->Flags = was;
    std::fill(low.begin(), low.end(), 0.0);
    for (int k = 0; k < parts; ++k) {
        for (int i = 0; i + 1 < days; ++i) {
            const double a = std::max(0.0, at(i, k)), b = std::max(0.0, at(i + 1, k));
            if ((a > 0 || b > 0 || parts == 1) && days > 1)
                dl->AddLine(ImVec2(xOf(i), yOf(low[size_t(i)] + a)), ImVec2(xOf(i + 1), yOf(low[size_t(i) + 1] + b)), col(colors[k]), em() * 0.14f);
        }
        for (int i = 0; i < days; ++i) low[size_t(i)] += std::max(0.0, at(i, k));
    }
    const ImVec4 dot = parts == 1 ? colors[0] : kText;
    const bool inWindow = ImGui::IsWindowHovered(), few = days <= 10;
    int hot = -1;
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.78f);
    if (!few && most > 0) dl->AddText(ImVec2(p.x, floorY - chartH - ImGui::GetTextLineHeight() - em() * 0.1f), col(kMuted), say(most).c_str());
    for (int i = 0; i < days; ++i) {
        const float x = xOf(i), y = yOf(total[size_t(i)]);
        const ImVec2 s0(p.x + slot * float(i), p.y), s1(p.x + slot * float(i + 1), floorY + em() * 1.5f);
        const bool hotDay = inWindow && ImGui::IsMouseHoveringRect(s0, s1);
        if (hotDay) {
            hot = i;
            dl->AddLine(ImVec2(x, floorY - chartH), ImVec2(x, floorY), col(ImVec4(kText.x, kText.y, kText.z, 0.35f)));
        }
        if (few || hotDay) {
            dl->AddCircleFilled(ImVec2(x, y), em() * (hotDay ? 0.32f : 0.22f), col(dot), 16);
            dl->AddCircleFilled(ImVec2(x, y), em() * (hotDay ? 0.15f : 0.09f), col(kPanel), 12);
        }
        if (few && total[size_t(i)] > 0) {
            const std::string v = say(total[size_t(i)]);
            const ImVec2 vs = ImGui::CalcTextSize(v.c_str());
            dl->AddText(ImVec2(std::max(p.x, std::min(p.x + w - vs.x, x - vs.x * 0.5f)), y - vs.y - em() * 0.4f), col(kText), v.c_str());
        }
        if (few || (days - 1 - i) % 5 == 0) {
            const std::string day = dayName(i);
            const ImVec2 ds = ImGui::CalcTextSize(day.c_str());
            dl->AddText(ImVec2(std::max(p.x, std::min(p.x + w - ds.x, x - ds.x * 0.5f)), floorY + em() * 0.3f), col(i + 1 == days ? kSignal : kMuted), day.c_str());
        }
    }
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(w, labelH + chartH + em() * 1.6f));
    return hot;
}

void usagePage(UiModel& m, UiActions& act) {
    Settings& c = m.cfg;
    // This session, today, 7 days, 30 days; and the service shown. (For tests: CIMA_TEST_USAGE="service,range".)
    static int range = 0;
    static int service = kUseEleven;
    static const bool picked = [] {
        if (const char* v = std::getenv("CIMA_TEST_USAGE")) std::sscanf(v, "%d,%d", &service, &range);
        service = std::max(0, std::min(kUseServices - 1, service));
        range = std::max(0, std::min(3, range));
        return true;
    }();
    (void)picked;
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const ImVec2 origin = ImGui::GetCursorScreenPos();

    static const char* const kRanges[] = {"This session", "Today", "7 days", "30 days"};
    segmented("##userange", kRanges, 4, &range, std::min(avail.x, em() * 26.f));
    const UseTotals t = range == 0 ? useSession() : useDays(range == 1 ? 1 : range == 2 ? 7 : 30);
    gap(0.4f);

    // The services, side by side: each with what it came to in this range.
    struct Svc { int use; const char* name; int translate; ImVec4 color; const char* key; };
    static const Svc kSvcs[] = {{kUseEleven, "ElevenLabs", -1, rgb(0xE8B05E), "eleven"}, {kUseFish, "Fish Audio", -1, rgb(0x6FC3DF), "fish"},
                                {kUseClaude, "Claude", kClaude, rgb(0xE59A6B), "claude"}, {kUseGemini, "Gemini", kGemini, rgb(0x8FB2F2), "gemini"},
                                {kUseOpenAI, "OpenAI", kOpenAI, rgb(0x7FD6A4), "openai"}, {kUseDeepL, "DeepL", kDeepL, rgb(0xB9A3FF), "deepl"},
                                {kUseMicrosoft, "Microsoft Azure", kMicrosoft, rgb(0x6B9BE8), "microsoft"}, {kUseOtherAi, "Other AI", kOtherAi, rgb(0xE59AD0), "other_ai"},
                                {kUseLocal, "This PC", kLocal, rgb(0x9AA3B5), "local"}};
    {
        const auto setUp = [&](int use) {
            switch (use) {
            case kUseEleven: return !c.apiKey.empty();
            case kUseFish: return !c.fishKey.empty();
            case kUseClaude: return !c.claudeKey.empty();
            case kUseGemini: return !c.geminiKey.empty();
            case kUseOpenAI: return !c.openaiKey.empty();
            case kUseDeepL: return !c.deeplKey.empty();
            case kUseMicrosoft: return !c.msKey.empty();
            case kUseOtherAi: return !c.otherKey().empty();
            default: return c.runMode == kModeLocal || c.translateService == kLocal || c.captionService() == kLocal;
            }
        };
        // The services you ticked; without a choice, the ones you have set up or used in this range (the others would be a row of zeros).
        const auto watched = [&](const Svc& s) { return std::find(c.usageWatch.begin(), c.usageWatch.end(), s.key) != c.usageWatch.end(); };
        std::vector<const Svc*> shown;
        for (const Svc& s : kSvcs)
            if (c.usageWatch.empty() ? setUp(s.use) || !t.service(s.use).empty() : watched(s)) shown.push_back(&s);
        if (shown.empty()) shown.push_back(&kSvcs[0]);
        {
            const ImVec2 back = ImGui::GetCursorScreenPos();
            const float bw = ImGui::CalcTextSize(T("Choose services")).x + ImGui::GetStyle().FramePadding.x * 2 + em() * 1.2f;
            ImGui::SetCursorScreenPos(ImVec2(origin.x + avail.x - bw, origin.y));
            static bool testOpen = std::getenv("CIMA_TEST_USAGE_PICK") != nullptr;  // (for tests: a picture of the list)
            const bool pick = button("Choose services", false, bw);
            if (pick || (testOpen && ImGui::GetFrameCount() > 20)) {
                testOpen = false;
                ImGui::OpenPopup("##usewatch");
            }
            ImGui::SetNextWindowSize(ImVec2(em() * 19.f, 0));
            if (ImGui::BeginPopup("##usewatch")) {
                ImGui::PushTextWrapPos(0.f);
                heading("Services on this page", 1.05f);
                note("Tick the ones you want to see here. Every service keeps counting either way.");
                ImGui::PopTextWrapPos();
                gap(0.3f);
                std::vector<std::string> keys;
                for (const Svc* s : shown) keys.push_back(s->key);
                bool changed = false;
                for (const Svc& s : kSvcs) {
                    bool on = std::find(keys.begin(), keys.end(), s.key) != keys.end();
                    ImGui::BeginDisabled(on && keys.size() <= 1);
                    ImGui::PushStyleColor(ImGuiCol_CheckMark, s.color);
                    if (ImGui::Checkbox((std::string(T(s.name)) + "###" + s.key).c_str(), &on)) {
                        changed = true;
                        if (on) keys.push_back(s.key);
                        else keys.erase(std::find(keys.begin(), keys.end(), s.key));
                    }
                    ImGui::PopStyleColor();
                    ImGui::EndDisabled();
                }
                if (changed) c.usageWatch = keys;
                gap(0.3f);
                ImGui::BeginDisabled(c.usageWatch.empty());
                if (button("Back to the usual ones")) c.usageWatch.clear();
                ImGui::EndDisabled();
                ImGui::EndPopup();
            }
            ImGui::SetCursorScreenPos(back);
        }
        bool have = false;
        for (const Svc* s : shown) have = have || s->use == service;
        if (!have) service = shown[0]->use;
        // Side by side, and onto a second row when there are too many for one.
        const int n = int(shown.size());
        const float gapW = em() * 0.6f, room = ImGui::GetContentRegionAvail().x;
        const int perRow = std::max(1, std::min(n, int((room + gapW) / (em() * 9.5f + gapW))));
        const float w = std::min(em() * 13.f, (room - gapW * float(perRow - 1)) / float(perRow));
        const float h = em() * 4.1f;
        const int rows = (n + perRow - 1) / perRow;
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        for (int i = 0; i < n; ++i) {
            const Svc& s = *shown[i];
            const UseAmount a = t.service(s.use);
            std::string value;
            if (s.use == kUseEleven) {
                const long long ms = a.audioMs;
                value = range == 0 && m.sessionCredits >= 0 ? usageCount(m.sessionCredits) + " " + T("credits")
                        : ms > 0                            ? usageMinutes(ms)
                                                            : usageShort(double(a.letters)) + " " + T("letters");
            } else if (s.use == kUseDeepL || s.use == kUseMicrosoft) {
                value = usageShort(double(a.letters)) + " " + T("letters");
            } else if (s.use == kUseLocal || s.use == kUseOtherAi) {
                value = usageCount(a.requests) + " " + T("lines");
            } else {
                value = usageMoney(a.dollars);
            }
            const ImVec2 a0(p.x + (w + gapW) * float(i % perRow), p.y + (h + gapW) * float(i / perRow));
            ImGui::SetCursorScreenPos(a0);
            ImGui::PushID(s.use);
            if (ImGui::InvisibleButton("##svc", ImVec2(w, h))) service = s.use;
            const bool hot = ImGui::IsItemHovered();
            ImGui::PopID();
            const bool on = service == s.use, used = !a.empty();
            // Each service has its colour. The one being shown is tinted and outlined; one with nothing in this range is quieter.
            dl->AddRectFilled(a0, ImVec2(a0.x + w, a0.y + h), col(on ? mix(kPanel, kSignal, 0.16f) : hot ? mix(kPanel, kField, 0.7f) : kPanel), em() * 0.7f);
            if (on) dl->AddRect(a0, ImVec2(a0.x + w, a0.y + h), col(kSignal), em() * 0.7f, 0, 1.6f);
            if (hot && !on) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            const float pad = em() * 0.9f;
            static const int kUseLogo[kUseServices] = {kLogoEleven, kLogoClaude, kLogoGemini, kLogoOpenAI, kLogoDeepL, kLogoMicrosoft, -1, kLogoFish, -1};
            if (!providerLogo(dl, kUseLogo[s.use], ImVec2(a0.x + pad + em() * 0.25f, a0.y + em() * 1.08f), em() * 1.05f))
                dl->AddCircleFilled(ImVec2(a0.x + pad + em() * 0.25f, a0.y + em() * 1.08f), em() * 0.25f, col(used || on ? s.color : kLine), 16);
            dl->PushClipRect(a0, ImVec2(a0.x + w - em() * 0.4f, a0.y + h), true);
            ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.88f);
            dl->AddText(ImVec2(a0.x + pad + em() * 1.1f, a0.y + em() * 0.6f), col(on ? kText : kMuted), T(s.name));
            ImGui::PopFont();
            ImGui::PushFont(gSemibold, ImGui::GetStyle().FontSizeBase * 1.25f);
            dl->AddText(ImVec2(a0.x + pad, a0.y + em() * 1.95f), col(on || used ? kText : kMuted), value.c_str());
            ImGui::PopFont();
            dl->PopClipRect();
        }
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h * float(rows) + gapW * float(rows - 1)));
        gap(0.7f);
    }

    const ImVec2 top = ImGui::GetCursorScreenPos();
    const float gapW = em() * 1.0f;
    const float bodyH = origin.y + avail.y - top.y;
    const float leftW = std::floor((avail.x - gapW) * 0.56f), rightW = avail.x - leftW - gapW;
    const UseAmount all = t.service(service);
    const char* name = "ElevenLabs";
    for (const Svc& s : kSvcs)
        if (s.use == service) name = s.name;

    // ---- the left column, top: the totals
    beginPanel("usetotals", ImVec2(leftW, 0), name, true);
    if (service == kUseEleven) {
        const Quota& q = m.elevenQuota;
        const long long left = q.known ? std::max(0LL, q.limit - q.used) : -1;
        int days = -1;
        if (q.known && q.resetsAt > 0) days = std::max(0, int((q.resetsAt - (int64_t)std::time(nullptr) + 86399) / 86400));
        usageBigNumbers({{m.sessionCredits >= 0 ? usageCount(m.sessionCredits) : std::string("-"), "credits this session"},
                         {left >= 0 ? usageCount(left) : std::string("-"), "credits left"},
                         {days >= 0 ? std::to_string(days) : std::string("-"), "days until they renew"}});
        if (q.known && q.limit > 0) usageBar({{float(q.used) / float(q.limit), kSignal}});
        if (!q.problem.empty()) note(T(q.problem), kBusy);
        else if (!q.known) note(c.apiKey.empty() ? "Add your ElevenLabs key in Settings > Accounts." : "Reading your account...");
        else {
            char b[200];
            std::snprintf(b, sizeof(b), TF("%s of %s credits used this month."), usageCount(q.used).c_str(), usageCount(q.limit).c_str());
            note(b);
        }
    } else if (service == kUseClaude || service == kUseGemini || service == kUseOpenAI) {
        const long long in = all.tokensIn + all.cacheRead + all.cacheWritten;
        usageBigNumbers({{usageMoney(all.dollars), "about, at list price"},
                         {usageCount(all.requests), "requests"},
                         {usageShort(double(in)), "tokens in"},
                         {usageShort(double(all.tokensOut)), "tokens out"}});
        const float reused = in > 0 ? float(all.cacheRead) / float(in) : 0.f, fresh = in > 0 ? float(all.cacheWritten) / float(in) : 0.f;
        char b[160];
        std::snprintf(b, sizeof(b), TF("Reused from its cache: %.0f%%"), reused * 100.f);
        ImGui::TextColored(kLabel, "%s", b);
        usageBar({{reused, kVoices[2]}, {fresh, kBusy}});
        gap(0.2f);
        usageKey(kVoices[2], service == kUseClaude ? "Reused: a tenth of the price" : "Reused: cheaper");
        if (service == kUseClaude) {
            ImGui::SameLine(0, em() * 1.2f);
            usageKey(kBusy, "Newly kept: a quarter more");
        }
        const std::string role = usageRole(c, service == kUseClaude ? kClaude : service == kUseGemini ? kGemini : kOpenAI);
        note(!role.empty() ? role
             : (service == kUseClaude ? c.claudeKey : service == kUseGemini ? c.geminiKey : c.openaiKey).empty()
                 ? std::string(T("No key added (Settings > Accounts)."))
                 : std::string(T("Used only as a backup: for lines the chosen AI says no to or fails on.")));
    } else if (service == kUseDeepL) {
        const Quota& q = m.deeplQuota;
        usageBigNumbers({{usageCount(all.letters), range == 0 ? "letters this session" : range == 1 ? "letters today" : range == 2 ? "letters in 7 days" : "letters in 30 days"},
                         {q.known ? usageCount(q.used) : std::string("-"), "used this month"},
                         {q.known ? usageCount(q.limit) : std::string("-"), "a month on your plan"}});
        if (q.known && q.limit > 0) usageBar({{float(q.used) / float(q.limit), kSignal}});
        note(c.deeplKey.empty() ? std::string(T("No key added (Settings > Accounts)."))
             : usageRole(c, kDeepL).empty() ? std::string(T("The backup when the AI is slow or busy."))
                                            : usageRole(c, kDeepL));
    } else if (service == kUseMicrosoft) {
        const UseAmount month = useDays(30).service(kUseMicrosoft);
        usageBigNumbers({{usageCount(all.letters), range == 0 ? "letters this session" : range == 1 ? "letters today" : range == 2 ? "letters in 7 days" : "letters in 30 days"},
                         {usageCount(month.letters), "last 30 days"},
                         {"2,000,000", "a month free (F0)"}});
        usageBar({{float(month.letters) / 2000000.f, kSignal}});
        note(c.msKey.empty() ? "No key added (Settings > Accounts)."
                             : "Microsoft doesn't tell apps how much a key has used: this is counted by CIMA Box on this PC. Your Azure portal shows the exact figure.");
    } else if (service == kUseFish) {
        // Counted here as it's used, at Fish Audio's list prices: speaking by the bytes of text, hearing by the hour.
        usageBigNumbers({{usageMoney(all.dollars), "about, at list price"},
                         {all.audioMs > 0 ? usageMinutes(all.audioMs) : std::string("-"), "of sound written down"},
                         {usageShort(double(all.letters)), "letters spoken"}});
        if (!m.fishProblem.empty()) note(T(m.fishProblem), kBusy);
        else if (c.fishKey.empty()) note("Add your Fish Audio key in Settings > Accounts.");
        else if (m.fishCredit.empty()) note(c.runMode == kModeFish ? "Reading your account..." : "What's left on the account is read while Fish Audio is the mode in use.");
        else {
            char b[160];
            std::snprintf(b, sizeof(b), TF("$%s left on your Fish Audio account."), m.fishCredit.c_str());
            note(b, kText);
        }
    } else {  // a model on this PC
        char ms[32] = "-";
        if (all.requests > 0) std::snprintf(ms, sizeof(ms), TF("%.2f s"), double(all.workMs) / double(all.requests) / 1000.0);
        if (service == kUseOtherAi) usageBigNumbers({{usageCount(all.requests), "lines translated"}, {ms, "usual time per line"}});
        else usageBigNumbers({{usageCount(all.requests), "lines translated"}, {ms, "usual time per line"}, {"$0", "free, nothing sent"}});
        if (!m.local.running.empty()) {
            char b[300];
            std::snprintf(b, sizeof(b), TF("Running: %s%s%s."), m.local.running.c_str(), m.local.device.empty() ? "" : ", ",
                          m.local.device.c_str());
            note(b);
        } else {
            note("Not loaded right now.");
        }
    }
    gap(0.3f);
    ImGui::EndChild();
    const float topH = ImGui::GetItemRectSize().y;

    // ---- the left column, bottom: what it went on
    ImGui::SetCursorScreenPos(ImVec2(top.x, top.y + topH + gapW));
    beginPanel("usefeatures", ImVec2(leftW, std::max(em() * 8.f, bodyH - topH - gapW)), "What it went on");
    {
        const bool ai = service == kUseClaude || service == kUseGemini || service == kUseOpenAI;
        const bool eleven = service == kUseEleven;
        const bool letters = service == kUseDeepL || service == kUseMicrosoft;
        // A row per feature: what it is, how much, and under it a bar for its share of the whole
        // (of the cost for an AI, of the letters for DeepL and Microsoft, of the requests otherwise).
        const auto weightOf = [&](const UseAmount& a) { return ai ? a.dollars : letters ? double(a.letters) : double(a.requests); };
        const auto amountOf = [&](const UseAmount& a) {
            std::string amount;
            if (eleven || service == kUseFish) {
                if (a.audioMs > 0) amount = usageMinutes(a.audioMs);
                if (a.letters > 0) amount += (amount.empty() ? "" : ", ") + usageShort(double(a.letters)) + " " + T("letters");
            } else if (ai) {
                amount = usageShort(double(a.tokensIn + a.cacheRead + a.cacheWritten));
            } else if (service == kUseLocal || service == kUseOtherAi) {
                char b[32];
                std::snprintf(b, sizeof(b), TF("%.2f s"), a.requests > 0 ? double(a.workMs) / double(a.requests) / 1000.0 : 0.0);
                amount = b;
            } else {
                amount = usageCount(a.letters);
            }
            return amount;
        };
        double whole = 0;
        int rows = 0;
        for (int f = 0; f < kUseFeatures; ++f)
            if (!t.by[service][f].empty()) {
                whole += weightOf(t.by[service][f]);
                ++rows;
            }
        if (rows == 0) {
            note(range == 0 ? "Nothing yet in this session." : "Nothing in these days.");
        } else {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const float w = ImGui::GetContentRegionAvail().x;
            const float c1 = w * (ai ? 0.56f : 0.6f), c2 = ai ? w * 0.78f : w;  // where the numbers end: requests, the amount (and the cost at the right edge)
            const auto put = [&](float x, float y, const std::string& s, const ImVec4& color, float scale, bool fromRight) {
                ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * scale);
                dl->AddText(ImVec2(fromRight ? x - ImGui::CalcTextSize(s.c_str()).x : x, y), col(color), s.c_str());
                ImGui::PopFont();
            };
            ImVec2 p = ImGui::GetCursorScreenPos();
            put(p.x, p.y, T("Feature"), kMuted, 0.85f, false);
            put(p.x + c1, p.y, T("Requests"), kMuted, 0.85f, true);
            put(p.x + c2, p.y, eleven || service == kUseFish ? T("Amount") : ai ? T("Tokens in") : service == kUseLocal || service == kUseOtherAi ? T("Usual time") : T("Letters"), kMuted, 0.85f, true);
            if (ai) put(p.x + w, p.y, T("Cost"), kMuted, 0.85f, true);
            p.y += em() * 1.55f;
            const float rowH = em() * 2.9f, barH = std::max(4.f, std::floor(em() * 0.36f)), keyS = std::floor(em() * 0.6f);
            const bool inWindow = ImGui::IsWindowHovered();
            for (int f = 0; f < kUseFeatures; ++f) {
                const UseAmount& a = t.by[service][f];
                if (a.empty()) continue;
                const float share = whole > 0 ? float(weightOf(a) / whole) : 0.f;
                const ImVec2 r0(p.x - em() * 0.4f, p.y - em() * 0.3f), r1(p.x + w + em() * 0.4f, p.y + rowH - em() * 0.45f);
                if (inWindow && ImGui::IsMouseHoveringRect(r0, r1)) {
                    dl->AddRectFilled(r0, r1, col(ImVec4(kField.x, kField.y, kField.z, 0.6f)), em() * 0.4f);
                    ImGui::SetTooltip(TF(ai ? "%.0f%% of the cost" : letters ? "%.0f%% of the letters" : "%.0f%% of the requests"), double(share) * 100.0);
                }
                dl->AddRectFilled(ImVec2(p.x, p.y + (em() - keyS) * 0.5f), ImVec2(p.x + keyS, p.y + (em() + keyS) * 0.5f), col(kUseFeatureColors[f]), keyS * 0.25f);
                dl->PushClipRect(p, ImVec2(p.x + c1 - em() * 4.5f, p.y + rowH), true);
                put(p.x + keyS + em() * 0.5f, p.y, T(kUseFeatureNames[f]), kText, 0.92f, false);
                dl->PopClipRect();
                put(p.x + c1, p.y, usageCount(a.requests), kText, 0.92f, true);
                put(p.x + c2, p.y, amountOf(a), kText, 0.92f, true);
                if (ai) put(p.x + w, p.y, usageMoney(a.dollars), kText, 0.92f, true);
                const float by = p.y + em() * 1.6f;
                dl->AddRectFilled(ImVec2(p.x, by), ImVec2(p.x + w, by + barH), col(kField), barH * 0.5f);
                if (share > 0.f) dl->AddRectFilled(ImVec2(p.x, by), ImVec2(p.x + std::max(barH, w * std::min(1.f, share)), by + barH), col(kUseFeatureColors[f]), barH * 0.5f);
                p.y += rowH;
            }
            ImGui::Dummy(ImVec2(w, p.y - ImGui::GetCursorScreenPos().y));
        }
        gap(0.4f);
        if (eleven)
            note("Minutes of sound written down or changed, and letters spoken. ElevenLabs charges by these; it says credits per day, "
                 "not per feature (the chart on the right).");
        else if (ai)
            note("Counted from each answer's token count, at list price. Your bill on the service's own site is the exact figure.");
        else if (service == kUseFish)
            note("Minutes of sound written down, and letters spoken. Fish Audio charges speaking by the bytes of text: a Korean, Japanese or "
                 "Chinese letter is three bytes, so it costs three times an English one.");
        if (eleven && c.fx.liveCaptions && c.listen.tellApart && !t.by[kUseEleven][kUseLive].empty())
            note("\"Captions while they talk\" with \"Tell speakers apart\" sends what others say twice: live, and once more to tell who said what.",
                 kBusy);
        if (ai && !t.by[service][kUseLive].empty() && t.by[service][kUseLive].dollars > t.by[service][kUseCaptions].dollars)
            note("Most of it was sentences translated while they talk (\"Translate each sentence right away\", under Captions while they talk). "
                 "The finished caption is translated either way.", kBusy);
    }
    ImGui::EndChild();

    // ---- the right column
    ImGui::SetCursorScreenPos(ImVec2(top.x + leftW + gapW, top.y));
    if (service == kUseEleven) {
        beginPanel("useright", ImVec2(rightW, bodyH), "Last 7 days");
        static std::vector<ElevenDay> testDays;  // (for tests: a picture of the chart without an account, CIMA_TEST_USAGE_DAYS)
        if (testDays.empty() && std::getenv("CIMA_TEST_USAGE_DAYS"))
            for (int i = 0; i < 7; ++i) {
                ElevenDay d;
                d.start = int64_t(std::time(nullptr)) - int64_t(6 - i) * 86400;
                d.written = i == 5 ? 0 : 9000 + 2100 * ((i * 5) % 7);
                d.live = i % 3 == 1 ? 3400 : i == 6 ? 500 : 0;
                d.voice = i == 5 ? 0 : 1800 + 3900 * ((i * 3) % 4);
                testDays.push_back(d);
            }
        const std::vector<ElevenDay>& days = testDays.empty() ? m.elevenDays : testDays;
        if (days.empty()) {
            note(c.apiKey.empty() ? "Add your ElevenLabs key in Settings > Accounts." : "Not read yet (or this key can't read the account's usage).");
        } else {
            const float chartH = std::min(em() * 9.f, ImGui::GetContentRegionAvail().y * 0.5f);
            static const ImVec4 kPartColors[] = {kUseFeatureColors[3], rgb(0x8EC5FF), kSignal, kUseFeatureColors[1], kUseFeatureColors[6]};
            const auto part = [&](int i, int k) {
                const ElevenDay& d = days[size_t(i)];
                return k == 0 ? d.written : k == 1 ? d.live : k == 2 ? d.voice : k == 3 ? d.changer : d.other;
            };
            const auto dayName = [&](int i) {
                char day[16] = "";
                const std::time_t ts = std::time_t(days[size_t(i)].start);
                std::tm tm{};
#ifdef _WIN32
                gmtime_s(&tm, &ts);
#else
                gmtime_r(&ts, &tm);
#endif
                std::strftime(day, sizeof(day), "%d.%m", &tm);
                return std::string(day);
            };
            // The day under the pointer says what its credits went on.
            const int hot = usageLine(int(days.size()), 5, part, kPartColors, dayName, [](double v) { return usageShort(v); }, chartH);
            if (hot >= 0) {
                static const char* const kPartNames[] = {"Written down", "Live words", "Voice", "Changer", "Other"};
                ImGui::BeginTooltip();
                ImGui::TextColored(kMuted, "%s", dayName(hot).c_str());
                for (int k = 0; k < 5; ++k)
                    if (part(hot, k) > 0) ImGui::Text("%s: %s", T(kPartNames[k]), usageCount((long long)part(hot, k)).c_str());
                if (days[size_t(hot)].total() <= 0) ImGui::TextUnformatted(T("Nothing used"));
                ImGui::EndTooltip();
            }
            usageKey(kUseFeatureColors[3], "Written down");
            ImGui::SameLine(0, em() * 1.2f);
            usageKey(rgb(0x8EC5FF), "Live words");
            ImGui::SameLine(0, em() * 1.2f);
            usageKey(kSignal, "Voice");
            ImGui::SameLine(0, em() * 1.2f);
            usageKey(kUseFeatureColors[1], "Changer");
            gap(0.4f);
            double sum = 0;
            for (const ElevenDay& d : days) sum += d.total();
            char b[200];
            std::snprintf(b, sizeof(b), TF("%s credits in these 7 days, from your ElevenLabs account. Its days start at midnight UTC."),
                          usageCount((long long)sum).c_str());
            note(b);
        }
        ImGui::EndChild();
    } else {
        // Day by day, from what this PC counted: money for the services with a price, letters or lines for the others.
        const int nDays = range == 3 ? 30 : 7;
        const bool money = service == kUseClaude || service == kUseGemini || service == kUseOpenAI || service == kUseFish;
        const bool letters = service == kUseDeepL || service == kUseMicrosoft;
        beginPanel("useday", ImVec2(rightW, 0), nDays == 30 ? "Last 30 days" : "Last 7 days", true);
        {
            const std::vector<UseAmount> each = useEachDay(service, nDays);
            ImVec4 color = kSignal;
            for (const Svc& s : kSvcs)
                if (s.use == service) color = s.color;
            const auto at = [&](int i, int) {
                const UseAmount& a = each[size_t(i)];
                return money ? a.dollars : letters ? double(a.letters) : double(a.requests);
            };
            const auto say = [&](double v) { return money ? usageMoney(v) : usageShort(v); };
            const auto dayName = [&](int i) {
                char day[16] = "";
                const std::time_t ts = std::time(nullptr) - std::time_t(nDays - 1 - i) * 86400;
                std::tm tm{};
#ifdef _WIN32
                localtime_s(&tm, &ts);
#else
                localtime_r(&ts, &tm);
#endif
                std::strftime(day, sizeof(day), "%d.%m", &tm);
                return std::string(day);
            };
            const auto withUnit = [&](double v) {
                return money ? usageMoney(v) : letters ? usageShort(v) + " " + T("letters") : usageCount((long long)v) + " " + T("lines");
            };
            const int hot = usageLine(nDays, 1, at, &color, dayName, say, std::min(em() * 6.5f, bodyH * 0.28f));
            if (hot >= 0) {
                ImGui::BeginTooltip();
                ImGui::TextColored(kMuted, "%s", dayName(hot).c_str());
                ImGui::TextUnformatted(at(hot, 0) > 0 ? withUnit(at(hot, 0)).c_str() : T("Nothing used"));
                ImGui::EndTooltip();
            }
            double sum = 0;
            for (int i = 0; i < nDays; ++i) sum += at(i, 0);
            char b[200];
            std::snprintf(b, sizeof(b), TF("%s in these %d days, as counted on this PC."), withUnit(sum).c_str(), nDays);
            note(b);
        }
        ImGui::EndChild();
        const float usedH = ImGui::GetItemRectSize().y + em() * 0.8f;
        ImGui::SetCursorScreenPos(ImVec2(top.x + leftW + gapW, top.y + usedH));
        const float restH = std::max(em() * 6.f, bodyH - usedH);
        if (service == kUseClaude || service == kUseGemini || service == kUseOpenAI) {
        beginPanel("useright", ImVec2(rightW, restH), "Last requests in this session");
        const std::vector<UseRecent> recent = useRecent(service);
        if (recent.empty()) {
            note("None yet in this session.");
        } else if (ImGui::BeginTable("##userecent", 5, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY,
                                     ImVec2(0, ImGui::GetContentRegionAvail().y - em() * 3.f))) {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn(T("Time"), ImGuiTableColumnFlags_WidthStretch, 1.1f);
            ImGui::TableSetupColumn(T("For"), ImGuiTableColumnFlags_WidthStretch, 2.f);
            ImGui::TableSetupColumn(T("In"), ImGuiTableColumnFlags_WidthStretch, 0.8f);
            ImGui::TableSetupColumn(T("Cached"), ImGuiTableColumnFlags_WidthStretch, 0.9f);
            ImGui::TableSetupColumn(T("Cost"), ImGuiTableColumnFlags_WidthStretch, 1.f);
            ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
            ImGui::PushStyleColor(ImGuiCol_TableHeaderBg, kField);
            ImGui::TableHeadersRow();
            ImGui::PopStyleColor(2);
            static const char* const kShort[] = {"My voice", "Caption", "While they talk", "Means check", "In my ear", "Changer", "Other"};
            for (const UseRecent& r : recent) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                char hm[16];
                const std::time_t ts = std::time_t(r.at);
                std::tm tm{};
#ifdef _WIN32
                localtime_s(&tm, &ts);
#else
                localtime_r(&ts, &tm);
#endif
                std::strftime(hm, sizeof(hm), "%H:%M:%S", &tm);
                ImGui::TextColored(kMuted, "%s", hm);
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(T(kShort[std::max(0, std::min(kUseFeatures - 1, r.feature))]));
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(usageCount(r.amount.tokensIn + r.amount.cacheRead + r.amount.cacheWritten).c_str());
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(usageCount(r.amount.cacheRead).c_str());
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(usageMoney(r.amount.dollars).c_str());
            }
            ImGui::EndTable();
        }
        gap(0.3f);
        note("Only counts and times are kept, never what anyone said.");
        ImGui::EndChild();
    } else {
        beginPanel("useright", ImVec2(rightW, restH), "Worth knowing");
        if (service == kUseDeepL)
            note("DeepL is accurate, with textbook wording. With an AI as the translation service, it's the backup for lines the AI "
                 "takes too long for, and it translates your \"Words for DeepL\". The free plan has 500,000 letters a month.");
        else if (service == kUseMicrosoft)
            note("Accurate, textbook wording in 100+ languages, 2 million letters a month free. It can translate Listen's captions on "
                 "its own: pick it on the Listen page under \"Translation service\".");
        else if (service == kUseFish)
            note("Fish Audio hears and speaks when it's the mode in use (the switch at the top left). Speaking is $15 for a million bytes of "
                 "text and hearing $0.36 for an hour of sound, taken from a balance you top up on fish.audio. It has no voice changer and no "
                 "transcription while you talk; those stay with ElevenLabs.");
        else if (service == kUseOtherAi)
            note("The AI service you added by its address. It bills your own account at its own prices, which CIMA Box can't see: "
                 "lines are counted here, not money, and the spending limits don't cover it. Its own site shows what it cost.");
        else
            note("Free and private: nothing leaves this PC. It uses your graphics card's memory, so a game that needs it can push part "
                 "of the model to the processor, and lines take longer. The log says when that happens.");
        gap(0.5f);
        const std::string role = service == kUseFish ? std::string() : usageRole(c, service == kUseDeepL ? kDeepL : service == kUseMicrosoft ? kMicrosoft : service == kUseOtherAi ? kOtherAi : kLocal);
        if (!role.empty()) note(role);
        ImGui::EndChild();
        }
    }
    (void)act;
}

// The whole window when it isn't the setup, the caption window or the mini window: the sidebar
// on the left, the page on the right.
void appFrame(UiModel& m, UiActions& act, bool picture) {
    const ImVec2 full = ImGui::GetContentRegionAvail();
    const float sideW = std::floor(std::max(em() * 12.f, std::min(em() * 14.5f, full.x * 0.22f)));
    const ImVec4 sideBg = mix(kBg, kPanel, 0.45f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(sideBg.x, sideBg.y, sideBg.z, picture ? gPanelAlpha : 1.f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(em() * 0.8f, em() * 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 0.f);
    ImGui::BeginChild("side", ImVec2(sideW, full.y), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
    sidebar(m, act);
    ImGui::EndChild();

    ImGui::SameLine(0, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(em() * 1.4f, em() * 0.9f));
    ImGui::BeginChild("main", ImVec2(0, full.y), ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    pageHeader(m, act);
    if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F, false)) m.findOpen = true;
    if (!gJump.want.empty() && --gJump.framesLeft < 0) gJump.want.clear();  // not shown right now (hidden by another choice)
    if (!m.spendAlert.empty()) spendBanner(m, act);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::BeginChild("page", ImVec2(0, 0), ImGuiChildFlags_None,
                      ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    switch (m.cfg.page) {
    case kPageHome: homePage(m, act); break;
    case kPageListen: listenPage(m, act); break;
    case kPageText: textPage(m, act); break;
    case kPageVR: vrPage(m, act); break;
    case kPageFeatures: featuresPage(m, act); break;
    case kPageSettings: settingsPage(m, act); break;
    case kPageUsage: usagePage(m, act); break;
    case kPageLocal: localPage(m, act); break;
    default: voicePage(m, act); break;
    }
    ImGui::EndChild();
    ImGui::EndChild();
}
