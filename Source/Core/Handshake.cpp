#include "Handshake.h"

namespace aj
{
using T = DecodedMessage::Type;

std::vector<Bytes> HandshakeSession::handle (const DecodedMessage& m)
{
    std::vector<Bytes> out;
    lastActivity = now;

    switch (m.type)
    {
        case T::HandshakeWSF:  // hardware wants to send its bank
            received.clear();
            error.clear();
            st = State::Receiving;
            out.push_back (AlphaJunoProtocol::buildHandshake (sysex::ACK, channel));
            break;

        case T::HandshakeDAT:
            if (st != State::Receiving) break;
            if (! m.checksumOk)
            {
                error = "Checksum error in DAT block " + std::to_string (received.size() / 4 + 1);
                st = State::Failed;
                out.push_back (AlphaJunoProtocol::buildHandshake (sysex::ERR, channel));
                break;
            }
            received.insert (received.end(), m.tones.begin(), m.tones.end());
            out.push_back (AlphaJunoProtocol::buildHandshake (sysex::ACK, channel));
            break;

        case T::HandshakeEOF:
            if (st == State::Receiving)
            {
                st = State::Done;
                out.push_back (AlphaJunoProtocol::buildHandshake (sysex::ACK, channel));
            }
            break;

        case T::HandshakeRQF:  // hardware wants to load a bank from us
            if (bankToSend.empty())
            {
                error = "No bank selected for sending";
                st = State::Failed;
                out.push_back (AlphaJunoProtocol::buildHandshake (sysex::RJC, channel));
                break;
            }
            error.clear();
            sentBlocks = 0;
            st = State::SendingWaitAck;
            out.push_back (AlphaJunoProtocol::buildHandshake (sysex::WSF, channel));
            break;

        case T::HandshakeACK:
            if (st == State::SendingWaitAck)
            {
                if (sentBlocks < sysex::kBlocksPerBank)
                    out.push_back (nextDat());
                else
                {
                    out.push_back (AlphaJunoProtocol::buildHandshake (sysex::EOF_, channel));
                    st = State::SendingWaitFinalAck;
                }
            }
            else if (st == State::SendingWaitFinalAck)
                st = State::Done;
            break;

        case T::HandshakeERR:
        case T::HandshakeRJC:
            if (isActive())
            {
                error = m.type == T::HandshakeERR ? "Hardware reported a communication error"
                                                  : "Hardware rejected the transfer";
                st = State::Failed;
                if (m.type == T::HandshakeERR)
                    out.push_back (AlphaJunoProtocol::buildHandshake (sysex::RJC, channel));
            }
            break;

        default: break;
    }
    return out;
}

Bytes HandshakeSession::nextDat()
{
    std::array<Patch, 4> four;
    for (int i = 0; i < 4; ++i)
    {
        const size_t idx = (size_t) (sentBlocks * 4 + i);
        four[(size_t) i] = idx < bankToSend.size() ? bankToSend[idx] : Patch::initPatch();
    }
    ++sentBlocks;
    return AlphaJunoProtocol::buildDAT (channel, four);
}

std::vector<Bytes> HandshakeSession::tick (double nowMs)
{
    now = nowMs;
    if (lastActivity < 0) lastActivity = nowMs;
    std::vector<Bytes> out;
    if (isActive() && nowMs - lastActivity > timeoutMs)
    {
        error = "Handshake timeout";
        st = State::Failed;
        out.push_back (AlphaJunoProtocol::buildHandshake (sysex::RJC, channel));
    }
    return out;
}

void HandshakeSession::abort()
{
    if (isActive())
    {
        st = State::Failed;
        error = "Cancelled";
    }
}

} // namespace aj
