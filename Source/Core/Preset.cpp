#include "Preset.h"
#include <chrono>
#include <cstdio>
#include <ctime>
#include <random>

namespace aj
{

const char* modelName (InstrumentModel m)
{
    switch (m)
    {
        case InstrumentModel::AlphaJuno1: return "Roland Alpha Juno 1";
        case InstrumentModel::AlphaJuno2: return "Roland Alpha Juno 2";
        case InstrumentModel::MKS50:      return "Roland MKS-50";
    }
    return "";
}

InstrumentModel modelFromName (const std::string& s)
{
    if (s.find ("MKS") != std::string::npos) return InstrumentModel::MKS50;
    if (s.find ("Juno 1") != std::string::npos) return InstrumentModel::AlphaJuno1;
    return InstrumentModel::AlphaJuno2;
}

const std::vector<std::string>& defaultCategories()
{
    static const std::vector<std::string> c { "Bass", "Synth Bass", "Analog Lead", "Pad", "Strings", "Brass",
                                              "Organ", "Electric Piano", "Pluck", "FX", "Experimental", "Other" };
    return c;
}

std::string Preset::newId()
{
    static std::mt19937_64 rng { std::random_device{}() ^ (uint64_t) std::chrono::steady_clock::now().time_since_epoch().count() };
    char b[20];
    std::snprintf (b, sizeof (b), "%016llx", (unsigned long long) rng());
    return b;
}

std::string Preset::nowIso()
{
    std::time_t t = std::time (nullptr);
    std::tm tm {};
#if defined(_WIN32)
    gmtime_s (&tm, &t);
#else
    gmtime_r (&t, &tm);
#endif
    char b[32];
    std::strftime (b, sizeof (b), "%Y-%m-%dT%H:%M:%SZ", &tm);
    return b;
}

json::Value Preset::toJson() const
{
    auto v = json::Value::object();
    v["format"] = "AlphaJunoEditor.preset";
    v["version"] = 1;
    v["id"] = id;
    v["name"] = patch.name;
    v["model"] = modelName (model);
    v["category"] = category;
    auto t = json::Value::array();
    for (auto& s : tags) t.push (s);
    v["tags"] = t;
    v["favorite"] = favorite;
    v["factory"] = factory;
    v["author"] = author;
    v["notes"] = notes;
    v["created"] = created;
    v["modified"] = modified;
    v["lastUsed"] = (double) lastUsed;
    auto params = json::Value::object();
    for (auto& d : toneParams())
        params[d.key] = patch.get (d.id);
    v["parameters"] = params;
    if (! originalSysex.empty())
        v["originalSysex"] = syx::toHex (originalSysex);
    return v;
}

Preset Preset::fromJson (const json::Value& v)
{
    Preset p;
    p.patch = Patch::initPatch();
    p.id = v.get ("id").asString (newId());
    p.patch.name = sanitiseToneName (v.get ("name").asString ("INIT TONE"));
    p.model = modelFromName (v.get ("model").asString());
    p.category = v.get ("category").asString ("Other");
    const auto& t = v.get ("tags");
    for (size_t i = 0; i < t.size(); ++i) p.tags.push_back (t[i].asString());
    p.favorite = v.get ("favorite").asBool();
    p.factory = v.get ("factory").asBool();
    p.author = v.get ("author").asString();
    p.notes = v.get ("notes").asString();
    p.created = v.get ("created").asString (nowIso());
    p.modified = v.get ("modified").asString (p.created);
    p.lastUsed = (int64_t) v.get ("lastUsed").asNumber();
    const auto& params = v.get ("parameters");
    for (auto& d : toneParams())
        if (params.has (d.key))
            p.patch.set (d.id, params.get (d.key).asInt());
    p.originalSysex = syx::fromHex (v.get ("originalSysex").asString());
    return p;
}

// --------------------------------------------------------------------------------------
namespace syx
{

std::vector<Bytes> splitMessages (const Bytes& data)
{
    std::vector<Bytes> out;
    Bytes cur;
    bool in = false;
    for (auto b : data)
    {
        if (b == sysex::kStart) { cur.clear(); cur.push_back (b); in = true; continue; }
        if (! in) continue;
        if (b & 0x80 && b != sysex::kEnd)
        {
            if (b >= 0xF8) continue;      // real-time bytes may be interleaved
            in = false;                   // any other status aborts the message
            continue;
        }
        cur.push_back (b);
        if (b == sysex::kEnd) { out.push_back (cur); in = false; }
    }
    return out;
}

std::vector<Preset> importTones (const Bytes& data, std::string* report)
{
    std::vector<Preset> out;
    int apr = 0, bld = 0, dat = 0, bad = 0, skipped = 0;
    for (auto& msg : splitMessages (data))
    {
        auto m = AlphaJunoProtocol::decode (msg);
        using T = DecodedMessage::Type;
        auto add = [&] (const Patch& patch)
        {
            Preset p;
            p.id = Preset::newId();
            p.patch = patch;
            p.created = p.modified = Preset::nowIso();
            p.originalSysex = msg;
            out.push_back (p);
        };
        if (m.type == T::AllParameters)        { add (m.patch); ++apr; }
        else if (m.type == T::BulkDump)        { for (auto& t : m.tones) add (t); ++bld; }
        else if (m.type == T::HandshakeDAT)    { if (m.checksumOk) { for (auto& t : m.tones) add (t); ++dat; } else ++bad; }
        else                                   ++skipped;
    }
    if (report)
        *report = std::to_string (out.size()) + " tones (" + std::to_string (apr) + " APR, " + std::to_string (bld)
                + " BLD, " + std::to_string (dat) + " DAT messages, " + std::to_string (bad) + " bad checksums, "
                + std::to_string (skipped) + " other messages skipped)";
    return out;
}

Bytes exportAsAPR (const std::vector<Preset>& presets, int channel)
{
    Bytes out;
    for (auto& p : presets)
    {
        auto m = AlphaJunoProtocol::buildAPR (channel, p.patch, true);
        out.insert (out.end(), m.begin(), m.end());
    }
    return out;
}

Bytes exportAsBulkBank (const std::vector<Patch>& tones64, int channel)
{
    Bytes out;
    for (auto& m : AlphaJunoProtocol::buildBulkBank (channel, tones64))
        out.insert (out.end(), m.begin(), m.end());
    return out;
}

std::string toHex (const Bytes& b)
{
    static const char* h = "0123456789ABCDEF";
    std::string s;
    for (size_t i = 0; i < b.size(); ++i)
    {
        if (i) s += ' ';
        s += h[b[i] >> 4];
        s += h[b[i] & 15];
    }
    return s;
}

Bytes fromHex (const std::string& s)
{
    Bytes b;
    int hi = -1;
    for (char c : s)
    {
        int v = (c >= '0' && c <= '9') ? c - '0' : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1;
        if (v < 0) continue;
        if (hi < 0) hi = v; else { b.push_back ((uint8_t) (hi << 4 | v)); hi = -1; }
    }
    return b;
}

} // namespace syx
} // namespace aj
