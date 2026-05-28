#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QFileDialog>
#include <QProcess>
#include <QtNetwork/QLocalServer>
#include <QtNetwork>
#include <QTimer>

MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    ui->btnPlayPause->setEnabled(false);

    m_timer.setInterval(100);

    connect(ui->btnOpenFile,SIGNAL(pressed()),this,SLOT(btnOpenFileAction()));
    connect(ui->btnPlayPause,SIGNAL(pressed()),this,SLOT(btnPlayPauseAction()));

    connect(ui->rdb0_5X,SIGNAL(pressed()),this,SLOT(rdbSpeedChanged()));
    connect(ui->rdb1X,SIGNAL(pressed()),this,SLOT(rdbSpeedChanged()));
    connect(ui->rdb2X,SIGNAL(pressed()),this,SLOT(rdbSpeedChanged()));
    connect(ui->rdb5X,SIGNAL(pressed()),this,SLOT(rdbSpeedChanged()));
    connect(ui->rdb10X,SIGNAL(pressed()),this,SLOT(rdbSpeedChanged()));

    connect(&m_timer,SIGNAL(timeout()),this,SLOT(timerTick()));

    m_server = new QLocalServer(this);
    m_serial = new QSerialPort(this);

    QString cmd = "rm /tmp/MipFlyLoggerServerGPS";
    QProcess process;
    process.start(cmd);
    process.waitForFinished(5000);

    if(!m_server->listen("/tmp/MipFlyLoggerServerGPS"))
    {
        qDebug()<<"Error opening logger server";
        exit(0);
    }
    connect(m_server,SIGNAL(newConnection()),this,SLOT(connectSocket()));

    tcpSocket = new QTcpSocket(this);
}

void MainWindow::connectSocket()
{
    if(m_socket!=nullptr)
    {
        m_socket->close();
        delete m_socket;
    }
    m_socket = m_server->nextPendingConnection();
    qDebug()<<"Socket connected!";
    if(ui->ckbResetOnNewConnection->isChecked())
    {
        ui->horizontalSlider->setValue(0);
        ui->plainTextEdit->clear();
    }
}

MainWindow::~MainWindow()
{
    QString cmd = "rm /tmp/MipFlyLoggerServerGPS";
    QProcess process;
    process.start(cmd);
    process.waitForFinished(5000);
    delete ui;
}

void MainWindow::setTimerInterval()
{
    if(ui->rdb0_5X->isChecked())m_timer.setInterval(200);
    if(ui->rdb1X->isChecked())m_timer.setInterval(100);
    if(ui->rdb2X->isChecked())m_timer.setInterval(50);
    if(ui->rdb5X->isChecked())m_timer.setInterval(20);
    if(ui->rdb10X->isChecked())m_timer.setInterval(10);
}

void MainWindow::btnOpenFileAction()
{
    QString fileName = QFileDialog::getOpenFileName(this,
                                                    "Open Raw Replay File", QDir::homePath()+"/Downloads/", "Raw files Files (*.log)");
    QFile rawFile;
    rawFile.setFileName(fileName);
    rawFile.open(QIODevice::ReadOnly);
    m_RawLines.clear();
    while(!rawFile.atEnd())
    {
        m_RawLines.append(rawFile.readLine());
    }
    rawFile.close();
    ui->horizontalSlider->setMaximum(m_RawLines.count()-1);
    ui->lblFileName->setText("File:" + fileName + "[" + QString::number(m_RawLines.count()) + "]");
    ui->btnPlayPause->setEnabled(true);
}

void MainWindow::btnPlayPauseAction()
{

    if(!m_replayRunning)
    {
        if(ui->txtSerialPort->text() != "")
        {
            if(!m_serial->isOpen())
            {
                m_serial->setBaudRate(115200);
                m_serial->setPortName(ui->txtSerialPort->text());
                m_serial->open(QIODevice::ReadWrite);
            }
        }
        if(!tcpSocket->isOpen())
        {
            tcpSocket->connectToHost(ui->txtIP->text(),ui->txtPort->text().toInt());
        }
        ui->btnPlayPause->setText("Pause");
        m_replayRunning = true;
        setTimerInterval();
        m_timer.start();
    }
    else
    {
        if(tcpSocket->isOpen())
        {
            tcpSocket->close();
        }
        if(m_serial->isOpen())
        {
            m_serial->close();
        }
        ui->btnPlayPause->setText("Play");
        m_replayRunning = false;
        m_timer.stop();
    }
}

void MainWindow::timerTick()
{
    do
    {
        ui->horizontalSlider->setValue(ui->horizontalSlider->value()+1);
        ui->plainTextEdit->moveCursor (QTextCursor::End);
        ui->plainTextEdit->insertPlainText (m_RawLines.at(ui->horizontalSlider->value()));
        ui->plainTextEdit->moveCursor (QTextCursor::End);

        if(m_socket!=nullptr)
        {
            if(m_socket->isOpen())
            {
                m_socket->write(m_RawLines.at(ui->horizontalSlider->value()).toLocal8Bit());
                //qDebug()<<"Data written!";
            }
        }
        if(tcpSocket->isOpen())
        {
            tcpSocket->write(m_RawLines.at(ui->horizontalSlider->value()).toLocal8Bit());
            tcpSocket->flush();
        }
        if(m_serial->isOpen())
        {
            m_serial->write(m_RawLines.at(ui->horizontalSlider->value()).toLocal8Bit());
            m_serial->write("\n");
            m_serial->flush();
        }

    }while(!m_RawLines.at(ui->horizontalSlider->value()).startsWith("$GNRMC"));
}

void MainWindow::rdbSpeedChanged()
{
    setTimerInterval();
}
