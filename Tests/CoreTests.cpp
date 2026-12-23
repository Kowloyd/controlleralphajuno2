// Unit tests for the JUCE-independent core (protocol, parameter model, presets,
// randomizer, undo/redo, A/B) and the arpeggiator engines.
// These are protocol SIMULATION tests: they verify encoding/decoding against the
// byte layouts in the JU-2 MIDI Implementation, not against a physical instrument.
#include "../Source/Core/AlphaJunoProtocol.h"
#include "../Source/Core/Handshake.h"
#include "../Source/Core/PatchTools.h"
#include "../Source/Core/PresetLibrary.h"
#include "../Source/Arp/AlphaJunoArpeggiator.h"
#include "../Source/Arp/PatternManager.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <random>
#include <string>
#include <vector>

using namespace aj;

static int failures = 0, checks = 0;
#define CHECK(cond) do { ++checks; if (! (cond)) { ++failures; std::printf ("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

struct TestCase { const char* name; std::function<void()> fn; };
static std::vector<TestCase>& registry() { static std::vector<TestCase> r; return r; }
struct Reg { Reg (const char* n, std::function<void()> f) { registry().push_back ({ n, std::move (f) }); } };
#define TEST(name) static void name(); static Reg reg_##name (#name, name); static void name()

static Patch randomPatch (std::mt19937& rng)
{
    Patch p;
    for (int id = 0; id < NUM_TONE_PARAMS; ++id)
    {
        auto& d = paramDef (id);
        p.set (id, std::uniform_int_distribution<int> (d.minValue, d.maxValue) (rng));
    }
    std::string n;
    for (int i = 0; i < 10; ++i) n += toneCharFromCode ((int) (rng() % 64));
    p.name = n;
    return p;
}

// ---------------------------------------------------------------------------------------
TEST (toneDataRoundTrip)
{
    std::mt19937 rng (1);
    for (int i = 0; i < 2000; ++i)
    {
        auto p = randomPatch (rng);
        auto d = p.toToneData();
        CHECK (d[31] == 0);
        CHECK ((d[3] & 0x80) == 0);           // *** bit is 0
        for (int b = 21; b <= 26; ++b) CHECK ((d[(size_t) b] & 0x40) == 0);
        auto q = Patch::fromToneData (d);
        CHECK (q == p);
    }
}

TEST (toneDataBitPositions)
{
    Patch p = Patch::initPatch();
    for (int id = 0; id < NUM_TONE_PARAMS; ++id) p.set (id, 0);
    p.name = "AAAAAAAAAA";
    p.set (CHORUS_SWITCH, 1);
    auto d = p.toToneData();
    CHECK (d[4] == 0x80);                     // b00 = chorus, byte 4 bit 7
    p.set (CHORUS_SWITCH, 0);
    p.set (DCO_RANGE, 3);                     // b17 b18 = 1 1 -> bytes 21, 22 bit 7
    d = p.toToneData();
    CHECK ((d[21] & 0x80) && (d[22] & 0x80));
    p.set (DCO_RANGE, 0);
    p.set (CHORUS_RATE, 0x7f);                // c6..c0 over bytes 27..30 bits 7/6
    d = p.toToneData();
    CHECK (d[27] == 0xC0 && d[28] == 0xC0 && d[29] == 0xC0 && d[30] == 0x40);
    p.set (CHORUS_RATE, 0);
    p.set (VCF_CUTOFF, 0x55);                 // byte 7
    p.set (DCO_AFTER_DEPTH, 0xA); p.set (VCF_KEY_FOLLOW, 0x3);
    d = p.toToneData();
    CHECK (d[7] == 0x55);
    CHECK (d[0] == 0xA3);
}

TEST (toneNameCharset)
{
    CHECK (toneCharFromCode (0) == 'A');
    CHECK (toneCharFromCode (25) == 'Z');
    CHECK (toneCharFromCode (26) == 'a');
    CHECK (toneCharFromCode (52) == '0');
    CHECK (toneCharFromCode (61) == '9');
    CHECK (toneCharFromCode (62) == ' ');
    CHECK (toneCharFromCode (63) == '-');
    for (int c = 0; c < 64; ++c) CHECK (toneCodeFromChar (toneCharFromCode (c)) == c);
    CHECK (sanitiseToneName ("Brass!") == "Brass     ");
    CHECK (sanitiseToneName ("A very long name") == "A very lon");
}

TEST (fourBitScaling)
{
    for (int v = 0; v <= 15; ++v)
        CHECK (fromMidiValue (DCO_AFTER_DEPTH, toMidiValue (DCO_AFTER_DEPTH, v)) == v);
    CHECK (toMidiValue (VCF_KEY_FOLLOW, 15) == 127);
    CHECK (toMidiValue (VCF_KEY_FOLLOW, 0) == 0);
    CHECK (toMidiValue (VCF_CUTOFF, 100) == 100);
    CHECK (toMidiValue (BENDER_RANGE, 12) == 12);
    CHECK (fromMidiValue (BENDER_RANGE, 127) == 12);  // clamped to documented range
}

TEST (iprBytes)
{
    auto b = AlphaJunoProtocol::buildIPR (0, VCF_CUTOFF, 100);
    const Bytes expected { 0xF0, 0x41, 0x36, 0x00, 0x23, 0x20, 0x01, 0x10, 0x64, 0xF7 };
    CHECK (b == expected);
    auto b2 = AlphaJunoProtocol::buildIPR (5, { { ENV_T1, 3 }, { ENV_L1, 120 } });
    CHECK (b2.size() == 12 && b2[3] == 5 && b2[7] == 26 && b2[8] == 3 && b2[9] == 27 && b2[10] == 120);
    auto m = AlphaJunoProtocol::decode (b2);
    CHECK (m.type == DecodedMessage::Type::IndividualParameters);
    CHECK (m.channel == 5 && m.parameters.size() == 2 && m.parameters[1].second == 120);
}

TEST (aprRoundTrip)
{
    std::mt19937 rng (2);
    for (int i = 0; i < 200; ++i)
    {
        auto p = randomPatch (rng);
        auto noName = AlphaJunoProtocol::buildAPR (3, p, false);
        auto withName = AlphaJunoProtocol::buildAPR (3, p, true);
        CHECK (noName.size() == 7 + 36 + 1);
        CHECK (withName.size() == 7 + 36 + 10 + 1);
        CHECK (noName[2] == 0x35 && noName[3] == 3 && noName[4] == 0x23 && noName[5] == 0x20 && noName[6] == 0x01);
        auto m = AlphaJunoProtocol::decode (withName);
        CHECK (m.type == DecodedMessage::Type::AllParameters && m.hasName);
        CHECK (m.patch == p);
        auto m2 = AlphaJunoProtocol::decode (noName);
        CHECK (! m2.hasName && m2.patch.values == p.values);
    }
}

TEST (bulkDump)
{
    std::mt19937 rng (3);
    std::vector<Patch> bank;
    for (int i = 0; i < 64; ++i) bank.push_back (randomPatch (rng));
    auto msgs = AlphaJunoProtocol::buildBulkBank (0, bank);
    CHECK (msgs.size() == 16);
    for (int i = 0; i < 16; ++i)
    {
        const auto& m = msgs[(size_t) i];
        CHECK (m.size() == 9 + 256 + 1);
        CHECK (m[2] == 0x37 && m[7] == 0x00 && m[8] == i * 4);
        for (size_t k = 9; k + 1 < m.size(); ++k) CHECK (m[k] <= 0x0f);
        auto d = AlphaJunoProtocol::decode (m);
        CHECK (d.type == DecodedMessage::Type::BulkDump && d.program == i * 4 && d.tones.size() == 4);
        for (int t = 0; t < 4; ++t) CHECK (d.tones[(size_t) t] == bank[(size_t) (i * 4 + t)]);
    }
    // nibble order: least significant first
    Bytes nib;
    ToneData td {};
    td[0] = 0xA5;
    AlphaJunoProtocol::appendNibbles (nib, td);
    CHECK (nib[0] == 0x05 && nib[1] == 0x0A);
}

TEST (datChecksum)
{
    std::array<Patch, 4> four { Patch::initPatch(), Patch::initPatch(), Patch::initPatch(), Patch::initPatch() };
    four[1].set (VCF_CUTOFF, 33);
    auto m = AlphaJunoProtocol::buildDAT (0, four);
    CHECK (m.size() == 5 + 256 + 1 + 1);
    unsigned sum = 0;
    for (size_t i = 5; i + 1 < m.size(); ++i) sum += m[i];
    CHECK ((sum & 0x7f) == 0);
    auto d = AlphaJunoProtocol::decode (m);
    CHECK (d.type == DecodedMessage::Type::HandshakeDAT && d.checksumOk && d.tones[1].get (VCF_CUTOFF) == 33);
    m[20] ^= 0x01;
    CHECK (! AlphaJunoProtocol::decode (m).checksumOk);
}

TEST (handshakeReceive)
{
    std::mt19937 rng (4);
    std::vector<Patch> bank;
    for (int i = 0; i < 64; ++i) bank.push_back (randomPatch (rng));
    HandshakeSession s (0);
    auto r = s.handle (AlphaJunoProtocol::decode (AlphaJunoProtocol::buildHandshake (sysex::WSF, 0)));
    CHECK (r.size() == 1 && r[0][2] == sysex::ACK);
    for (int blk = 0; blk < 16; ++blk)
    {
        std::array<Patch, 4> four;
        for (int i = 0; i < 4; ++i) four[(size_t) i] = bank[(size_t) (blk * 4 + i)];
        r = s.handle (AlphaJunoProtocol::decode (AlphaJunoProtocol::buildDAT (0, four)));
        CHECK (r.size() == 1 && r[0][2] == sysex::ACK);
    }
    r = s.handle (AlphaJunoProtocol::decode (AlphaJunoProtocol::buildHandshake (sysex::EOF_, 0)));
    CHECK (r.size() == 1 && r[0][2] == sysex::ACK);
    CHECK (s.state() == HandshakeSession::State::Done);
    CHECK (s.receivedTones() == bank);
}

TEST (handshakeSend)
{
    std::vector<Patch> bank (64, Patch::initPatch());
    bank[63].name = "LAST TONE ";
    HandshakeSession s (0);
    s.setBankToSend (bank);
    auto r = s.handle (AlphaJunoProtocol::decode (AlphaJunoProtocol::buildHandshake (sysex::RQF, 0)));
    CHECK (r.size() == 1 && r[0][2] == sysex::WSF);
    std::vector<Patch> got;
    const auto ack = AlphaJunoProtocol::decode (AlphaJunoProtocol::buildHandshake (sysex::ACK, 0));
    for (int i = 0; i < 16; ++i)
    {
        r = s.handle (ack);
        CHECK (r.size() == 1 && r[0][2] == sysex::DAT);
        auto d = AlphaJunoProtocol::decode (r[0]);
        CHECK (d.checksumOk);
        got.insert (got.end(), d.tones.begin(), d.tones.end());
    }
    r = s.handle (ack);
    CHECK (r.size() == 1 && r[0][2] == sysex::EOF_);
    r = s.handle (ack);
    CHECK (s.state() == HandshakeSession::State::Done);
    CHECK (got == bank);
}

TEST (handshakeTimeoutAndReject)
{
    HandshakeSession s (0);
    s.tick (0);
    s.handle (AlphaJunoProtocol::decode (AlphaJunoProtocol::buildHandshake (sysex::WSF, 0)));
    auto r = s.tick (5000);
    CHECK (s.state() == HandshakeSession::State::Failed && r.size() == 1 && r[0][2] == sysex::RJC);
    HandshakeSession s2 (0);
    r = s2.handle (AlphaJunoProtocol::decode (AlphaJunoProtocol::buildHandshake (sysex::RQF, 0)));
    CHECK (r.size() == 1 && r[0][2] == sysex::RJC);   // nothing to send
}

TEST (channelMessages)
{
    CHECK ((AlphaJunoProtocol::programChange (2, 70) == Bytes { 0xC2, 70 }));
    CHECK ((AlphaJunoProtocol::portamento (0, true) == Bytes { 0xB0, 65, 127 }));
    CHECK ((AlphaJunoProtocol::allNotesOff (15) == Bytes { 0xBF, 123, 0 }));
    CHECK ((AlphaJunoProtocol::pitchBend (0, 8192) == Bytes { 0xE0, 0x00, 0x40 }));
}

TEST (syxImportExport)
{
    std::mt19937 rng (5);
    std::vector<Preset> presets;
    for (int i = 0; i < 5; ++i) { Preset p; p.patch = randomPatch (rng); presets.push_back (p); }
    auto apr = syx::exportAsAPR (presets, 0);
    std::vector<Patch> bank (64, Patch::initPatch());
    auto bulk = syx::exportAsBulkBank (bank, 0);
    Bytes file = apr;
    file.push_back (0xF8);                    // stray real-time byte
    file.insert (file.end(), bulk.begin(), bulk.end());
    std::string report;
    auto tones = syx::importTones (file, &report);
    CHECK (tones.size() == 5 + 64);
    for (int i = 0; i < 5; ++i) CHECK (tones[(size_t) i].patch == presets[(size_t) i].patch);
    CHECK (! tones[0].originalSysex.empty());
    CHECK (syx::fromHex (syx::toHex ({ 0xF0, 0x41, 0x7F })) == (Bytes { 0xF0, 0x41, 0x7F }));
}

TEST (presetJsonAndLibrary)
{
    std::mt19937 rng (6);
    Preset p;
    p.id = Preset::newId();
    p.patch = randomPatch (rng);
    p.category = "Pad";
    p.tags = { "warm", "slow" };
    p.favorite = true;
    p.originalSysex = AlphaJunoProtocol::buildAPR (0, p.patch, true);
    auto text = p.toJson().dump();
    auto q = Preset::fromJson (json::Value::parse (text));
    CHECK (q.patch == p.patch && q.category == "Pad" && q.tags == p.tags && q.favorite && q.originalSysex == p.originalSysex);

    PresetLibrary lib;
    lib.loadFactoryPresets (makeFactoryPresets());
    CHECK (lib.factoryBank().size() == 500 && lib.userBank().size() == 1000);
    CHECK (lib.factoryBank()[0].has_value() && lib.factoryBank()[0]->factory);
    CHECK (! lib.remove (PresetLibrary::Bank::Factory, 0));
    const int slot = lib.saveToUser (p);
    CHECK (slot == 0);
    CHECK (lib.duplicate (PresetLibrary::Bank::User, slot) == 1);
    CHECK (lib.rename (PresetLibrary::Bank::User, 1, "Copy Pad"));
    PresetLibrary::Query qy; qy.text = "copy";
    auto res = lib.search (qy);
    CHECK (res.size() == 1 && res[0].slot == 1);
    qy = {}; qy.category = "Pad"; qy.bank = PresetLibrary::Bank::User;
    CHECK (lib.search (qy).size() == 2);
    qy = {}; qy.favoritesOnly = true;
    CHECK (lib.search (qy).size() == 1);  // duplicates are not favourites
    lib.markUsed (PresetLibrary::Bank::User, 0, 1000);
    CHECK (lib.recentlyUsed().size() == 1);

    auto dir = std::filesystem::temp_directory_path() / "aj_test_lib";
    std::filesystem::remove_all (dir);
    CHECK (lib.saveUserLibrary (dir / "UserLibrary.json"));
    PresetLibrary lib2;
    lib2.loadFactoryPresets (makeFactoryPresets());
    CHECK (lib2.loadUserLibrary (dir / "UserLibrary.json"));
    CHECK (lib2.get (PresetLibrary::Bank::User, 0) && lib2.get (PresetLibrary::Bank::User, 0)->patch == p.patch);
    CHECK (PresetLibrary::exportPresetFile (p, dir / "files" / "one.ajpreset"));
    CHECK (lib2.scanPresetFolder (dir / "files") == 1);
    std::filesystem::remove_all (dir);
}

TEST (factoryBankComplete)
{
    auto a = makeFactoryPresets();
    auto b = makeFactoryPresets();
    CHECK (a.size() == (size_t) PresetLibrary::kFactorySlots);
    std::map<std::string, int> names, ids;
    for (size_t i = 0; i < a.size(); ++i)
    {
        const auto& p = a[i];
        CHECK (p.factory);
        CHECK (p.patch == b[i].patch);                       // deterministic
        CHECK (p.patch.name.size() == (size_t) kToneNameLength);
        CHECK (sanitiseToneName (p.patch.name) == p.patch.name);
        names[p.patch.name]++;
        ids[p.id]++;
        for (int id = 0; id < NUM_TONE_PARAMS; ++id)
            CHECK (p.patch.get (id) >= paramDef (id).minValue && p.patch.get (id) <= paramDef (id).maxValue);
        CHECK (p.patch.get (VCA_LEVEL) >= 70);
        auto m = AlphaJunoProtocol::decode (AlphaJunoProtocol::buildAPR (0, p.patch, true));
        CHECK (m.patch == p.patch);
    }
    for (auto& [n, c] : names) CHECK (c == 1);
    for (auto& [n, c] : ids) CHECK (c == 1);
}

TEST (mks50Levels)
{
    // MKS-50 patch APR (level 2) and chord memory BLD (level 3): recognised, not decoded as tones
    Bytes patchApr { 0xF0, 0x41, 0x35, 0x00, 0x23, 0x30, 0x01, 0x00, 0x00, 0xF7 };
    auto m = AlphaJunoProtocol::decode (patchApr);
    CHECK (m.type == DecodedMessage::Type::Mks50PatchOrChord && m.level == 2);
    Bytes chordBld { 0xF0, 0x41, 0x37, 0x00, 0x23, 0x40, 0x01, 0x00, 0x00, 0xF7 };
    m = AlphaJunoProtocol::decode (chordBld);
    CHECK (m.type == DecodedMessage::Type::Mks50PatchOrChord && m.level == 3);
    CHECK ((AlphaJunoProtocol::monoOn (2) == Bytes { 0xB2, 126, 1 }));
}

TEST (randomizerRanges)
{
    Randomizer r (7);
    Patch base = Patch::initPatch();
    r.setLocked (VCF_CUTOFF, true);
    for (int i = 0; i < 3000; ++i)
    {
        auto in = (Randomizer::Intensity) (i % 4);
        auto tg = (Randomizer::Target) (i % 7);
        auto p = r.randomize (base, tg, in);
        for (int id = 0; id < NUM_TONE_PARAMS; ++id)
        {
            auto& d = paramDef (id);
            CHECK (p.get (id) >= d.minValue && p.get (id) <= d.maxValue);
            if (! Randomizer::paramInTarget (id, tg)) CHECK (p.get (id) == base.get (id));
        }
        CHECK (p.get (VCF_CUTOFF) == base.get (VCF_CUTOFF));
        CHECK (p.name == base.name);
    }
}

TEST (undoRedo)
{
    UndoHistory h;
    Patch a = Patch::initPatch(), b = a, c = a;
    b.set (VCF_CUTOFF, 10);
    c.set (VCF_CUTOFF, 20);
    h.push (a, "cutoff", "drag-cutoff");
    h.push (b, "cutoff", "drag-cutoff");      // same gesture: coalesced
    auto u = h.undo (c);
    CHECK (u && *u == a);
    CHECK (! h.canUndo() && h.canRedo());
    auto r = h.redo (a);
    CHECK (r && *r == c);
}

TEST (abCompare)
{
    ABCompare ab;
    Patch x = Patch::initPatch(); x.set (VCF_CUTOFF, 5);
    ab.storeActive (x);
    ab.copyAtoB();
    CHECK (! ab.differs());
    auto& bp = ab.select (ABCompare::Slot::B);
    CHECK (bp == x);
    Patch y = x; y.set (VCF_CUTOFF, 90);
    ab.snapshot();
    ab.storeActive (y);
    CHECK (ab.differs());
    ab.restore();
    CHECK (! ab.differs());
}

TEST (jsonParser)
{
    std::string err;
    auto v = json::Value::parse (R"({"a":[1,2.5,"x\n\u00e9"],"b":{"c":true,"d":null}})", &err);
    CHECK (err.empty());
    CHECK (v.get ("a").size() == 3 && v.get ("a")[1].asNumber() == 2.5);
    CHECK (v.get ("b").get ("c").asBool());
    auto again = json::Value::parse (v.dump(), &err);
    CHECK (again.dump() == v.dump());
    json::Value::parse ("{bad", &err);
    CHECK (! err.empty());
}

// ---------------------------------------------------------------------------------------
// Arpeggiator
namespace
{
    using namespace ajarp;
    struct Ev { int64_t t; int status; int note; int vel; };

    struct Rig
    {
        AlphaJunoArpeggiator arp;
        MidiOutBuffer out;
        double sr = 48000;
        int block = 512;
        int64_t now = 0;
        double ppq = 0;
        bool playing = true;
        std::vector<Ev> events;
        std::vector<MidiOut> pendingIn;

        Rig() { arp.prepare (sr, block); }
        void note (int n, int v) { pendingIn.push_back (v > 0 ? MidiOut::noteOn (0, 0, n, v) : MidiOut::noteOff (0, 0, n)); }
        void run (int blocks, double bpm = 120)
        {
            for (int b = 0; b < blocks; ++b)
            {
                TransportInfo t; t.playing = playing; t.hasPosition = true; t.ppq = ppq; t.bpm = bpm;
                out.clear();
                arp.process (pendingIn.data(), (int) pendingIn.size(), block, t, out);
                pendingIn.clear();
                for (int i = 0; i < out.count; ++i)
                {
                    auto& m = out.events[i];
                    events.push_back ({ now + m.sampleOffset, m.data[0] & 0xf0, m.data[1], m.data[2] });
                }
                now += block;
                if (playing) ppq += block / (sr * 60.0 / bpm);
            }
        }
        std::vector<Ev> ons() const { std::vector<Ev> r; for (auto& e : events) if (e.status == 0x90) r.push_back (e); return r; }
        bool balanced() const
        {
            std::map<int, int> c;
            for (auto& e : events)
            {
                if (e.status == 0x90) c[e.note]++;
                if (e.status == 0x80) c[e.note] = std::max (0, c[e.note] - 1);
            }
            for (auto& [n, k] : c) if (k) return false;
            return true;
        }
    };

    Settings basic (Mode m)
    {
        Settings s;
        s.enabled = true; s.mode = m; s.division = Division::D1_16; s.clock = ClockSource::Host; s.gate = 0.5f;
        return s;
    }
}

TEST (arpUpTimingAndOrder)
{
    Rig r;
    r.arp.setSettings (basic (Mode::Up));
    r.note (60, 100); r.note (64, 100); r.note (67, 100);
    r.run (100);
    auto on = r.ons();
    CHECK (on.size() >= 8);
    const int expect[] = { 60, 64, 67, 60, 64, 67 };
    for (int i = 0; i < 6 && i < (int) on.size(); ++i) CHECK (on[(size_t) i].note == expect[i]);
    // 1/16 at 120 bpm, 48 kHz = 6000 samples per step
    for (size_t i = 1; i < on.size(); ++i) CHECK (on[i].t - on[i - 1].t == 6000);
    CHECK (on[0].t == 0);
}

TEST (arpNoStuckNotesOnStop)
{
    Rig r;
    auto s = basic (Mode::UpDown);
    s.gate = 1.8f;
    r.arp.setSettings (s);
    r.note (60, 90); r.note (63, 90); r.note (67, 90); r.note (70, 90);
    r.run (57);
    r.playing = false;
    r.run (4);
    CHECK (r.balanced());
    const size_t n = r.events.size();
    r.run (20);                                  // nothing more while stopped
    bool anyOn = false;
    for (size_t i = n; i < r.events.size(); ++i) if (r.events[i].status == 0x90) anyOn = true;
    CHECK (! anyOn);
}

TEST (arpUpDownSequence)
{
    Rig r;
    r.arp.setSettings (basic (Mode::UpDown));
    r.note (60, 100); r.note (64, 100); r.note (67, 100); r.note (72, 100);
    r.run (120);
    auto on = r.ons();
    const int expect[] = { 60, 64, 67, 72, 67, 64, 60, 64, 67, 72 };
    for (int i = 0; i < 10 && i < (int) on.size(); ++i) CHECK (on[(size_t) i].note == expect[i]);
}

TEST (arpOctavesAndLatch)
{
    Rig r;
    auto s = basic (Mode::Up);
    s.octaves = 2;
    s.latch = true;
    r.arp.setSettings (s);
    r.note (60, 100); r.note (64, 100);
    r.run (2);
    r.note (60, 0); r.note (64, 0);             // released, latch keeps them
    r.run (60);
    auto on = r.ons();
    const int expect[] = { 60, 64, 72, 76, 60, 64 };
    for (int i = 0; i < 6 && i < (int) on.size(); ++i) CHECK (on[(size_t) i].note == expect[i]);
    // new chord replaces the latched one
    r.events.clear();
    r.note (50, 100);
    r.run (40);
    for (auto& e : r.ons()) CHECK (e.note == 50 || e.note == 62);
}

TEST (arpSwingAndRatchet)
{
    Rig r;
    auto s = basic (Mode::NoteRepeat);
    s.swing = 0.75f;
    r.arp.setSettings (s);
    r.note (60, 100);
    r.run (80);
    auto on = r.ons();
    CHECK (on.size() > 4);
    CHECK (on[1].t - on[0].t == 9000);           // odd step pushed by 50% of a step
    CHECK (on[2].t - on[0].t == 12000);

    Rig r2;
    auto s2 = basic (Mode::CustomPattern);
    s2.patternLength = 1;
    Pattern p; p.length = 1; p.steps[0].ratchet = 3; p.steps[0].note = 0;
    r2.arp.setSettings (s2);
    r2.arp.setPattern (p);
    r2.note (48, 100);
    r2.run (11);                                 // 5632 samples, < one step
    CHECK (r2.ons().size() == 3);
}

TEST (arpChordAndCustom)
{
    Rig r;
    r.arp.setSettings (basic (Mode::Chord));
    r.note (60, 100); r.note (63, 100); r.note (67, 100);
    r.run (12);
    auto on = r.ons();
    CHECK (on.size() == 6);                      // steps at 0 and 6000 samples
    CHECK (on[0].t == on[1].t && on[1].t == on[2].t);

    Rig r2;
    auto s = basic (Mode::CustomPattern);
    s.patternLength = 4;
    Pattern p; p.length = 4;
    p.steps[0].note = 0; p.steps[1].note = 7; p.steps[2].on = false; p.steps[3].note = 12;
    r2.arp.setSettings (s);
    r2.arp.setPattern (p);
    r2.note (40, 100);
    r2.run (100);
    auto o = r2.ons();
    CHECK (o.size() >= 3 && o[0].note == 40 && o[1].note == 47 && o[2].note == 52);
    CHECK (o[2].t - o[1].t == 12000);            // rest on step 3
}

TEST (arpLoopJumpFlushes)
{
    Rig r;
    auto s = basic (Mode::Up);
    s.gate = 2.0f;
    r.arp.setSettings (s);
    r.note (60, 100); r.note (64, 100);
    r.run (30);
    r.ppq = 0.0;                                 // host loops back
    r.run (30);
    r.playing = false;
    r.run (2);
    CHECK (r.balanced());
}

TEST (arpPassThroughWhenDisabled)
{
    Rig r;
    Settings s; s.enabled = false; s.outputChannel = 3;
    r.arp.setSettings (s);
    r.note (60, 100);
    r.run (1);
    CHECK (r.events.size() == 1 && r.events[0].status == 0x90);
}

TEST (arpInternalClock)
{
    Rig r;
    auto s = basic (Mode::Up);
    s.clock = ClockSource::Internal;
    s.internalBpm = 60.0;                        // 1/16 = 12000 samples
    r.arp.setSettings (s);
    r.playing = false;                           // host stopped, internal clock still runs
    r.note (60, 100);
    r.run (60);
    auto on = r.ons();
    CHECK (on.size() >= 2 && on[1].t - on[0].t == 12000);
}

TEST (factoryPatterns)
{
    auto pats = makeFactoryPatterns();
    CHECK (pats.size() == 100);
    std::map<std::string, int> perCat;
    for (auto& p : pats) perCat[p.category]++;
    CHECK (perCat.size() == 10);
    for (auto& [c, n] : perCat) CHECK (n == 10);
    for (auto& p : pats)
    {
        auto q = patternFromJson (aj::json::Value::parse (patternToJson (p).dump()));
        CHECK (q.name == p.name && q.length == p.length && q.steps == p.steps && q.mode == p.mode);
    }
    Pattern x = pats[20];
    auto y = x; y.rotate (3); y.rotate (-3);
    CHECK (y.steps == x.steps);
    y.reverse(); y.reverse();
    CHECK (y.steps == x.steps);
    auto st = settingsFromJson (settingsToJson (basic (Mode::Random)));
    CHECK (st.mode == Mode::Random && st.enabled);
}

TEST (tapTempoAndClock)
{
    TapTempo t;
    CHECK (t.tap (0.0) == 0.0);
    t.tap (0.5);
    CHECK (std::abs (t.tap (1.0) - 120.0) < 0.01);
    MidiClockTracker c;
    c.onStart (0.0);
    for (int i = 1; i <= 96; ++i) c.onTick (i * (0.5 / 24));   // 120 bpm
    CHECK (std::abs (c.bpm() - 120.0) < 1.0);
    CHECK (std::abs (c.ppqAt (2.0) - 4.0) < 0.05);
}

int main()
{
    for (auto& t : registry())
    {
        const int before = failures;
        t.fn();
        std::printf ("%s %s\n", failures == before ? "[ OK ]" : "[FAIL]", t.name);
    }
    std::printf ("\n%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
