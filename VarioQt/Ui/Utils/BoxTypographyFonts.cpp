#include "BoxTypographyFonts.h"
#include <QCryptographicHash>
#include <QDebug>
#include <QFile>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QThread>

namespace BoxTypographyFonts {
namespace {
using Id = UiElementDescriptor::NumericFont;
struct Spec { const char *file; const char *sha; const char *family; const char *style; };
const Spec specs[] = {
    {"RobotoCondensed-Bold.ttf", "2d06877e39956ec96dbafb0d152644e8b2245d647e58c7bb7c91bb2b15defa93", "Roboto Condensed", "Bold"},
    {"BarlowCondensed-Bold.ttf", "84b4ccb588c419b8236907d021101bd517d7a05b33d4f0d21ee57ea39f36c885", "Barlow Condensed", "Bold"},
    {"DejaVuSansCondensed-Bold.ttf", "21f02ebcea75529d3ed9d26e089cd1b9c59a4b784119ba3a96e9bc83cf755ec7", "DejaVu Sans", "Condensed Bold"}
};
int index(Id id) {
    switch (id) {
    case Id::RobotoCondensedBold: return 0;
    case Id::BarlowCondensedBold: return 1;
    case Id::DejaVuCondensedBold: return 2;
    default: return -1;
    }
}
Face failed(Failure reason) { Face face; face.failure = reason; return face; }
bool guiThread() {
    auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance());
    return app && QThread::currentThread() == app->thread();
}
int u16(const QByteArray &table, int offset) {
    if (table.size() < offset + 2) return -1;
    return (int(uchar(table[offset])) << 8) | int(uchar(table[offset + 1]));
}
Face load(const Spec &spec, const QString &path, const QByteArray &digest) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return failed(Failure::MissingResource);
    const QByteArray bytes = file.readAll();
    if (QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex() != digest)
        return failed(Failure::Checksum);
    QRawFont raw(bytes, 37, QFont::PreferFullHinting);
    if (!raw.isValid()) return failed(Failure::InvalidFace);
    if (raw.familyName() != QLatin1String(spec.family) || raw.styleName() != QLatin1String(spec.style))
        return failed(Failure::Identity);
    const QByteArray os = raw.fontTable("OS/2"), head = raw.fontTable("head"), post = raw.fontTable("post");
    const int flags = u16(os, 62), macStyle = u16(head, 44);
    if (u16(os, 4) != 700 || flags < 0 || !(flags & 32) || (flags & 1)
        || macStyle < 0 || (macStyle & 2) || post.size() < 8
        || post.mid(4, 4) != QByteArray(4, 0) || !raw.fontTable("fvar").isEmpty())
        return failed(Failure::StaticBoldUpright);
    // Numeric formatting, time separators and unavailable markers; U+2212 is
    // checked as well as ASCII '-'. Arbitrary caption/Unicode coverage is not promised.
    const QString repertoire = QStringLiteral("0123456789+-. :,/%") + QChar(0x2212);
    for (QChar ch : repertoire)
        if (!raw.supportsCharacter(ch)) return failed(Failure::GlyphCoverage);

    const int id = QFontDatabase::addApplicationFontFromData(bytes);
    if (id < 0) return failed(Failure::Registration);
    QFont font(raw.familyName());
    font.setStyleName(raw.styleName());
    font.setWeight(QFont::Bold);
    font.setPixelSize(37);
    font.setHintingPreference(QFont::PreferFullHinting);
    font.setStyleStrategy(QFont::StyleStrategy(QFont::NoAntialias | QFont::NoFontMerging | QFont::PreferOutline));
    const QRawFont resolved = QRawFont::fromFont(font);
    bool same = QFontDatabase::applicationFontFamilies(id).contains(raw.familyName())
        && resolved.isValid() && resolved.familyName() == raw.familyName()
        && resolved.styleName() == raw.styleName();
    // Bounded, once-per-initialization comparison, not hashing/scanning per glyph or paint.
    for (const char *tag : {"head", "name", "cmap", "glyf"}) {
        const QByteArray table = raw.fontTable(tag);
        same = same && !table.isEmpty() && table == resolved.fontTable(tag);
    }
    if (!same) {
        QFontDatabase::removeApplicationFont(id);
        return failed(Failure::Substitution);
    }
    Face face;
    face.status = Status::Ready;
    face.registrationId = id;
    face.rawFont = raw;
    return face;
}
Face initialize(int i) {
    const Spec &spec = specs[i];
    Face face = load(spec, QStringLiteral(":/box-typography/fonts/") + QLatin1String(spec.file), spec.sha);
    if (face.useLegacy()) {
        const char *reasons[] = {"none", "invalid selection", "GUI thread required",
            "missing resource", "checksum mismatch", "invalid font data", "face identity mismatch",
            "not static upright Bold700", "missing numeric glyph", "registration failed",
            "resolved face substitution"};
        qWarning() << "Box typography font unavailable:" << spec.file << reasons[int(face.failure)];
    }
    return face;
}
}

const Face &resolve(Id selection) {
    if (selection == Id::Legacy) {
        static const Face legacy = [] { Face f; f.status = Status::Legacy; return f; }();
        return legacy;
    }
    if (index(selection) < 0) {
        static const Face invalid = failed(Failure::InvalidSelection);
        return invalid;
    }
    if (!guiThread()) {
        // Explicit error is returned without touching Qt's font database or logging
        // from arbitrary threads; callers can report it once at their integration point.
        static const Face context = failed(Failure::GuiThreadRequired);
        return context;
    }
    switch (selection) {
    case Id::RobotoCondensedBold: { static const Face f = initialize(0); return f; }
    case Id::BarlowCondensedBold: { static const Face f = initialize(1); return f; }
    case Id::DejaVuCondensedBold: { static const Face f = initialize(2); return f; }
    default: break;
    }
    Q_UNREACHABLE();
}

#ifdef BOX_TYPOGRAPHY_TESTING
Face inspectForTest(Id selection, const QString &path, const QByteArray &digestOverride) {
    const int i = index(selection);
    if (i < 0) return failed(Failure::InvalidSelection);
    if (!guiThread()) return failed(Failure::GuiThreadRequired);
    return load(specs[i], path, digestOverride.isEmpty() ? QByteArray(specs[i].sha) : digestOverride);
}
#endif
}
