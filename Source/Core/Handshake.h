// Handshake bank transfer (JU-2 MIDI Implementation, section 5).
//
// The hardware initiates both directions from its DATA TRANSFER menu:
//  * Juno "BULK DUMP (MIDI)" with handshake: Juno sends WSF, this editor answers ACK
//    to WSF, every DAT and the EOF  ->  ReceiveBank.
//  * Juno "BULK LOAD (MIDI)": Juno sends RQF, this editor answers WSF, then sends DAT
//    blocks, each after an ACK, then EOF  ->  SendBank.
// The session is a pure state machine: feed it decoded messages, send what it returns.
#pragma once

#include "AlphaJunoProtocol.h"
#include <vector>

namespace aj
{

class HandshakeSession
{
public:
    enum class State { Idle, Receiving, SendingWaitAck, SendingWaitFinalAck, Done, Failed };

    explicit HandshakeSession (int unitChannel = 0) : channel (unitChannel) {}

    void setChannel (int c)                  { channel = c; }
    /** Tones offered to the hardware when it sends RQF (Load mode). 64 tones. */
    void setBankToSend (std::vector<Patch> b) { bankToSend = std::move (b); }

    /** Handle one decoded SysEx message. Returns the messages to transmit in reply. */
    std::vector<Bytes> handle (const DecodedMessage& m);

    /** Call periodically; aborts with RJC if the other side stays silent. */
    std::vector<Bytes> tick (double nowMs);

    void abort();

    State state() const                         { return st; }
    const std::vector<Patch>& receivedTones() const { return received; }
    int blocksSent() const                      { return sentBlocks; }
    const std::string& lastError() const        { return error; }
    bool isActive() const { return st == State::Receiving || st == State::SendingWaitAck || st == State::SendingWaitFinalAck; }

    double timeoutMs = 3000.0;

private:
    Bytes nextDat();

    int channel;
    State st = State::Idle;
    std::vector<Patch> bankToSend;
    std::vector<Patch> received;
    int sentBlocks = 0;
    double lastActivity = -1.0;
    double now = 0.0;
    std::string error;
};

} // namespace aj
