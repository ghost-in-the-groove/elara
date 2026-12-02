// SPDX-License-Identifier: AGPL-3.0-or-later
// Whether a newer Ghostnote is out (ADR-0192): asks GitHub what ghostnote::update's
// check needs, at start and from the Help menu, and remembers whether to ask
// at start and which news it has told already.
#pragma once

#include <ghostnote/update/check.hpp>

#include <QObject>
#include <QString>
#include <QUrl>

#include <optional>
#include <string>

class QNetworkAccessManager;
class QNetworkReply;

namespace ghostnote::app {

/// A check for a newer Ghostnote, one at a time. Its choices are kept in the
/// settings for the next start only while `remember` is on (off for checks
/// and screenshots); they are read when it turns on.
class Updates : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool remember READ remember WRITE setRemember NOTIFY rememberChanged)
    /// Whether the window asks at start (on unless turned off).
    Q_PROPERTY(bool checkAtStart READ checkAtStart WRITE setCheckAtStart NOTIFY checkAtStartChanged)
    /// Empty before the first check, "checking" during one, then what it
    /// found: "up-to-date", "new-release", "new-on-main", "unknown-build",
    /// or "failed".
    Q_PROPERTY(QString status READ status NOTIFY changed)
    /// This build's version.
    Q_PROPERTY(QString version READ version CONSTANT)
    /// The newer release's version.
    Q_PROPERTY(QString newVersion READ newVersion NOTIFY changed)
    /// How many commits on main this build lacks, while nothing is released.
    Q_PROPERTY(int changes READ changes NOTIFY changed)
    /// The newest of them, its first line.
    Q_PROPERTY(QString summary READ summary NOTIFY changed)
    /// When the release or the newest commit came out, as YYYY-MM-DD.
    Q_PROPERTY(QString date READ date NOTIFY changed)
    /// Where to read what is new, and where to get it.
    Q_PROPERTY(QUrl page READ page NOTIFY changed)
    Q_PROPERTY(QUrl download READ download NOTIFY changed)
    /// Why the last check failed, in the person's language.
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    explicit Updates(QObject* parent = nullptr);

    [[nodiscard]] bool remember() const noexcept { return remember_; }
    void setRemember(bool remember);

    /// Keeps the choices in this INI file instead of the app's settings (tests).
    void setSettingsFile(const QString& file);
    /// Asks the GitHub API at this address instead (tests: a local server,
    /// or a folder of saved answers as a file URL).
    void setApi(const QString& api);
    /// Checks as this build instead of the running one (tests).
    void setBuild(update::Build build);

    /// The setting that turns the check at start off when false.
    [[nodiscard]] static QString checkAtStartKey();
    [[nodiscard]] bool checkAtStart() const noexcept { return checkAtStart_; }
    void setCheckAtStart(bool on);

    [[nodiscard]] QString status() const { return status_; }
    [[nodiscard]] QString version() const;
    [[nodiscard]] QString newVersion() const;
    [[nodiscard]] int changes() const noexcept { return found_.changes; }
    [[nodiscard]] QString summary() const;
    [[nodiscard]] QString date() const;
    [[nodiscard]] QUrl page() const;
    [[nodiscard]] QUrl download() const;
    [[nodiscard]] QString error() const { return error_; }

    /// Asks GitHub whether a newer Ghostnote is out; a check under way goes on
    /// instead of starting again.
    Q_INVOKABLE void check();
    /// Whether the last check found news not told before, which it then
    /// counts as told: a release, or main's newest commit.
    Q_INVOKABLE bool tell();

signals:
    void rememberChanged();
    void checkAtStartChanged();
    void changed();
    /// A check is over, whatever it found.
    void checked();

private:
    void fetch(const std::string& url);
    void received();
    void fail(const QString& why);
    void save(const QString& key, const QVariant& value) const;

    update::Build build_;
    QString api_;
    std::optional<update::Check> check_;
    QNetworkAccessManager* network_ = nullptr;
    QNetworkReply* reply_ = nullptr;
    QString status_;
    update::Finding found_;
    QString error_;
    QString told_;
    QString settingsFile_;
    bool remember_ = false;
    bool checkAtStart_ = true;
};

} // namespace ghostnote::app
