#include "AlphaJunoProtocol.h"
#include <algorithm>
#include <cstdio>

namespace aj
{
using namespace sysex;

namespace
{
    uint8_t ch (int channel) { return (uint8_t) (std::clamp (channel, 0, 15)); }
    uint8_t d7 (int v)       { return (uint8_t) (std::clamp (v, 0, 127)); }

    Bytes header (uint8_t opcode, int channel)
    {
        return { kStart, kRolandId, opcode, ch (channel), kFormatJU };
    }
}

// --------------------------------------------------------------------------------------
Bytes AlphaJunoProtocol::buildIPR (int channel, int paramId, int panelValue)
{
    return buildIPR (channel, { { paramId, panelValue } });
}

Bytes AlphaJunoProtocol::buildIPR (int channel, const std::vector<std::pair<int, int>>& params)
{
    auto b = header (IPR, channel);
    b.push_back (kLevel);
    b.push_back (kGroup);
    for (auto& [id, value] : params)
    {
        if (id < 0 || id >= NUM_TONE_PARAMS)
            continue;
        b.push_back ((uint8_t) id);
        b.push_back (toMidiValue (id, value));
    }
    b.push_back (kEnd);
    return b;
}

Bytes AlphaJunoProtocol::buildAPR (int channel, const Patch& p, bool withName)
{
    auto b = header (APR, channel);
    b.push_back (kLevel);
    b.push_back (kGroup);
    for (int id = 0; id < NUM_TONE_PARAMS; ++id)
        b.push_back (toMidiValue (id, p.get (id)));
    if (withName)
    {
        const auto nm = sanitiseToneName (p.name);
        for (char c : nm)
            b.push_back ((uint8_t) toneCodeFromChar (c));
    }
    b.push_back (kEnd);
    return b;
}

void AlphaJunoProtocol::appendNibbles (Bytes& out, const ToneData& d)
{
    for (auto byte : d)
    {
        out.push_back ((uint8_t) (byte & 0x0f));
        out.push_back ((uint8_t) (byte >> 4));
    }
}

ToneData AlphaJunoProtocol::readNibbles (const uint8_t* src)
{
    ToneData d {};
    for (int i = 0; i < kToneDataBytes; ++i)
        d[(size_t) i] = (uint8_t) ((src[2 * i] & 0x0f) | ((src[2 * i + 1] & 0x0f) << 4));
    return d;
}

Bytes AlphaJunoProtocol::buildBulkBlock (int channel, int firstTone, const std::array<Patch, 4>& tones)
{
    auto b = header (BLD, channel);
    b.push_back (kLevel);
    b.push_back (kGroup);
    b.push_back (0x00);                                       // extension of program #
    b.push_back ((uint8_t) (std::clamp (firstTone, 0, 60) & 0x3c)); // n*4
    for (auto& t : tones)
        appendNibbles (b, t.toToneData());
    b.push_back (kEnd);
    return b;
}

std::vector<Bytes> AlphaJunoProtocol::buildBulkBank (int channel, const std::vector<Patch>& tones64)
{
    std::vector<Bytes> out;
    for (int blk = 0; blk < kBlocksPerBank; ++blk)
    {
        std::array<Patch, 4> four;
        for (int i = 0; i < 4; ++i)
        {
            const size_t idx = (size_t) (blk * 4 + i);
            four[(size_t) i] = idx < tones64.size() ? tones64[idx] : Patch::initPatch();
        }
        out.push_back (buildBulkBlock (channel, blk * 4, four));
    }
    return out;
}

Bytes AlphaJunoProtocol::buildHandshake (uint8_t opcode, int channel)
{
    auto b = header (opcode, channel);
    b.push_back (kEnd);
    return b;
}

uint8_t AlphaJunoProtocol::checksum (const uint8_t* data, size_t size)
{
    unsigned sum = 0;
    for (size_t i = 0; i < size; ++i)
        sum += data[i];
    return (uint8_t) ((128 - (sum & 0x7f)) & 0x7f);
}

Bytes AlphaJunoProtocol::buildDAT (int channel, const std::array<Patch, 4>& tones)
{
    auto b = header (DAT, channel);
    const size_t start = b.size();
    for (auto& t : tones)
        appendNibbles (b, t.toToneData());
    b.push_back (checksum (b.data() + start, b.size() - start));
    b.push_back (kEnd);
    return b;
}

// --------------------------------------------------------------------------------------
Bytes AlphaJunoProtocol::programChange (int channel, int program)
{
    return { (uint8_t) (0xC0 | ch (channel)), d7 (program) };
}

Bytes AlphaJunoProtocol::controlChange (int channel, int cc, int value)
{
    return { (uint8_t) (0xB0 | ch (channel)), d7 (cc), d7 (value) };
}

Bytes AlphaJunoProtocol::channelAftertouch (int channel, int v)
{
    return { (uint8_t) (0xD0 | ch (channel)), d7 (v) };
}

Bytes AlphaJunoProtocol::pitchBend (int channel, int value14)
{
    value14 = std::clamp (value14, 0, 16383);
    return { (uint8_t) (0xE0 | ch (channel)), (uint8_t) (value14 & 0x7f), (uint8_t) (value14 >> 7) };
}

Bytes AlphaJunoProtocol::noteOn (int channel, int note, int velocity)
{
    return { (uint8_t) (0x90 | ch (channel)), d7 (note), (uint8_t) std::clamp (velocity, 1, 127) };
}

Bytes AlphaJunoProtocol::noteOff (int channel, int note)
{
    // The JU-2 recognises Note On with velocity 0 and 1000nnnn as note off.
    return { (uint8_t) (0x80 | ch (channel)), d7 (note), 0 };
}

// --------------------------------------------------------------------------------------
bool AlphaJunoProtocol::isAlphaJunoSysEx (const uint8_t* data, size_t size)
{
    return size >= 6 && data[0] == kStart && data[1] == kRolandId
        && data[3] <= 0x0f && data[4] == kFormatJU && data[size - 1] == kEnd;
}

DecodedMessage AlphaJunoProtocol::decode (const uint8_t* data, size_t size)
{
    DecodedMessage m;
    if (! isAlphaJunoSysEx (data, size))
    {
        m.error = "Not a JU-1/JU-2 system exclusive message";
        return m;
    }

    const uint8_t op = data[2];
    m.channel = data[3] & 0x0f;
    m.opcode = op;
    const uint8_t* body = data + 5;
    const size_t bodySize = size - 6; // without header and F7

    // MKS-50 patch (level 2) and chord memory (level 3) data share the framing but are not tones
    if ((op == APR || op == IPR || op == BLD) && bodySize >= 1 && (body[0] == kLevelPatch || body[0] == kLevelChord))
    {
        m.type = DecodedMessage::Type::Mks50PatchOrChord;
        m.level = body[0] == kLevelPatch ? 2 : 3;
        return m;
    }

    auto needLevelGroup = [&]() -> bool
    {
        if (bodySize < 2 || body[0] != kLevel || body[1] != kGroup)
        {
            m.error = "Unexpected level/group bytes";
            return false;
        }
        return true;
    };

    switch (op)
    {
        case APR:
        {
            if (! needLevelGroup()) return m;
            const size_t n = bodySize - 2;
            if (n != (size_t) NUM_TONE_PARAMS && n != (size_t) NUM_TONE_PARAMS + kToneNameLength)
            {
                m.error = "APR has unexpected length";
                return m;
            }
            m.type = DecodedMessage::Type::AllParameters;
            m.patch = Patch::initPatch();
            for (int id = 0; id < NUM_TONE_PARAMS; ++id)
                m.patch.set (id, fromMidiValue (id, body[2 + id]));
            if (n > (size_t) NUM_TONE_PARAMS)
            {
                m.hasName = true;
                std::string nm;
                for (int i = 0; i < kToneNameLength; ++i)
                    nm += toneCharFromCode (body[2 + NUM_TONE_PARAMS + i]);
                m.patch.name = nm;
            }
            return m;
        }

        case IPR:
        {
            if (! needLevelGroup()) return m;
            if ((bodySize - 2) % 2 != 0)
            {
                m.error = "IPR has odd length";
                return m;
            }
            m.type = DecodedMessage::Type::IndividualParameters;
            for (size_t i = 2; i + 1 < bodySize; i += 2)
            {
                const int id = body[i] & 0x7f;
                const int v  = body[i + 1] & 0x7f;
                if (id == kToneModifyParam)
                {
                    m.type = DecodedMessage::Type::ToneModify;
                    m.toneModifyCode = v;
                    continue;
                }
                if (id < NUM_TONE_PARAMS)
                    m.parameters.emplace_back (id, fromMidiValue (id, (uint8_t) v));
            }
            return m;
        }

        case BLD:
        {
            if (! needLevelGroup()) return m;
            if (bodySize < 4 || ((bodySize - 4) % (kToneDataBytes * 2)) != 0)
            {
                m.error = "Bulk dump has unexpected length";
                return m;
            }
            m.type = DecodedMessage::Type::BulkDump;
            m.program = body[3] & 0x3f;
            const size_t tones = (bodySize - 4) / (kToneDataBytes * 2);
            for (size_t t = 0; t < tones; ++t)
                m.tones.push_back (Patch::fromToneData (readNibbles (body + 4 + t * kToneDataBytes * 2)));
            return m;
        }

        case DAT:
        {
            if (bodySize < 1 || ((bodySize - 1) % (kToneDataBytes * 2)) != 0)
            {
                m.error = "DAT has unexpected length";
                return m;
            }
            m.type = DecodedMessage::Type::HandshakeDAT;
            unsigned sum = 0;
            for (size_t i = 0; i < bodySize; ++i) sum += body[i];
            m.checksumOk = (sum & 0x7f) == 0;
            const size_t tones = (bodySize - 1) / (kToneDataBytes * 2);
            for (size_t t = 0; t < tones; ++t)
                m.tones.push_back (Patch::fromToneData (readNibbles (body + t * kToneDataBytes * 2)));
            return m;
        }

        case WSF: m.type = DecodedMessage::Type::HandshakeWSF; return m;
        case RQF: m.type = DecodedMessage::Type::HandshakeRQF; return m;
        case ACK: m.type = DecodedMessage::Type::HandshakeACK; return m;
        case EOF_: m.type = DecodedMessage::Type::HandshakeEOF; return m;
        case ERR: m.type = DecodedMessage::Type::HandshakeERR; return m;
        case RJC: m.type = DecodedMessage::Type::HandshakeRJC; return m;
        default:
            m.error = "Unknown operation code";
            return m;
    }
}

std::string AlphaJunoProtocol::describe (const uint8_t* data, size_t size)
{
    if (size == 0) return {};
    char buf[160];
    const uint8_t status = data[0];

    if (status == kStart)
    {
        auto m = decode (data, size);
        using T = DecodedMessage::Type;
        switch (m.type)
        {
            case T::AllParameters:
                std::snprintf (buf, sizeof (buf), "SysEx APR ch%d%s%s", m.channel + 1,
                               m.hasName ? " \"" : "", m.hasName ? (m.patch.name + "\"").c_str() : "");
                return buf;
            case T::IndividualParameters:
            {
                std::string s = "SysEx IPR ch" + std::to_string (m.channel + 1);
                for (auto& [id, v] : m.parameters)
                    s += std::string (" ") + paramDef (id).lcd + "=" + formatValue (id, v);
                return s;
            }
            case T::ToneModify:   return "SysEx IPR Tone Modify code " + std::to_string (m.toneModifyCode);
            case T::BulkDump:     return "SysEx BLD tones " + std::to_string (m.program + 1) + "-" + std::to_string (m.program + (int) m.tones.size());
            case T::HandshakeDAT: return std::string ("SysEx DAT ") + std::to_string (m.tones.size()) + " tones, checksum " + (m.checksumOk ? "OK" : "ERROR");
            case T::HandshakeWSF: return "SysEx WSF (want to send file)";
            case T::HandshakeRQF: return "SysEx RQF (request file)";
            case T::HandshakeACK: return "SysEx ACK";
            case T::HandshakeEOF: return "SysEx EOF";
            case T::HandshakeERR: return "SysEx ERR";
            case T::HandshakeRJC: return "SysEx RJC";
            case T::Mks50PatchOrChord:
                return std::string ("SysEx MKS-50 ") + (m.level == 2 ? "PATCH" : "CHORD MEMORY")
                     + (m.opcode == APR ? " APR" : m.opcode == IPR ? " IPR" : " BLD") + " (not a tone - not edited)";
            case T::Unknown:      break;
        }
        std::snprintf (buf, sizeof (buf), "SysEx %zu bytes", size);
        return buf;
    }

    const int chn = (status & 0x0f) + 1;
    const int d1 = size > 1 ? data[1] : 0;
    const int d2 = size > 2 ? data[2] : 0;
    switch (status & 0xf0)
    {
        case 0x80: std::snprintf (buf, sizeof (buf), "Note Off  ch%d note %d", chn, d1); break;
        case 0x90: std::snprintf (buf, sizeof (buf), d2 ? "Note On   ch%d note %d vel %d" : "Note Off  ch%d note %d", chn, d1, d2); break;
        case 0xB0: std::snprintf (buf, sizeof (buf), "CC        ch%d #%d = %d", chn, d1, d2); break;
        case 0xC0: std::snprintf (buf, sizeof (buf), "Program   ch%d %d", chn, d1 + 1); break;
        case 0xD0: std::snprintf (buf, sizeof (buf), "Aftertouch ch%d %d", chn, d1); break;
        case 0xE0: std::snprintf (buf, sizeof (buf), "Pitch Bend ch%d %d", chn, (d2 << 7 | d1) - 8192); break;
        default:
            if (status == 0xFE) return "Active Sensing";
            if (status == 0xF8) return "MIDI Clock";
            if (status == 0xFA) return "Start";
            if (status == 0xFC) return "Stop";
            std::snprintf (buf, sizeof (buf), "Status %02X", status);
    }
    return buf;
}

} // namespace aj
