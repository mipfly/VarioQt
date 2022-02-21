#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QFile>
#include <QtNetwork/QLocalServer>
#include <QTcpSocket>
#include <QtSerialPort/QSerialPort>
#include <QTimer>

namespace Ui {
class MainWindow;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = 0);
    ~MainWindow();

private:
    Ui::MainWindow *ui;
    QStringList m_RawLines;
    QLocalServer *m_server;
    QLocalSocket *m_socket = nullptr;
    QTcpSocket *tcpSocket = nullptr;
    QSerialPort *m_serial;
    QTimer m_timer;
    bool m_replayRunning = false;

    void setTimerInterval();

private slots:
    void btnOpenFileAction();
    void btnPlayPauseAction();
    void timerTick();

    void rdbSpeedChanged();

    void connectSocket();
};

#endif // MAINWINDOW_H
