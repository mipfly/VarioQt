#ifndef OBEXPROCESSOR_H
#define OBEXPROCESSOR_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

class QFileInfo;

class ObexProcessor : public QObject
{
    Q_OBJECT
public:
    ObexProcessor();

signals:
    void fileReceivedMsg(QString msg);

private:
    QTimer mProcessTimer;
    static const QStringList inboxes;

    void processFile(const QFileInfo &fi);
    bool moveTo(const QFileInfo &fi, const QString &destDir);

private slots:
    /* Every 5 s: sort whatever obexd has finished receiving into the folder
       its extension belongs to, and tell the UI. */
    void processFiles();
};

#endif // OBEXPROCESSOR_H
