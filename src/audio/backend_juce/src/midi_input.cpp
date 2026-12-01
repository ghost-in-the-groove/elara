// SPDX-License-Identifier: AGPL-3.0-or-later
#include <ghostnote/audio/midi_input.hpp>

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_events/juce_events.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace ghostnote::audio {

namespace {

// Carries messages from the MIDI thread to one reader: the slots are written
// before `written_` is released and read before `read_` is.
class MessageRing {
public:
    // Producer.
    void write(const MidiMessage& message) noexcept {
        const std::size_t written = written_.load(std::memory_order_relaxed);
        if (written - read_.load(std::memory_order_acquire) >= slots_.size()) {
            dropped_.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        slots_[written % slots_.size()] = message;
        written_.store(written + 1, std::memory_order_release);
    }

    // Consumer.
    std::size_t read(std::span<MidiMessage> out) noexcept {
        std::size_t at = read_.load(std::memory_order_relaxed);
        const std::size_t written = written_.load(std::memory_order_acquire);
        std::size_t count = 0;
        while (at != written && count < out.size()) {
            out[count++] = slots_[at % slots_.size()];
            ++at;
        }
        read_.store(at, std::memory_order_release);
        return count;
    }

    // Consumer: forgets what is waiting.
    void clear() noexcept {
        read_.store(written_.load(std::memory_order_acquire), std::memory_order_release);
    }

    [[nodiscard]] std::size_t dropped() const noexcept {
        return dropped_.load(std::memory_order_relaxed);
    }

private:
    std::array<MidiMessage, MidiInputPort::kQueueMessages> slots_{};
    std::atomic<std::size_t> written_{0};
    std::atomic<std::size_t> read_{0};
    std::atomic<std::size_t> dropped_{0};
};

class Callback final : public juce::MidiInputCallback {
public:
    explicit Callback(MessageRing& ring) : ring_(ring) {}

    void handleIncomingMidiMessage(juce::MidiInput* /*source*/,
                                   const juce::MidiMessage& message) override {
        const int size = message.getRawDataSize();
        const juce::uint8* bytes = message.getRawData();
        // Channel messages only: a status byte from 0x80 to 0xEF.
        if (size < 2 || size > 3 || bytes[0] < 0x80 || bytes[0] >= 0xF0) {
            return;
        }
        ring_.write({.status = bytes[0],
                     .data1 = bytes[1],
                     .data2 = size == 3 ? bytes[2] : std::uint8_t{0}});
    }

private:
    MessageRing& ring_;
};

} // namespace

std::vector<MidiInputInfo> listMidiInputs() {
    const juce::ScopedJuceInitialiser_GUI juceInit;
    std::vector<MidiInputInfo> inputs;
    for (const juce::MidiDeviceInfo& device : juce::MidiInput::getAvailableDevices()) {
        inputs.push_back(
            {.name = device.name.toStdString(), .id = device.identifier.toStdString()});
    }
    return inputs;
}

struct MidiInputPort::Impl {
    // Destroyed in reverse order: the input stops before the callback and the
    // ring go, and the JUCE runtime outlives them all.
    juce::ScopedJuceInitialiser_GUI juceInit;
    MessageRing ring;
    Callback callback{ring};
    std::unique_ptr<juce::MidiInput> input;
};

MidiInputPort::MidiInputPort() : impl_(std::make_unique<Impl>()) {}

MidiInputPort::~MidiInputPort() {
    close();
}

std::expected<void, std::string> MidiInputPort::open(const std::string& id) {
    close();
    impl_->input = juce::MidiInput::openDevice(juce::String(id), &impl_->callback);
    if (impl_->input == nullptr) {
        return std::unexpected(std::format("no MIDI input {}", id));
    }
    impl_->ring.clear(); // what it sent before
    impl_->input->start();
    return {};
}

void MidiInputPort::close() {
    if (impl_->input == nullptr) {
        return;
    }
    impl_->input->stop();
    impl_->input.reset();
}

bool MidiInputPort::isOpen() const noexcept {
    return impl_->input != nullptr;
}

std::string MidiInputPort::name() const {
    return impl_->input != nullptr ? impl_->input->getName().toStdString() : std::string{};
}

std::size_t MidiInputPort::read(std::span<MidiMessage> out) noexcept {
    return impl_->ring.read(out);
}

std::size_t MidiInputPort::dropped() const noexcept {
    return impl_->ring.dropped();
}

} // namespace ghostnote::audio
