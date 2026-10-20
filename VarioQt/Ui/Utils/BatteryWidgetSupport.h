// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef BATTERY_WIDGET_SUPPORT_H
#define BATTERY_WIDGET_SUPPORT_H
#include <QEvent>
#include <QWindow>
#include <QScreen>
#include <QWidget>
#include <QDebug>
#include "BatteryPresentationBinding.h"

// Display/lifetime guard only. The binding remains the sole read-only data bridge.
// Used by both native adapters; no battery state, image cache or timer lives here.
class BatteryWidgetSupport final : public QObject
{
public:
    explicit BatteryWidgetSupport(QWidget &widget) : QObject(&widget), mWidget(&widget),
        mViewport(widget.parentWidget())
    {
        widget.installEventFilter(this);
        if (mViewport) mViewport->installEventFilter(this);
        mWindow = widget.window();
        if (mWindow && mWindow != mViewport) mWindow->installEventFilter(this);
    }
    static bool configurationValid(const QWidget &widget, const QRect &geometry)
    {
        const QWidget *parent = widget.parentWidget();
        const QWidget *window = widget.window();
        return parent && parent->contentsRect().contains(geometry)
                && widget.devicePixelRatioF() == 1.0
                && parent->devicePixelRatioF() == 1.0
                && window->devicePixelRatioF() == 1.0
                && (!window->windowHandle() || window->windowHandle()->devicePixelRatio() == 1.0);
    }
    static bool viewportValid(const QWidget &parent, const QRect &geometry)
    {
        const QWidget *window = parent.window();
        return parent.contentsRect().contains(geometry) && parent.devicePixelRatioF() == 1.0
                && window->devicePixelRatioF() == 1.0
                && (!window->windowHandle() || window->windowHandle()->devicePixelRatio() == 1.0);
    }
    template<class Source>
    void attach(Source &source, void (Source::*signal)(), BatteryPresentationBinding::Accessor accessor)
    {
        if (!mActive || mAttached || !mWidget) return;
        mAttached = true;
        const QPointer<BatteryWidgetSupport> alive(this);
        const QPointer<QWidget> widget(mWidget);
        auto *binding = BatteryPresentationBinding::attach(*widget, source, signal,
            std::move(accessor), [widget] { if (widget) widget->update(); });
        if (alive) {
            mBinding = binding;
            if (!mActive && mBinding) mBinding->detach();
        }
    }
    BatteryPresentationBinding::Value value() const
    {
        return mActive && mBinding ? mBinding->value() : BatteryPresentationBinding::Value{};
    }
    void retire()
    {
        const QPointer<BatteryWidgetSupport> alive(this);
        mActive = false;
        if (mBinding) mBinding->detach();
        if (alive && mWidget) mWidget->hide(); // last operation; Hide observers use deleteLater()
    }
    bool ready()
    {
        if (!mActive || !mWidget) return false;
        const bool valid = mWidget->parentWidget() == mViewport
                && configurationValid(*mWidget, mWidget->geometry());
        if (mChecking) return valid;
        mChecking = true;
        const QPointer<BatteryWidgetSupport> alive(this);
        const QPointer<QWindow> handle(mWidget->window()->windowHandle());
        if (handle != mHandle) {
            QObject::disconnect(mScreenConnection);
            if (!alive) return false;
            mHandle = handle;
            if (handle) {
                const auto connection = connect(handle.data(), &QWindow::screenChanged, this,
                                                [this] { ready(); });
                if (!alive) return false;
                mScreenConnection = connection;
            }
        }
        if (!valid) {
            // Process-wide cap: page creation cannot flood diagnostics.
            static unsigned warnings = 0;
            const bool diagnose = !mSuppressed && warnings < 8;
            mSuppressed = true; // latch before diagnostics can reenter
            if (diagnose) {
                ++warnings;
                qWarning() << "Battery widget suppressed: unsupported DPR or viewport";
                if (!alive) return false; // the diagnostic handler may destroy this member's owner
            }
        }
        if (!mActive || !mWidget) { mChecking = false; return false; }
        // A synchronous observer can change the viewport or retire the page.
        const bool currentValid = mWidget->parentWidget() == mViewport
                && configurationValid(*mWidget, mWidget->geometry());
        if (!currentValid) {
            mSuppressed = true;
            mWidget->hide();
        } else if (mSuppressed) {
            mSuppressed = false;
            mWidget->show();
        }
        if (!alive) return false; // hide/show event filters may retire the receiver
        mChecking = false;
        return mActive && mWidget && mWidget->parentWidget() == mViewport
                && configurationValid(*mWidget, mWidget->geometry());
    }
protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        const QPointer<QObject> receiver(watched); // local survives deletion of this filter
        switch (event->type()) {
        case QEvent::Resize: case QEvent::Move: case QEvent::Show:
        case QEvent::ScreenChangeInternal: case QEvent::ParentChange:
        case QEvent::WinIdChange: case QEvent::ContentsRectChange:
            ready(); break;
        default: break;
        }
        // Do not dispatch the original event to a receiver destroyed by a callback.
        return receiver.isNull();
    }
private:
    QPointer<QWidget> mWidget, mViewport, mWindow;
    QPointer<BatteryPresentationBinding> mBinding;
    QPointer<QWindow> mHandle;
    QMetaObject::Connection mScreenConnection;
    bool mActive = true, mAttached = false, mSuppressed = false, mChecking = false;
};
#endif
