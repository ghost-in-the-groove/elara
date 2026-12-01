// SPDX-License-Identifier: AGPL-3.0-or-later
// ghostnote-icon-files: draws the app icon from its SVG at build time (ADR-0064).
//
//   ghostnote-icon-files <icon.svg> <small.svg> <out-dir>
//
// writes ghostnote-<size>.png for the window at each size up to 256, ghostnote.ico for
// the Windows executable and ghostnote.icns for the macOS bundle. The sizes up to
// kSmallIconLargest are drawn from <small.svg>, the others from <icon.svg>.
#include "app_icon.hpp"
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QString>

#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>

namespace {

bool readFile(const char* path, QByteArray& data) {
    QFile file(QString::fromLocal8Bit(path));
    if (!file.open(QIODevice::ReadOnly)) {
        std::fprintf(stderr, "ghostnote-icon-files: cannot read %s\n", path);
        return false;
    }
    data = file.readAll();
    return true;
}

bool writeFile(const QString& path, const QByteArray& data) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size()) {
        std::fprintf(stderr, "ghostnote-icon-files: cannot write %s\n", qPrintable(path));
        return false;
    }
    return true;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc != 4) {
        std::fprintf(stderr, "usage: ghostnote-icon-files <icon.svg> <small.svg> <out-dir>\n");
        return EXIT_FAILURE;
    }
    QByteArray svg;
    QByteArray smallSvg;
    if (!readFile(argv[1], svg) || !readFile(argv[2], smallSvg)) {
        return EXIT_FAILURE;
    }
    const QDir out(QString::fromLocal8Bit(argv[3]));
    if (!out.mkpath(QStringLiteral("."))) {
        std::fprintf(stderr, "ghostnote-icon-files: cannot make %s\n", argv[3]);
        return EXIT_FAILURE;
    }

    std::vector<QImage> images;
    for (const int size : ghostnote::app::kIconSizes) {
        const bool small = size <= ghostnote::app::kSmallIconLargest;
        QImage image = ghostnote::app::renderIcon(small ? smallSvg : svg, size);
        if (image.isNull()) {
            std::fprintf(stderr, "ghostnote-icon-files: %s is not an SVG image\n",
                         small ? argv[2] : argv[1]);
            return EXIT_FAILURE;
        }
        if (size <= 256 &&
            !image.save(out.filePath(QStringLiteral("ghostnote-%1.png").arg(size)))) {
            std::fprintf(stderr, "ghostnote-icon-files: cannot write the %d pixel image\n", size);
            return EXIT_FAILURE;
        }
        images.push_back(std::move(image));
    }
    const bool written =
        writeFile(out.filePath(QStringLiteral("ghostnote.ico")), ghostnote::app::icoFile(images)) &&
        writeFile(out.filePath(QStringLiteral("ghostnote.icns")), ghostnote::app::icnsFile(images));
    return written ? EXIT_SUCCESS : EXIT_FAILURE;
}
