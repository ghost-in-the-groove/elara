// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <ghostnote/audio/pedal.hpp>

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <memory>

namespace ghostnote::audio {
class MidiInputPort;
} // namespace ghostnote::audio

/// QML bridge to a foot pedal through MIDI (ADR-0199): listens to the MIDI
/// input chosen, learns which press asks for each action, and says when a
/// press asks for one. The input and the triggers are kept in the settings
/// for the next start only while `remember` is on (off for checks and
/// screenshots), and read when it turns on; the input opens only once one is
/// chosen, so the window starts without touching MIDI hardware.
class PedalController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool remember READ remember WRITE setRemember NOTIFY rememberChanged)
    /// The MIDI inputs connected when refreshInputs() last looked: each
    /// {name, id}.
    Q_PROPERTY(QVariantList inputs READ inputs NOTIFY inputsChanged)
    /// The id of the input listened to; empty for none.
    Q_PROPERTY(QString input READ input WRITE setInput NOTIFY inputChanged)
    Q_PROPERTY(bool listening READ listening NOTIFY inputChanged)
    /// The name of the input listened to; empty when none is.
    Q_PROPERTY(QString inputName READ inputName NOTIFY inputChanged)
    /// The action the next press is learned for ("play-pause", "next-page",
    /// "previous-page"); empty when none is.
    Q_PROPERTY(QString learning READ learning NOTIFY learningChanged)
    /// Each action's trigger as text ("cc 64 ch 1"), empty when none presses
    /// it.
    Q_PROPERTY(QVariantMap triggers READ triggers NOTIFY triggersChanged)
    /// Why the input chosen is not listened to; empty when it is.
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY inputChanged)

public:
    /// How often the input's messages are read while it is open.
    static constexpr int kPollMilliseconds = 15;

    explicit PedalController(QObject* parent = nullptr);
    ~PedalController() override;
    PedalController(const PedalController&) = delete;
    PedalController& operator=(const PedalController&) = delete;
    PedalController(PedalController&&) = delete;
    PedalController& operator=(PedalController&&) = delete;

    [[nodiscard]] bool remember() const noexcept { return remember_; }
    void setRemember(bool remember);
    [[nodiscard]] QVariantList inputs() const { return inputs_; }
    [[nodiscard]] QString input() const { return input_; }
    /// Listens to the input `id` from now on, none when empty.
    void setInput(const QString& id);
    [[nodiscard]] bool listening() const;
    [[nodiscard]] QString inputName() const;
    [[nodiscard]] QString learning() const { return learning_; }
    [[nodiscard]] QVariantMap triggers() const;
    [[nodiscard]] QString errorMessage() const { return errorMessage_; }

    /// Looks again for the MIDI inputs connected, and opens the input chosen
    /// if it was not.
    Q_INVOKABLE void refreshInputs();
    /// The next press is bound to `action`, in place of what pressed it.
    Q_INVOKABLE void learn(const QString& action);
    Q_INVOKABLE void cancelLearning();
    /// Nothing presses `action` any more.
    Q_INVOKABLE void clear(const QString& action);

    /// One message from the pedal: learned while learning, else the action
    /// it asks for, if any, is said by pressed().
    void receive(const ghostnote::audio::MidiMessage& message);

signals:
    void rememberChanged();
    void inputsChanged();
    void inputChanged();
    void learningChanged();
    void triggersChanged();
    /// A press asked for `action`: "play-pause", "next-page" or
    /// "previous-page".
    void pressed(const QString& action);

private:
    void poll();
    void open();
    void save() const;

    std::unique_ptr<ghostnote::audio::MidiInputPort> port_; // made when first needed
    ghostnote::audio::PedalMap map_;
    QTimer poll_;
    QVariantList inputs_;
    QString input_;
    QString learning_;
    QString errorMessage_;
    bool remember_ = false;
};
