// SPDX-License-Identifier: AGPL-3.0-or-later
#include "pedal_controller.hpp"

#include <ghostnote/audio/midi_input.hpp>

#include <QSettings>
#include <QString>
#include <QVariantMap>

#include <array>
#include <cstddef>
#include <optional>
#include <string>

namespace audio = ghostnote::audio;

namespace {

const QString kInputKey = QStringLiteral("pedal/input");

QString triggerKey(audio::PedalAction action) {
    return QStringLiteral("pedal/") + QString::fromUtf8(audio::pedalActionName(action));
}

std::optional<audio::PedalAction> actionNamed(const QString& name) {
    return audio::pedalActionNamed(name.toStdString());
}

} // namespace

PedalController::PedalController(QObject* parent) : QObject(parent) {
    poll_.setInterval(kPollMilliseconds);
    connect(&poll_, &QTimer::timeout, this, &PedalController::poll);
}

PedalController::~PedalController() = default;

void PedalController::setRemember(bool remember) {
    if (remember == remember_) {
        return;
    }
    remember_ = remember;
    if (remember_) {
        const QSettings settings;
        for (const audio::PedalAction action : audio::kPedalActions) {
            const auto trigger = audio::PedalTrigger::parse(
                settings.value(triggerKey(action)).toString().toStdString());
            if (trigger) {
                map_.bind(action, *trigger);
            } else {
                map_.unbind(action);
            }
        }
        emit triggersChanged();
        setInput(settings.value(kInputKey).toString());
    }
    emit rememberChanged();
}

void PedalController::setInput(const QString& id) {
    if (id == input_ && (id.isEmpty() || listening())) {
        return;
    }
    input_ = id;
    open();
    save();
    emit inputChanged();
}

bool PedalController::listening() const {
    return port_ != nullptr && port_->isOpen();
}

QString PedalController::inputName() const {
    return listening() ? QString::fromStdString(port_->name()) : QString();
}

QVariantMap PedalController::triggers() const {
    QVariantMap out;
    for (const audio::PedalAction action : audio::kPedalActions) {
        const auto trigger = map_.trigger(action);
        out.insert(QString::fromUtf8(audio::pedalActionName(action)),
                   trigger ? QString::fromStdString(trigger->toString()) : QString());
    }
    return out;
}

void PedalController::refreshInputs() {
    inputs_.clear();
    for (const audio::MidiInputInfo& info : audio::listMidiInputs()) {
        inputs_.append(QVariantMap{{QStringLiteral("name"), QString::fromStdString(info.name)},
                                   {QStringLiteral("id"), QString::fromStdString(info.id)}});
    }
    emit inputsChanged();
    // The input chosen, plugged in since it failed to open.
    if (!input_.isEmpty() && !listening()) {
        open();
        emit inputChanged();
    }
}

void PedalController::learn(const QString& action) {
    if (!actionNamed(action) || action == learning_) {
        return;
    }
    learning_ = action;
    emit learningChanged();
}

void PedalController::cancelLearning() {
    if (learning_.isEmpty()) {
        return;
    }
    learning_.clear();
    emit learningChanged();
}

void PedalController::clear(const QString& action) {
    const auto named = actionNamed(action);
    if (!named || !map_.trigger(*named)) {
        return;
    }
    map_.unbind(*named);
    save();
    emit triggersChanged();
}

void PedalController::receive(const audio::MidiMessage& message) {
    if (!learning_.isEmpty()) {
        const auto trigger = audio::pressOf(message);
        const auto action = actionNamed(learning_);
        if (!trigger || !action) {
            return; // a release, or a message that presses nothing
        }
        map_.bind(*action, *trigger);
        // The press learned is not one the map has seen go up: let it count
        // as down, so that holding the pedal asks for nothing now.
        (void)map_.take(message);
        learning_.clear();
        save();
        emit triggersChanged();
        emit learningChanged();
        return;
    }
    if (const auto action = map_.take(message)) {
        emit pressed(QString::fromUtf8(audio::pedalActionName(*action)));
    }
}

void PedalController::poll() {
    if (!listening()) {
        poll_.stop();
        return;
    }
    std::array<audio::MidiMessage, 32> batch{};
    std::size_t count = 0;
    while ((count = port_->read(batch)) > 0) {
        for (std::size_t i = 0; i < count; ++i) {
            receive(batch[i]);
        }
    }
}

void PedalController::open() {
    errorMessage_.clear();
    if (input_.isEmpty()) {
        if (port_) {
            port_->close();
        }
        poll_.stop();
        return;
    }
    if (!port_) {
        port_ = std::make_unique<audio::MidiInputPort>();
    }
    if (auto opened = port_->open(input_.toStdString()); !opened) {
        errorMessage_ = tr("The MIDI input is not connected.");
        poll_.stop();
        return;
    }
    poll_.start();
}

void PedalController::save() const {
    if (!remember_) {
        return;
    }
    QSettings settings;
    settings.setValue(kInputKey, input_);
    for (const audio::PedalAction action : audio::kPedalActions) {
        const auto trigger = map_.trigger(action);
        if (trigger) {
            settings.setValue(triggerKey(action), QString::fromStdString(trigger->toString()));
        } else {
            settings.remove(triggerKey(action));
        }
    }
}
