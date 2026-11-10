#ifndef VARIOQT_ONEX_RELEASE_GUARD_H
#define VARIOQT_ONEX_RELEASE_GUARD_H
// Forced into every Release C/C++ translation unit, including late qmake flags.
#if !defined(__arm__) || defined(__aarch64__)
#error OneX Release requires the existing 32-bit ARM toolchain
#endif
#if defined(VARIOQT_DESKTOP) || defined(VARIOQT_DESKTOP_IGC) || defined(VARIOQT_DESKTOP_SIMULATOR) || defined(VARIOQT_DOCSHOOTER) || defined(LOCAL_REPLAY) || defined(NAVI_TESTING) || defined(VARIOQT_TESTING) || defined(VARIOQT_INPUT_TRACE)
#error Desktop, Simulator, DocShooter and test functionality is forbidden in OneX Release
#endif
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#error Sanitizer instrumentation is forbidden in the production OneX Release profile
#endif
#endif
