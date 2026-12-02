// SPDX-License-Identifier: AGPL-3.0-or-later
// The smoke test's walk over the controls a window shows (ADR-0235): a row a
// view is still making is judged once it is made, not half-way.
#include "../../src/app/src/accessible_controls.hpp"
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlIncubationController>
#include <QQmlIncubator>
#include <QQuickItem>
#include <QQuickWindow>
#include <QString>
#include <QUrl>
#include <catch2/catch_test_macros.hpp>

namespace {

// Makes its object a step at a time, and puts it in `parent` before its
// bindings run, as a list view does with the rows it holds in reserve.
class RowIncubator : public QQmlIncubator {
public:
    explicit RowIncubator(QQuickItem* parent) : QQmlIncubator(Asynchronous), parent_(parent) {}

    bool placed = false;

protected:
    void setInitialState(QObject* object) override {
        if (auto* item = qobject_cast<QQuickItem*>(object)) {
            item->setParentItem(parent_);
        }
        placed = true;
    }

private:
    QQuickItem* parent_;
};

} // namespace

TEST_CASE("Accessible controls: a row still being made is judged once made", "[app][accessible]") {
    QQmlEngine engine;
    // Nothing makes the row on its own: only incubateFor() moves it on.
    QQmlIncubationController controller;
    engine.setIncubationController(&controller);
    QQuickWindow window;

    QQmlComponent component(&engine);
    component.setData(R"(
import QtQuick
Item {
    id: row
    property string word: "Add keys"
    width: 100
    height: 20
    Item {
        objectName: "button"
        width: 50
        height: 20
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: row.word
    }
}
)",
                      QUrl());
    REQUIRE(component.isReady());
    RowIncubator incubator(window.contentItem());
    component.create(incubator);
    while (!incubator.placed) {
        controller.incubateFor(0);
    }
    // In the window, its name not given yet.
    REQUIRE(incubator.isLoading());

    ghostnote::app::AccessibleControls controls;
    controls.walk(window.contentItem());
    CHECK(controls.problems().isEmpty());
    CHECK(incubator.isReady());
    CHECK(controls.controls() == 1);
}
