// Is ElevenLabs (or Claude, Gemini, DeepL) having problems right now? Reads each company's public
// status page now and then, so a failing request can be told apart from a problem in the app.
// The usual status page systems are understood (Statuspage, incident.io, Instatus, Better Stack).
// DeepL and Gemini are also asked directly whether they answer, and Google's incident feed is read
// for Gemini. A service that can't be checked shows as "unknown", never as fine.
#pragma once
#include <memory>
#include <string>
#include <vector>

enum ServiceHealth { kHealthUnknown = 0, kHealthOk, kHealthMaintenance, kHealthMinor, kHealthMajor };

struct ServiceStatus {
    std::string name;    // "ElevenLabs"
    std::string page;    // the status page people can open
    int health = kHealthUnknown;
    std::string detail;  // "All Systems Operational", or the current incident's title
    std::string word;    // its state in a word or two, where the usual ones (Working, Outage...) don't say it
};

class StatusWatcher {
public:
    StatusWatcher();
    ~StatusWatcher();
    StatusWatcher(const StatusWatcher&) = delete;
    StatusWatcher& operator=(const StatusWatcher&) = delete;

    void start();                          // checks now, then every 5 minutes
    void stop();
    void checkSoon();                      // e.g. after a request failed (at most once a minute)
    std::vector<ServiceStatus> state() const;

private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};

// Does each service answer from this PC right now, through the proxy in use? (Not its status page:
// whether it can be reached at all from here, which is what differs by country and network.)
enum ReachState { kReachChecking = 0, kReachYes, kReachNo };
struct Reach {
    const char* name = "";
    int state = kReachChecking;
    int ms = 0;  // how long the answer took
};
void reachStart();                // asks them all at once; does nothing while a check is running
std::vector<Reach> reachState();  // empty until the first check
bool reachBusy();
void reachStop();                 // before the app closes

// The two formats, exposed for testing. False if the text isn't that format.
bool parseStatuspage(const std::string& json, int& health, std::string& detail);
bool parseIncidentIo(const std::string& json, int& health, std::string& detail);
bool parseInstatus(const std::string& json, int& health, std::string& detail);
bool parseBetterStack(const std::string& json, int& health, std::string& detail);
bool parseGoogleIncidents(const std::string& json, int& health, std::string& detail);
