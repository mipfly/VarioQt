#ifndef DEMOINDICATOR_H
#define DEMOINDICATOR_H
#include <QLabel>

// Small existing-widget overlay; no layout/XML mutation or playback clock.
class DemoIndicator : public QLabel {
public:
    explicit DemoIndicator(QWidget *parent);
    void setCounter(const QString &text);
    void place();
};
#endif
