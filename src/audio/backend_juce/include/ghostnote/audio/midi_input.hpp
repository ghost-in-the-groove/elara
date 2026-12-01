// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

// Plain C++ facade over the system's MIDI inputs, for foot pedals (ADR-0199).
// JUCE is an implementation detail of ghostnote_audio_juce and must never appear
// in this header (ADR-0002).

#include <ghostnote/audio/pedal.hpp>

#include <cstddef>
#include <expected>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace ghostnote::audio {

struct MidiInputInfo {
    std::string name;
    std::string id; // the system's identifier, which open() takes
};

/// The MIDI inputs connected now. Call from the main thread.
[[nodiscard]] std::vector<MidiInputInfo> listMidiInputs();

/// Listens to one MIDI input. Its callback, on the system's MIDI thread,
/// queues each short channel message in a lock-free ring, so it never
/// allocates, locks or blocks; one other thread takes them with read().
/// System messages (clock, sysex) are left out.
///
/// Construct, open(), close() and destroy on the main thread.
class MidiInputPort {
public:
    /// Messages queued at most.
    static constexpr std::size_t kQueueMessages = 1024;

    MidiInputPort();
    ~MidiInputPort();
    MidiInputPort(const MidiInputPort&) = delete;
    MidiInputPort& operator=(const MidiInputPort&) = delete;
    MidiInputPort(MidiInputPort&&) = delete;
    MidiInputPort& operator=(MidiInputPort&&) = delete;

    /// Opens the input `id` (MidiInputInfo::id) and starts listening, in
    /// place of the one open before, without what it sent before.
    [[nodiscard]] std::expected<void, std::string> open(const std::string& id);

    /// Stops listening. Idempotent.
    void close();

    [[nodiscard]] bool isOpen() const noexcept;

    /// The open input's name; empty if closed.
    [[nodiscard]] std::string name() const;

    /// Takes up to `out.size()` of the messages received since the last
    /// call, oldest first, and returns how many. Call from one thread at a
    /// time.
    std::size_t read(std::span<MidiMessage> out) noexcept;

    /// Messages dropped because read() was not called often enough.
    [[nodiscard]] std::size_t dropped() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace ghostnote::audio
