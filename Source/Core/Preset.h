// Preset format (.ajpreset, JSON) and SysEx file import/export (.syx).
// See PRESET_FORMAT.md.
#pragma once

#include "AlphaJunoProtocol.h"
#include "Json.h"
#include <cstdint>
#include <string>
#include <vector>

namespace aj
{

enum class InstrumentModel { AlphaJuno1, AlphaJuno2, MKS50 };
const char* modelName (InstrumentModel m);
InstrumentModel modelFromName (const std::string& s);

struct Preset
{
    std::string id;                 // unique id (random hex)
    Patch patch;
    InstrumentModel model = InstrumentModel::AlphaJuno2;
    std::string category = "Other";
    std::vector<std::string> tags;
    bool favorite = false;
    bool factory = false;
    std::string author;
    std::string notes;
    std::string created;            // ISO-8601 UTC
    std::string modified;
    int64_t lastUsed = 0;           // seconds since epoch, 0 = never
    Bytes originalSysex;            // raw message the patch came from, if any

    json::Value toJson() const;
    static Preset fromJson (const json::Value& v);

    static std::string newId();
    static std::string nowIso();
};

const std::vector<std::string>& defaultCategories();

namespace syx
{
    /** Split a byte stream (a .syx file) into individual F0..F7 messages. */
    std::vector<Bytes> splitMessages (const Bytes& data);

    /** Extract every tone found in APR, BLD or DAT messages. Each result keeps its raw message. */
    std::vector<Preset> importTones (const Bytes& data, std::string* report = nullptr);

    /** One APR (with name) per preset — readable by other editors, sendable one tone at a time. */
    Bytes exportAsAPR (const std::vector<Preset>& presets, int channel);

    /** 64-tone bank as 16 BLD messages, the format produced by the hardware's Bulk Dump. */
    Bytes exportAsBulkBank (const std::vector<Patch>& tones64, int channel);

    std::string toHex (const Bytes& b);
    Bytes fromHex (const std::string& s);
}

} // namespace aj
