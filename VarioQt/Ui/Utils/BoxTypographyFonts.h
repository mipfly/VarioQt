#ifndef BOXTYPOGRAPHYFONTS_H
#define BOXTYPOGRAPHYFONTS_H

#include "UiElementDescriptor.h"
#include <QRawFont>

// Infrastructure only: no widget calls this registry in Phase 2.
namespace BoxTypographyFonts {
enum class Status { Legacy, Ready, Failed };
enum class Failure {
    None, InvalidSelection, GuiThreadRequired, MissingResource, Checksum,
    InvalidFace, Identity, StaticBoldUpright, GlyphCoverage, Registration, Substitution
};
struct Face {
    Status status = Status::Failed;
    Failure failure = Failure::None;
    int registrationId = -1;
    // Valid only for Ready. Exact byte-loaded face at a nominal 37px, full hinting.
    // GUI-thread use only; a later renderer can copy/setPixelSize without family lookup.
    QRawFont rawFont;
    bool useLegacy() const { return status != Status::Ready; }
};

// Legacy requires neither QGuiApplication nor font loading. Nonlegacy calls
// require the application's GUI thread. Both success and resource failure are
// cached once per face/process; context errors do not poison later valid calls.
// References stay stable; never remove these registrations externally.
const Face &resolve(UiElementDescriptor::NumericFont selection);

#ifdef BOX_TYPOGRAPHY_TESTING
// Uncached failure injection only, absent from production builds. A digest
// override lets tests reach identity/decoder checks behind the pinned checksum.
Face inspectForTest(UiElementDescriptor::NumericFont selection, const QString &path,
                    const QByteArray &digestOverride = QByteArray());
#endif
}
#endif
