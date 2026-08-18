#pragma once

#include <QObject>
#include <QUdpSocket>
#include <QTimer>
#include <QFile>
#include <QHostAddress>

class TftpClient : public QObject
{
    Q_OBJECT

public:
    explicit TftpClient(QObject *parent = nullptr);
    ~TftpClient();

    void setTransferParams(int timeoutMs, int maxRetries);
    void sendFile(const QString &serverIp, quint16 port,
                  const QString &localPath, const QString &remoteName);
    void receiveFile(const QString &serverIp, quint16 port,
                     const QString &remoteName, const QString &savePath);
    void abort();

signals:
    void transferProgress(int percent);
    void transferFinished(bool success, const QString &message);
    void logMessage(const QString &msg);

private slots:
    void onReadyRead();
    void onTimeout();

private:
    enum State { Idle, Sending, Receiving };
    enum Opcode { RRQ = 1, WRQ = 2, DATA = 3, ACK = 4, ERR = 5 };

    void reset();
    void sendWrq();
    void sendDataBlock();
    void sendAck(quint16 block);
    void sendRrq();
    QByteArray buildRequestPacket(Opcode op, const QString &filename);
    void handleDataPacket(const QByteArray &datagram, const QHostAddress &sender, quint16 senderPort);
    void handleAckPacket(const QByteArray &datagram);
    void handleErrorPacket(const QByteArray &datagram);

    QUdpSocket *m_socket;
    QTimer     *m_timer;

    State       m_state;
    QHostAddress m_serverAddr;
    quint16     m_serverPort;   // initial port (69)
    quint16     m_dataPort;     // TID assigned by server after first reply

    QString     m_localPath;
    QString     m_remoteName;
    QFile       m_file;

    QByteArray  m_fileData;     // full file content for upload
    qint64      m_fileSize;
    quint16     m_blockNum;
    int         m_retryCount;
    QByteArray  m_lastPacket;   // for retransmit

    int         m_timeoutMs;    // timeout in milliseconds
    int         m_maxRetries;   // maximum retry count

    static constexpr int BLOCK_SIZE   = 512;
};
