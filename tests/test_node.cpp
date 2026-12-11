// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Rev. J. Money
#include <regex>

#include "doctest.h"
#include "bbs/features.h"
#include "bbs/login_art.h"
#include "bbs/axisnet.h"
#include "bbs/node.h"
#include "bbs/password.h"
#include "bbs/theme.h"
#include "bbs/users.h"

using axis::bbs::Node;
using axis::bbs::SysInfo;

static std::string plain(const std::string& s) { return std::regex_replace(s, std::regex("\x1b\\[[0-9;]*m"), ""); }

static SysInfo info() {
    SysInfo s;
    s.ip = "192.168.1.77";
    s.host = "axis.local";
    s.wifi = "TestNet";
    s.rssi = -40;
    s.uptimeSec = 3725;
    s.freeHeap = 150000;
    s.timeText = "2026-11-02 22:30";
    s.storage = "SD card 7580 MB";
    return s;
}
static void type(Node& n, const std::string& s, uint32_t now = 1000) {
    n.input((const uint8_t*)s.data(), s.size(), now);
}

TEST_CASE("node greets with the AXIS welcome and asks for a handle") {
    Node n(1, info);
    n.begin(0);
    std::string out = plain(n.takeOutput());
    CHECK(out.find("Axis Micro BBS") != std::string::npos);
    CHECK(out.find("Handle:") != std::string::npos);
    CHECK(n.state() == Node::State::Login);
}

TEST_CASE("node echoes the handle, supports backspace, then shows the menu") {
    Node n(1, info);
    n.begin(0);
    plain(n.takeOutput());
    type(n, "Rew");
    CHECK(plain(n.takeOutput()) == "Rew");
    type(n, "\b");
    CHECK(plain(n.takeOutput()) == "\b \b");
    type(n, "v\r");
    std::string out = plain(n.takeOutput());
    CHECK(n.handle() == "Rev");
    CHECK(n.state() == Node::State::Menu);
    CHECK(out.find("Rev") != std::string::npos);
    CHECK(out.find("[C]") != std::string::npos);
    CHECK(out.find("[G]") != std::string::npos);
}

TEST_CASE("node asks again for an empty handle") {
    Node n(1, info);
    n.begin(0);
    plain(n.takeOutput());
    type(n, "   \r");
    CHECK(n.state() == Node::State::Login);
    CHECK(plain(n.takeOutput()).find("Handle:") != std::string::npos);
}

TEST_CASE("node caps the handle length at 30 characters") {
    Node n(1, info);
    n.begin(0);
    type(n, std::string(40, 'x') + "\r");
    CHECK(n.handle().size() == 30);
}

static Node loggedIn() {
    Node n(1, info);
    n.begin(0);
    type(n, "Rev\r");
    plain(n.takeOutput());
    return n;
}

TEST_CASE("credits name Rev J Money, rotatocam.com and jmscnc.com") {
    Node n = loggedIn();
    type(n, "c");
    std::string out = plain(n.takeOutput());
    CHECK(out.find("Rev. J. Money") != std::string::npos);
    CHECK(out.find("rotatocam.com") != std::string::npos);
    CHECK(out.find("jmscnc.com") != std::string::npos);
    CHECK(out.find("GPL") != std::string::npos);
    CHECK(out.find("Axis Micro BBS") != std::string::npos);
}

TEST_CASE("info shows the board's uptime, not its address") {
    Node n = loggedIn();
    type(n, "I");
    std::string out = plain(n.takeOutput());
    CHECK(out.find("1h 2m") != std::string::npos);
    CHECK(out.find("192.168.1.77") == std::string::npos);
    CHECK(out.find("axis.local") == std::string::npos);
    CHECK(out.find("SD card 7580 MB") == std::string::npos);
    CHECK(out.find("TestNet") == std::string::npos);
}

namespace {
uint32_t statsRng() { return 0x5A5A5A5Au; }
SysInfo  privateInfo() {
    SysInfo s;
    s.ip = "10.0.0.9";
    s.host = "secret-host";
    s.wifi = "HomeNet";
    s.rssi = -50;
    s.storage = "/data/sd";
    s.uptimeSec = 3725;
    s.freeHeap = 150000;
    s.hardware = "PC";
    s.nodesTotal = 2;
    s.nodes = {"Spindle Kid", ""};
    return s;
}
axis::bbs::User statsUser(const char* handle, uint32_t calls, uint32_t up, uint32_t down) {
    axis::bbs::User u;
    u.handle = handle;
    u.salt = axis::bbs::makeSalt(statsRng);
    u.hash = axis::bbs::hashPassword(u.salt, "secret99");
    u.status = axis::bbs::User::Status::Validated;
    u.calls = calls;
    u.uploads = up;
    u.downloads = down;
    return u;
}
// a board with three callers on the books (one a twit), Spindle Kid logged in
struct StatsRig {
    axis::bbs::UserStore users;
    Node                 n;
    explicit StatsRig(axis::bbs::BbsConfig c) : n(1, privateInfo, std::move(c)) {
        axis::bbs::User me = statsUser("Spindle Kid", 41, 2 * 1024 * 1024, 48 * 1024);
        me.created = 1700000000;   // 2023-11-14
        me.lastCall = 1750000000;  // 2025-06-15
        me.location = "Myrtle Beach";
        users.add(me);
        users.add(statsUser("Top Dog", 900, 0, 5 * 1024));
        axis::bbs::User twit = statsUser("TwitCaller", 5000, 0, 0);
        twit.twit = true;
        users.add(twit);
        n.setAccounts(&users, [] {}, statsRng, [] { return 1800000000u; });
        n.setDayStats([] {
            axis::bbs::DayStats d;
            d.calls = 7, d.posts = 3, d.uploads = 2, d.total = 1234;
            return d;
        });
        n.begin(0);
        type(n, "Spindle Kid\rsecret99\r");
        n.takeOutput();
    }
    std::string key(const char* k) {
        type(n, k);
        return plain(n.takeOutput());
    }
};
axis::bbs::BbsConfig statsCfg() {
    axis::bbs::BbsConfig c;
    c.bbsName = "Chip Pile BBS";
    c.location = "Myrtle Beach";
    c.sysopHandle = "Rev";
    return c;
}
void checkPrivate(const std::string& out) {
    for (const char* p : {"10.0.0.9", "secret-host", "HomeNet", "/data/sd", "dBm", "KB free"}) CHECK(out.find(p) == std::string::npos);
}
}  // namespace

TEST_CASE("system stats show the board's numbers and no private details") {
    StatsRig r(statsCfg());
    std::string out = r.key("i");
    checkPrivate(out);
    CHECK(out.find("Chip Pile BBS") != std::string::npos);
    CHECK(out.find("Rev") != std::string::npos);
    CHECK(out.find("1 on now of 2") != std::string::npos);
    CHECK(out.find("7 calls, 3 posts, 2 uploads") != std::string::npos);
    CHECK(out.find("1234 calls") != std::string::npos);
    CHECK(out.find("members   2") != std::string::npos);  // the twit is not counted for a caller
    CHECK(out.find("Top Dog") != std::string::npos);      // the top caller
    CHECK(out.find("900") != std::string::npos);
    CHECK(out.find("2.0M") != std::string::npos);         // the top uploader's bytes
    CHECK(out.find("TwitCaller") == std::string::npos);
    size_t top = out.find("callers ");
    REQUIRE(top != std::string::npos);
    CHECK(out.find("Top Dog", top) < out.find("Spindle Kid", top));  // first in the callers column
}

TEST_CASE("your stats show the caller's own numbers") {
    StatsRig r(statsCfg());
    std::string out = r.key("z");
    checkPrivate(out);
    CHECK(out.find("Spindle Kid") != std::string::npos);
    CHECK(out.find("calls     42") != std::string::npos);  // this call counted
    CHECK(out.find("since 2023-11-14") != std::string::npos);
    CHECK(out.find("2025-06-15") != std::string::npos);    // the call before this one
    CHECK(out.find("2.0M / 48K") != std::string::npos);
    CHECK(out.find("Myrtle Beach") != std::string::npos);
    CHECK(out.find("time left") != std::string::npos);
    CHECK(out.find("Top Dog") == std::string::npos);
}

TEST_CASE("about shows the public address only when set") {
    StatsRig plainBoard(statsCfg());
    std::string out = plainBoard.key("c");
    checkPrivate(out);
    CHECK(out.find("telnet") == std::string::npos);
    CHECK(out.find("Rev. J. Money, rotatocam.com, jmscnc.com") != std::string::npos);
    CHECK(out.find("GPLv3") != std::string::npos);
    CHECK(out.find(axis::bbs::kAxisVersion) != std::string::npos);
    CHECK(out.find("Axis Micro BBS") != std::string::npos);
    CHECK(out.find("Linux now, Windows coming soon, and ESP32 boards") != std::string::npos);
    CHECK(out.find("github.com/revjmoney/axis-bbs") != std::string::npos);
    CHECK(out.find("PC") != std::string::npos);
    axis::bbs::BbsConfig c = statsCfg();
    c.publicHost = "bbs.example.org";
    c.telnetPort = 2323;
    StatsRig pub(c);
    out = pub.key("c");
    checkPrivate(out);
    CHECK(out.find("bbs.example.org port 2323") != std::string::npos);
    CHECK(out.find("Rev. J. Money, rotatocam.com, jmscnc.com") != std::string::npos);
}

TEST_CASE("the matrix front door shows no private address before login") {
    axis::bbs::BbsConfig cfg;
    cfg.theme = "oblivion";  // the matrix front door (the o2 look opens on it)
    cfg.bbsName = "Chip Pile BBS";
    Node n(1, privateInfo, cfg);
    n.begin(0);
    std::string out = plain(n.takeOutput());
    CHECK(n.state() == Node::State::Matrix);
    for (const char* p : {"10.0.0.9", "secret-host", "/data/sd"}) CHECK(out.find(p) == std::string::npos);
    CHECK(out.find("bbs.example.org") == std::string::npos);  // no dial line without a public address
    CHECK(out.find("C H I P") != std::string::npos);  // the board name, letter-spaced in the title bar

    cfg.publicHost = "bbs.example.org";
    Node n2(1, privateInfo, cfg);
    n2.begin(0);
    std::string out2 = plain(n2.takeOutput());
    CHECK(out2.find("bbs.example.org") != std::string::npos);  // the public address, when the sysop set one
    for (const char* p : {"10.0.0.9", "secret-host"}) CHECK(out2.find(p) == std::string::npos);
    axis::bbs::theme::use(axis::bbs::theme::Look::Axis);
}

TEST_CASE("the AxisNet card advertises the public address only, never the LAN one") {
    axis::bbs::BbsConfig cfg;
    cfg.bbsName = "Chip Pile BBS";
    Node n(1, privateInfo, cfg);
    n.begin(0);
    n.takeOutput();
    type(n, "Rev\r");  // logged in by handle
    n.takeOutput();
    type(n, "j");
    std::string out = plain(n.takeOutput());
    CHECK(out.find("AXIS NET") != std::string::npos);
    CHECK(out.find("no public address") != std::string::npos);  // empty publicHost: the card advertises none
    for (const char* p : {"10.0.0.9", "secret-host"}) CHECK(out.find(p) == std::string::npos);

    cfg.publicHost = "bbs.example.org";
    cfg.telnetPort = 2323;
    Node n2(1, privateInfo, cfg);
    n2.begin(0);
    n2.takeOutput();
    type(n2, "Rev\r");
    n2.takeOutput();
    type(n2, "j");
    std::string out2 = plain(n2.takeOutput());
    CHECK(out2.find("bbs.example.org:2323") != std::string::npos);
    for (const char* p : {"10.0.0.9", "secret-host"}) CHECK(out2.find(p) == std::string::npos);
}

TEST_CASE("goodbye logs off and asks to hang up") {
    Node n = loggedIn();
    CHECK_FALSE(n.wantsHangup());
    type(n, "g");
    CHECK(plain(n.takeOutput()).find("Goodbye") != std::string::npos);
    CHECK(n.wantsHangup());
    CHECK(n.state() == Node::State::Done);
}

TEST_CASE("idle callers are logged off after 5 minutes") {
    Node n = loggedIn();
    n.poll(1000 + 299000);
    CHECK_FALSE(n.wantsHangup());
    n.poll(1000 + 300001);
    CHECK(n.wantsHangup());
    CHECK(plain(n.takeOutput()).find("idle") != std::string::npos);
}

TEST_CASE("unknown menu keys redraw the menu prompt") {
    Node n = loggedIn();
    type(n, "z");
    CHECK(plain(n.takeOutput()).find("Command") != std::string::npos);
}

TEST_CASE("busy screen tells the caller the node is busy") {
    CHECK(axis::bbs::busyScreen().find("busy") != std::string::npos);
}

TEST_CASE("menu shows Doors") {
    Node n(1, info);
    n.begin(0);
    type(n, "Rev\r");
    CHECK(plain(n.takeOutput()).find("[D]") != std::string::npos);
}

TEST_CASE("D lists the configured doors") {
    Node n = loggedIn();
    type(n, "d");
    std::string out = plain(n.takeOutput());
    CHECK((out.find("Legend of the Red Dragon") != std::string::npos) == (AXIS_LORD == 1));
    CHECK((out.find("[1]") != std::string::npos) == (AXIS_LORD || AXIS_ANSIVIEW || AXIS_SCRIPTS));  // (no door built in: none listed)
    CHECK((out.find("ANSI Movies") != std::string::npos) == (AXIS_ANSIVIEW == 1));
    CHECK(n.state() == Node::State::Doors);
}

#if AXIS_ANSIVIEW
TEST_CASE("the movie door is its own row and a copied viewer is listed once") {
    axis::bbs::BbsConfig c;
    c.doors = {{"lord", "Legend of the Red Dragon", "*LORD", "", "none"},
               {"ansiview", "ANSI Pack Viewer", "*ANSIVIEW", "ansi", "none"},
               {"ansiview", "ANSI Pack Viewer", "*ANSIVIEW", "ansi,scene-block", "doorsys"},
               {"ansiview", "ANSI Pack Viewer", "*ANSIVIEW", "ansi,scene-block", "doorsys"}};
    Node n(1, info, c);
    auto doors = n.doorChoices();
    const size_t lord = AXIS_LORD ? 1 : 0;  // (the LORD row first, when LORD is in the build)
    REQUIRE(doors.size() == 2 + lord);
    CHECK(doors[lord].name == "ANSI Movies");
    CHECK(doors[lord].args == "ansi");
    CHECK(doors[lord + 1].name == "ANSI Packs");
    CHECK(doors[lord + 1].id == "ansiview");
}
#endif

#if AXIS_LORD
TEST_CASE("choosing LORD requests the door") {
    Node n = loggedIn();
    type(n, "d1");
    CHECK(n.state() == Node::State::InDoor);
    CHECK(n.doorRequested() == "lord");
    CHECK(n.door().exe == "*LORD");  // the native game
}
#endif

TEST_CASE("a key that is not a door goes back to the menu") {
    Node n = loggedIn();
    type(n, "dq");
    CHECK(n.state() == Node::State::Menu);
    CHECK(n.doorRequested().empty());
}

#if AXIS_LORD || AXIS_ANSIVIEW || AXIS_SCRIPTS  // (a build with no door at all has no door 1)
TEST_CASE("after the door the caller is back at the menu") {
    Node n = loggedIn();
    type(n, "d1");
    plain(n.takeOutput());
    n.resumeAfterDoor(Node::DoorEnd::Normal, 50000);
    CHECK(n.state() == Node::State::Menu);
    CHECK(n.doorRequested().empty());
    CHECK(plain(n.takeOutput()).find("Command:") != std::string::npos);
}

TEST_CASE("door out of memory returns the caller to the menu") {
    Node n = loggedIn();
    type(n, "d1");
    plain(n.takeOutput());
    n.resumeAfterDoor(Node::DoorEnd::OutOfMemory, 50000);
    std::string out = plain(n.takeOutput());
    CHECK(out.find("out of memory") != std::string::npos);
    CHECK(n.state() == Node::State::Menu);
}

TEST_CASE("a long door does not count as idle time") {
    Node n = loggedIn();
    type(n, "d1", 1000);
    n.poll(20 * 60000);  // 20 minutes in the door
    CHECK(n.state() == Node::State::InDoor);
    n.resumeAfterDoor(Node::DoorEnd::Normal, 20 * 60000);
    n.poll(20 * 60000 + 1000);
    CHECK(n.state() == Node::State::Menu);
}
#endif

static SysInfo fullInfo() {
    SysInfo s = info();
    s.callsToday = 7;
    s.nodesTotal = 1;
    s.nodes = {"Rev"};
    s.hardware = "ESP32 CYD 240 MHz";
    return s;
}

TEST_CASE("login screen shows the drippy logo and the board's details") {
    axis::bbs::BbsConfig cfg;
    cfg.sysopHandle = "Rev";
    cfg.location = "The Workshop";
    Node n(1, fullInfo, cfg);
    n.begin(0);
    std::string raw = n.takeOutput(), out = plain(raw);
    CHECK(raw.find(kLoginArt) != std::string::npos);  // the drippy logo from art/login.ans, as is
    CHECK(out.find("The Workshop") != std::string::npos);
    CHECK(out.find("ESP32 CYD") != std::string::npos);
    CHECK(out.find("calls today 7") != std::string::npos);
    CHECK(out.find(axis::bbs::kAxisVersion) != std::string::npos);
    CHECK(out.find("axis.local") == std::string::npos);  // nothing private before login
}

TEST_CASE("the pre-login welcome banner shows no private details") {
    SysInfo priv = info();  // ip 192.168.1.77, host axis.local, storage "SD card 7580 MB"
    priv.ip = "10.0.0.9";
    priv.host = "secret-host";
    priv.storage = "/data/sd";
    axis::bbs::BbsConfig cfg;  // no publicHost
    Node                 n(1, [priv] { return priv; }, cfg);
    n.begin(0);
    std::string out = plain(n.takeOutput());
    for (const char* p : {"10.0.0.9", "secret-host", "/data/sd"}) CHECK(out.find(p) == std::string::npos);
    CHECK(out.find("bbs.example.org") == std::string::npos);  // no address line at all with publicHost empty
    CHECK(out.find(cfg.bbsName) != std::string::npos);        // the box still has its non-private rows

    cfg.publicHost = "bbs.example.org";
    cfg.telnetPort = 2323;
    Node n2(1, [priv] { return priv; }, cfg);
    n2.begin(0);
    std::string out2 = plain(n2.takeOutput());
    CHECK(out2.find("bbs.example.org") != std::string::npos);  // the public address, when the sysop set one
    CHECK(out2.find("2323") != std::string::npos);
    for (const char* p : {"10.0.0.9", "secret-host", "/data/sd"}) CHECK(out2.find(p) == std::string::npos);
}

TEST_CASE("login screen lists the active nodes") {
    Node n(1, fullInfo);
    n.begin(0);
    std::string out = plain(n.takeOutput());
    CHECK(out.find("1 of 1") != std::string::npos);
    CHECK(out.find("you") != std::string::npos);
}

TEST_CASE("login screen credits jmscnc.com and rotatocam.com") {
    Node n(1, fullInfo);
    n.begin(0);
    std::string out = plain(n.takeOutput());
    CHECK(out.find("jmscnc.com") != std::string::npos);
    CHECK(out.find("rotatocam.com") != std::string::npos);
}

TEST_CASE("login screen fits a 25 line terminal") {
    Node n(1, fullInfo);
    n.begin(0);
    std::string out = plain(n.takeOutput());
    size_t lines = 0;
    for (size_t i = out.find("\x1b[2J"); i < out.size(); i++) lines += out[i] == '\n';
    CHECK(lines <= 24);
}

TEST_CASE("with a direct line the login art goes straight out, never copied into the node's output") {
    Node        plainNode(1, info);
    plainNode.begin(0);
    std::string whole = plainNode.takeOutput();

    Node        n(1, info);
    std::string direct;
    n.setDirect([&](const char* p, size_t len) { direct.append(p, len); });
    n.begin(0);
    std::string rest = n.takeOutput();
    CHECK(direct + rest == whole);  // the same screen, in the same order
    CHECK(direct.find(kLoginArt) != std::string::npos);
    CHECK(rest.find(kLoginArt) == std::string::npos);
    CHECK(rest.size() < 4096);  // what the node holds stays small
}

namespace {
struct ChatRig {
    Node                                    n = loggedIn();
    std::vector<std::pair<std::string, bool>> said;
    ChatRig() {
        n.setChat([this](const std::string& text, bool page) { said.push_back({text, page}); },
                  [] {
                      return std::vector<Node::WhoLine>{{1, "Rev", "Chat"}, {2, "Spindle Kid", "Files"}, {3, "", ""}};
                  });
        n.takeOutput();
    }
};
}  // namespace

TEST_CASE("the menu offers the teleconference, who's online and a page for the sysop") {
    Node n = loggedIn();
    type(n, "c");  // credits, then the menu again
    std::string out = plain(n.takeOutput());
    CHECK(out.find("[T]") != std::string::npos);
    CHECK(out.find("[W]") != std::string::npos);
    CHECK(out.find("[P]") != std::string::npos);
}

TEST_CASE("in the teleconference a typed line goes to every node and lines from others show up") {
    ChatRig r;
    type(r.n, "t");
    CHECK(r.n.state() == Node::State::Chat);
    std::string out = plain(r.n.takeOutput());
    CHECK(out.find("/Q") != std::string::npos);
    type(r.n, "anyone cutting aluminum?\r");
    REQUIRE(r.said.size() == 1);
    CHECK(r.said[0].first == "anyone cutting aluminum?");
    CHECK_FALSE(r.said[0].second);
    r.n.takeOutput();
    type(r.n, "half a li");  // typing when a line arrives: the line shows, then what was typed
    r.n.takeOutput();
    r.n.chatIn(2, "Spindle Kid", "yes, 6061 on a rotary", false);
    out = plain(r.n.takeOutput());
    CHECK(out.find("Spindle Kid") != std::string::npos);
    CHECK(out.find("6061 on a rotary") != std::string::npos);
    CHECK(out.rfind("half a li") > out.find("6061"));
    type(r.n, "\b\b\b\b\b\b\b\b\b/q\r");
    CHECK(r.n.state() == Node::State::Menu);
    CHECK(r.said.size() == 1);  // /Q isn't said to anyone
}

TEST_CASE("lines arriving outside the teleconference don't interrupt the caller") {
    ChatRig r;
    r.n.chatIn(2, "Spindle Kid", "hello?", false);
    CHECK(plain(r.n.takeOutput()).find("hello?") == std::string::npos);
}

TEST_CASE("who's online lists every node with its caller and what they're doing") {
    ChatRig r;
    type(r.n, "w");
    std::string out = plain(r.n.takeOutput());
    CHECK(out.find("Spindle Kid") != std::string::npos);
    CHECK(out.find("Files") != std::string::npos);
    CHECK(out.find("waiting") != std::string::npos);  // node 3 has nobody
    CHECK(r.n.state() == Node::State::Menu);
}

TEST_CASE("a page asks for a message and sends it to the sysop") {
    ChatRig r;
    type(r.n, "p");
    CHECK(r.n.state() == Node::State::Paging);
    type(r.n, "need a file validated\r");
    REQUIRE(r.said.size() == 1);
    CHECK(r.said[0].first == "need a file validated");
    CHECK(r.said[0].second);
    CHECK(r.n.state() == Node::State::Menu);
    CHECK(plain(r.n.takeOutput()).find("sysop") != std::string::npos);
    type(r.n, "p\r");  // an empty page is no page
    CHECK(r.said.size() == 1);
}

#if AXIS_LORD || AXIS_ANSIVIEW || AXIS_SCRIPTS  // (a build with no door at all has no door 1)
TEST_CASE("a door that's busy for another caller on this board sends the caller back politely") {
    Node n = loggedIn();
    type(n, "d1\r");
    REQUIRE(n.state() == Node::State::InDoor);
    n.takeOutput();
    n.resumeAfterDoor(Node::DoorEnd::Busy, 2000);
    std::string out = plain(n.takeOutput());
    CHECK(n.state() == Node::State::Menu);
    CHECK(out.find("another caller") != std::string::npos);
    CHECK(out.find("Back from") == std::string::npos);  // they never went in
}
#endif

TEST_CASE("with the login splash on, the RotatoCAM splash plays before the welcome, and a key skips it") {
    axis::bbs::BbsConfig c;
    c.loginSplash = true;
    Node n(1, info, c);
    n.begin(0);
    CHECK(n.state() == Node::State::Splash);
    std::string out = n.takeOutput();
    for (uint32_t t = 20; t < 1500; t += 20) n.poll(t);
    out += n.takeOutput();
    CHECK(out.find("Handle:") == std::string::npos);  // still playing
    n.input((const uint8_t*)" ", 1, 1600);  // impatient caller
    n.poll(1620);
    CHECK(n.state() == Node::State::Login);
    CHECK(plain(n.takeOutput()).find("Handle:") != std::string::npos);
}

TEST_CASE("the splash hands over to the welcome by itself when it's done") {
    axis::bbs::BbsConfig c;
    c.loginSplash = true;
    Node n(1, info, c);
    n.begin(0);
    for (uint32_t t = 0; t < 9000; t += 50) n.poll(t);
    CHECK(n.state() == Node::State::Login);
    CHECK(plain(n.takeOutput()).find("Handle:") != std::string::npos);
}

namespace {
struct LinerRig {
    std::vector<std::string> wall = {"Rev: welcome to the underground", "Spindle Kid: 6061 or bust"};
    Node                     n = loggedInWithLiners();
    Node loggedInWithLiners() {
        Node n(1, info);
        n.setOneLiners([this] { return wall; }, [this](const std::string& l) { wall.push_back(l); });
        n.begin(0);
        type(n, "Rev\r");
        return n;
    }
};
}  // namespace

TEST_CASE("after login the oneliners show and the caller may add one") {
    LinerRig    r;
    std::string out = plain(r.n.takeOutput());
    CHECK(out.find("ONELINERS") != std::string::npos);
    CHECK(out.find("6061 or bust") != std::string::npos);
    CHECK(r.n.state() == Node::State::OneLinerAsk);
    type(r.n, "y");
    CHECK(r.n.state() == Node::State::OneLiner);
    type(r.n, "first post from the shop\r");
    CHECK(r.wall.back() == "Rev: first post from the shop");
    CHECK(r.n.state() == Node::State::Menu);
}

TEST_CASE("a caller can skip the oneliners, and an empty line adds nothing") {
    LinerRig r;
    r.n.takeOutput();
    type(r.n, "n");
    CHECK(r.n.state() == Node::State::Menu);
    LinerRig e;
    type(e.n, "y\r");
    CHECK(e.wall.size() == 2);
    CHECK(e.n.state() == Node::State::Menu);
}

TEST_CASE("without a oneliner wall the caller goes straight to the menu") {
    Node n = loggedIn();
    CHECK(n.state() == Node::State::Menu);
}

TEST_CASE("activity text follows the caller from login to a door and chat") {
    Node n(1, info);
    n.begin(0);
    CHECK(n.activityText() == "logging in");
    type(n, "Rev\r");
    CHECK(n.activityText() == "main menu");
#if AXIS_LORD || AXIS_ANSIVIEW  // (door 1 is LORD, else the movies)
    type(n, "d1\r");
    CHECK(n.activityText().rfind(AXIS_LORD ? "in Legend of the Red Dragon" : "in ANSI Movies", 0) == 0);
#endif
}

TEST_CASE("a local sysop login starts at the menu as sysop, no handle or password asked") {
    axis::bbs::BbsConfig c;
    c.sysopHandle = "Rev";
    c.loginSplash = true;  // (not for the local console)
    Node n(1, info, c);
    n.beginLocal(0);
    CHECK(n.isSysop());
    CHECK(n.handle() == "Rev");
    CHECK(n.state() == Node::State::Menu);
    CHECK(plain(n.takeOutput()).find("Handle:") == std::string::npos);
}

#if AXIS_LORD || AXIS_ANSIVIEW || AXIS_SCRIPTS  // (a build with no door at all has no door 1)
TEST_CASE("a door asked for at the board's own screen says to call in for doors") {
    Node n = loggedIn();
    type(n, "d1\r");
    REQUIRE(n.state() == Node::State::InDoor);
    n.takeOutput();
    n.resumeAfterDoor(Node::DoorEnd::NotHere, 2000);
    CHECK(n.state() == Node::State::Menu);
    CHECK(plain(n.takeOutput()).find("telnet") != std::string::npos);
}
#endif

TEST_CASE("an edited main menu shows its items and only its hotkeys work") {
    axis::bbs::BbsConfig c;
    c.mainMenu = {{"X", "Message Bases", "messages"}, {"Q", "Leave", "goodbye"}};
    axis::bbs::Node n(1, [] { return axis::bbs::SysInfo{}; }, c);
    n.begin(0);
    n.input((const uint8_t*)"\r", 1, 100);  // past the splash
    for (int i = 0; i < 6 && n.state() != axis::bbs::Node::State::Menu; i++) {
        n.takeOutput();
        n.input((const uint8_t*)"Tester\r", 7, 200 + i * 100);
        n.input((const uint8_t*)"\r", 1, 300 + i * 100);
    }
    if (n.state() == axis::bbs::Node::State::Menu) {
        n.takeOutput();
        n.input((const uint8_t*)"?", 1, 2000);
        std::string out = n.takeOutput();
        CHECK(out.find("Message Bases") != std::string::npos);
        CHECK(out.find("Leave") != std::string::npos);
        n.input((const uint8_t*)"f", 1, 2100);  // files isn't on this menu
        CHECK(n.takeOutput().find("Not on this menu") != std::string::npos);
        n.input((const uint8_t*)"q", 1, 2200);  // Q runs goodbye
        CHECK(n.state() != axis::bbs::Node::State::Menu);
    }
}

TEST_CASE("with no DOS runtime in the firmware, every .EXE door stays off the doors menu") {
    axis::bbs::BbsConfig c = axis::bbs::parseConfig(
        "door1=lord|Legend of the Red Dragon|LORD.EXE|%N NOEMS /DREW|doorsys\n"
        "door2=blackjack|BBS Black Jack|BLKJK.EXE|BJ.CFG|doorsys\n"
        "door3=four|AXIS FOUR|FOUR.EXE|%N|doorsys\n"
        "door4=lord|LORD Fast|FAST.EXE|%N|doorsys\n");
    c.loginSplash = false;
    Node caller(1, info, c);
    caller.begin(0);
    type(caller, "Rev\r");
    caller.takeOutput();
    type(caller, "d");
    std::string out = plain(caller.takeOutput());
    CHECK(out.find("LORD Fast") == std::string::npos);
    CHECK(out.find("AXIS FOUR") == std::string::npos);
    CHECK(out.find("BBS Black Jack") == std::string::npos);
#if AXIS_LORD
    CHECK(out.find("LORD") != std::string::npos);  // the native game the saved list gets
    type(caller, "1");
    CHECK(caller.state() == Node::State::InDoor);
    CHECK(caller.door().exe == "*LORD");
#else
    CHECK(out.find("LORD") == std::string::npos);  // the native game's row is there, but this build has no LORD
#endif

    c.doors[0].enabled = true;
    Node sysop(1, info, c);
    sysop.beginLocalQuiet(0);
    for (const auto& d : sysop.doorChoices()) CHECK(axis::bbs::doorRuns(d));  // no LORD.EXE, no LORD Setup
}

TEST_CASE("section switches hide messages, files and doors for every caller") {
    axis::bbs::BbsConfig c;
    c.messagesOn = false;
    c.filesOn = false;
    c.doorsOn = false;
    Node n(1, info, c);
    n.begin(0);
    type(n, "Rev\r");
    std::string menu = plain(n.takeOutput());
    CHECK(menu.find("[M]") == std::string::npos);
    CHECK(menu.find("[F]") == std::string::npos);
    CHECK(menu.find("[D]") == std::string::npos);
    CHECK(menu.find("[G]") != std::string::npos);
    type(n, "m");
    CHECK(plain(n.takeOutput()).find("Messages are off.") != std::string::npos);
    CHECK(n.state() == Node::State::Menu);
    type(n, "e");
    CHECK(plain(n.takeOutput()).find("Messages are off.") != std::string::npos);
    type(n, "s");
    CHECK(plain(n.takeOutput()).find("Messages are off.") != std::string::npos);
    type(n, "f");
    CHECK(plain(n.takeOutput()).find(AXIS_FILES ? "Files are off." : "The file areas are not in this firmware.") != std::string::npos);
    type(n, "d");
    CHECK(plain(n.takeOutput()).find("Doors are off.") != std::string::npos);
    CHECK(n.state() == Node::State::Menu);

    Node local(1, info, c);
    local.beginLocal(0);
    local.takeOutput();
    type(local, "d");
    CHECK(plain(local.takeOutput()).find("Doors are off.") != std::string::npos);
    CHECK(local.state() == Node::State::Menu);
}

TEST_CASE("an Oblivion doors key says the section is off") {
    axis::bbs::BbsConfig c;
    c.theme = "oblivion";
    c.doorsOn = false;
    Node n(1, info, c);
    n.setArt([](const std::string& name) { return name == "MAIN.ANS" ? std::string("doors") : std::string(); });
    n.begin(0);
    type(n, "lRev\r");  // Oblivion opens on the matrix: L is Login
    n.takeOutput();
    type(n, "o");
    CHECK(plain(n.takeOutput()).find("Doors are off.") != std::string::npos);
    CHECK(n.state() == Node::State::Menu);
    axis::bbs::theme::use(axis::bbs::theme::Look::Axis);
}

TEST_CASE("an AXIS net card with no public host advertises no address to peers") {
    axis::bbs::AxisCard me;  // what axisSelfCard builds when cfg.publicHost is empty
    me.name = "Chip Pile BBS";
    me.host = "";            // the public address only: never the LAN IP
    me.port = 2323;
    me.location = "Myrtle Beach";
    std::string line = axis::bbs::axisLine(me);
    CHECK(line.find("10.0.0.9") == std::string::npos);
    CHECK(line.find("Chip Pile BBS||") != std::string::npos);  // the host field is empty between the bars

    // a peer board hears our HELLO: it must not store an empty-host card, so it has no address of ours to show
    std::vector<std::string> peerDir;
    std::string hello = std::string("AXISNET 1\nHELLO ") + line + "\nEND\n";
    axis::bbs::AxisHeard     heard = axis::bbs::axisTake(hello, peerDir, "peer.example.org");
    CHECK(heard.ok);
    CHECK(peerDir.empty());
}
