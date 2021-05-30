#ifndef OBEXPROCESSOR_H
#define OBEXPROCESSOR_H

#include <QObject>
#include <QString>
#include <QTimer>

class ObexProcessor : public QObject
{
    Q_OBJECT
public:
    ObexProcessor();

signals:
    void fileReceivedMsg(QString msg);

private:
    QTimer mProcessTimer;
    const QString basePath = "/mnt/mipfly/temp/bluetooth";

private slots:
    void processFiles();
};

#endif // OBEXPROCESSOR_H
