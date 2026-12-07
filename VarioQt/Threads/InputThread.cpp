#include "Hardware/ButtonInputTrace.h"
/*
VarioQt
Copyright (C) 2019  SC TechSwarm SRL

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "InputThread.h"

#include <QDebug>
#include <QSettings>

#if !defined(VARIOQT_DESKTOP) && !defined(Q_OS_WIN)
#include <QElapsedTimer>
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>

namespace {
constexpr int RetryDelayMs = 10000;
constexpr int IdlePollMs = 10000;
constexpr int FallbackPollMs = 100;
#ifdef __ARMEL__
constexpr char InputDevice[] = "/dev/input/event1";
#else
constexpr char InputDevice[] = "/dev/input/event13";
#endif
}
#endif

InputThread::InputThread()
{
    //read key codes from settings
    QSettings settings;

    keyShortPress1 = settings.value("keyShortPress1",168).toInt();
    keyShortPress2 = settings.value("keyShortPress2",208).toInt();
    keyShortPress3 = settings.value("keyShortPress3",163).toInt();

    keyLongPress1 = settings.value("keyLongPress1",165).toInt();
    keyLongPress2 = settings.value("keyLongPress2",172).toInt();
    keyLongPress3 = settings.value("keyLongPress3",115).toInt();

#if !defined(VARIOQT_DESKTOP) && !defined(Q_OS_WIN)
    mWakeFd = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if (mWakeFd < 0)
        qWarning() << "InputThread wake descriptor unavailable, using timed polling:" << errno;
#endif
}

InputThread::~InputThread()
{
    stop();
    wait();
#if !defined(VARIOQT_DESKTOP) && !defined(Q_OS_WIN)
    if (mWakeFd >= 0)
        close(mWakeFd);
#endif
}

void InputThread::stop()
{
    StoppableThread::stop();
#if !defined(VARIOQT_DESKTOP) && !defined(Q_OS_WIN)
    // Stop is sticky for this thread instance. Leave the descriptor readable.
    if (mWakeFd >= 0) {
        const uint64_t wake = 1;
        while (write(mWakeFd, &wake, sizeof wake) < 0 && errno == EINTR) {}
    }
#endif
}

void InputThread::setKeyShortPress1(int value)
{
    keyShortPress1 = value;
    //save remote key settings
    QSettings settings;
    settings.setValue("keyShortPress1",keyShortPress1);
    settings.sync();
}

void InputThread::setKeyShortPress2(int value)
{
    keyShortPress2 = value;
    //save remote key settings
    QSettings settings;
    settings.setValue("keyShortPress2",keyShortPress2);
    settings.sync();
}

void InputThread::setKeyShortPress3(int value)
{
    keyShortPress3 = value;
    //save remote key settings
    QSettings settings;
    settings.setValue("keyShortPress3",keyShortPress3);
    settings.sync();
}

void InputThread::setKeyLongPress1(int value)
{
    keyLongPress1 = value;
    //save remote key settings
    QSettings settings;
    settings.setValue("keyLongPress1",keyLongPress1);
    settings.sync();
}

void InputThread::setKeyLongPress2(int value)
{
    keyLongPress2 = value;
    //save remote key settings
    QSettings settings;
    settings.setValue("keyLongPress2",keyLongPress2);
    settings.sync();
}

void InputThread::setKeyLongPress3(int value)
{
    keyLongPress3 = value;
    //save remote key settings
    QSettings settings;
    settings.setValue("keyLongPress3",keyLongPress3);
    settings.sync();
}

void InputThread::setEmitKeypress(bool value)
{
    emitKeypress = value;
}

void InputThread::saveSettings()
{
    QSettings settings;
    settings.setValue("keyShortPress1",keyShortPress1);
    settings.setValue("keyShortPress2",keyShortPress2);
    settings.setValue("keyShortPress3",keyShortPress3);

    settings.setValue("keyLongPress1",keyLongPress1);
    settings.setValue("keyLongPress2",keyLongPress2);
    settings.setValue("keyLongPress3",keyLongPress3);
    settings.sync();
}

void InputThread::run()
{
#if !defined(VARIOQT_DESKTOP) && !defined(Q_OS_WIN)
    while (!done) {
        const int fd = open(InputDevice, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        const int error = fd < 0 ? errno : 0;
        ONEX_INPUT_EVENT("device", "evdev", "open", 0, fd < 0 ? -error : fd);
        if (fd >= 0) {
            readInput(fd);
            close(fd); // Only the worker owns the evdev descriptor.
        } else if (error == EINTR) {
            continue;
        } else {
            qDebug() << "InputThread cannot open" << InputDevice << ":" << error;
        }
        if (!done) {
            const int result = waitForInput(-1, RetryDelayMs);
            if (result < 0) {
                qWarning() << "InputThread cannot wait to reopen" << InputDevice << ":" << -result;
                return;
            }
        }
    }
#endif
}

#if !defined(VARIOQT_DESKTOP) && !defined(Q_OS_WIN)
int InputThread::waitForInput(int fd, int timeoutMs) const
{
    pollfd descriptors[] = {{fd, POLLIN, 0}, {mWakeFd, POLLIN, 0}};
    QElapsedTimer elapsed;
    elapsed.start();
    while (!done && elapsed.elapsed() < timeoutMs) {
        const int remaining = std::max(0, timeoutMs - int(elapsed.elapsed()));
        const int waitMs = mWakeFd >= 0 ? remaining : std::min(remaining, FallbackPollMs);
        const int ready = poll(descriptors, 2, waitMs);
        if (ready > 0)
            return descriptors[0].revents;
        if (ready < 0 && errno != EINTR)
            return -errno;
    }
    return 0;
}

void InputThread::readInput(int fd)
{
    input_event ev[64];
    constexpr int size = sizeof(input_event);
    while (!done) {
        const int ready = waitForInput(fd, IdlePollMs);
        if (done)
            return;
        if (ready < 0 || (ready & (POLLERR | POLLHUP | POLLNVAL))) {
            ONEX_INPUT_EVENT("device", "evdev", "poll-error", 0, ready);
            return;
        }
        if (!(ready & POLLIN))
            continue;

        const ssize_t rd = read(fd, ev, sizeof ev);
        if (done)
            return;
        if (rd < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK))
            continue;
        if (rd <= 0 || rd % size != 0) {
            ONEX_INPUT_EVENT("device", "evdev", "read-error", 0, rd < 0 ? -errno : 0);
            qDebug() << "InputThread lost input from" << InputDevice;
            return;
        }

#ifdef VARIOQT_INPUT_TRACE
        // Observe recognized raw edges only. Do NOT repair or change legacy
        // ev[1] admission/classification, emit releases or log arbitrary keys.
        for (int i=0;i<rd/size && i<64;++i) {
            if (ev[i].type!=EV_KEY) continue;
            const int code=ev[i].code;
            const int button=(code==keyShortPress1 || code==keyLongPress1)?1:
                (code==keyShortPress2 || code==keyLongPress2)?2:
                (code==keyShortPress3 || code==keyLongPress3)?3:0;
            if (button) ONEX_INPUT_EVENT("raw","evdev",ev[i].value==0?"RawReleased":
                ev[i].value==1?"RawDown":"RawRepeat",button,code);
        }
#endif
        if (rd >= 2 * size && ev[0].value != ' ' && ev[1].value == 1 && ev[1].type == 1){ // Only read the key press event
            qDebug()<<ev[1].code;

            emit keyCode(ev[1].code);

            if(emitKeypress == true)
            {
                if(ev[1].code == keyShortPress1) { ONEX_INPUT_EVENT("ingress","evdev","Short",1,ev[1].code); emit pressed(1); }
                if(ev[1].code == keyShortPress2) { ONEX_INPUT_EVENT("ingress","evdev","Short",2,ev[1].code); emit pressed(2); }
                if(ev[1].code == keyShortPress3) { ONEX_INPUT_EVENT("ingress","evdev","Short",3,ev[1].code); emit pressed(3); }

                if(ev[1].code == keyLongPress1) { ONEX_INPUT_EVENT("ingress","evdev","Long",1,ev[1].code); emit longPressed(1); }
                if(ev[1].code == keyLongPress2) { ONEX_INPUT_EVENT("ingress","evdev","Long",2,ev[1].code); emit longPressed(2); }
                if(ev[1].code == keyLongPress3) { ONEX_INPUT_EVENT("ingress","evdev","Long",3,ev[1].code); emit longPressed(3); }
            }
        }
    }
}
#endif
