# Primary OneX application entry point.
include($$PWD/build/onex-app.pri)
# Re-check inputs added after the common include (LIVE-only guard).
include($$PWD/build/onex-input-guard.pri)
