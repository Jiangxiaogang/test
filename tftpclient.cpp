#include "tftpclient.h"
#include <QDataStream>
#include <QFileInfo>

TftpClient::TftpClient(QObject *parent)
    : QObject(parent)
    , m_socket(new QUdpSocket(this))
    , m_timer(new QTimer(this))
    , m_state(Idle)
    , m_serverPort(69)
    , m_dataPort(0)
    , m_fileSize(0)
    , m_blockNum(0)
    , m_retryCount(0)
    , m_timeoutMs(3000)
    , m_maxRetries(5)
{
    m_timer->setSingleShot(true);
    connect(m_socket, &QUdpSocket::readyRead, this, &TftpClient::onReadyRead);
    connect(m_timer, &QTimer::timeout, this, &TftpClient::onTimeout);
}

TftpClient::~TftpClient()
{
    reset();
}

void TftpClient::reset()
{
    m_timer->stop();
    m_socket->close();
    if (m_file.isOpen())
        m_file.close();
    m_state      = Idle;
    m_blockNum   = 0;
    m_retryCount = 0;
    m_dataPort   = 0;
    m_fileData.clear();
    m_lastPacket.clear();
}

void TftpClient::setTransferParams(int timeoutMs, int maxRetries)
{
    m_timeoutMs = timeoutMs;
    m_maxRetries = maxRetries;
}

void TftpClient::abort()
{
    reset();
    emit transferFinished(false, "已取消");
}

// ---- Upload ----------------------------------------------------------------

void TftpClient::sendFile(const QString &serverIp, quint16 port,
                          const QString &localPath, const QString &remoteName)
{
    if (m_state != Idle) return;

    m_file.setFileName(localPath);
    if (!m_file.open(QIODevice::ReadOnly)) {
        emit transferFinished(false, QString("无法打开文件: %1").arg(localPath));
        return;
    }
    m_fileData   = m_file.readAll();
    m_file.close();
    m_fileSize   = m_fileData.size();
    m_serverAddr = QHostAddress(serverIp);
    m_serverPort = port;
    m_remoteName = remoteName;
    m_blockNum   = 0;
    m_state      = Sending;

    m_socket->bind(QHostAddress(QHostAddress::AnyIPv4), quint16(0));
    emit logMessage(QString("开始上传: %1 -> %2 (%3 字节)")
                        .arg(localPath).arg(remoteName).arg(m_fileSize));
    sendWrq();
}

void TftpClient::sendWrq()
{
    m_lastPacket = buildRequestPacket(WRQ, m_remoteName);
    m_socket->writeDatagram(m_lastPacket, m_serverAddr, m_serverPort);
    m_timer->start(m_timeoutMs);
    emit logMessage("已发送 WRQ");
}

void TftpClient::sendDataBlock()
{
    qint64 offset = (qint64)(m_blockNum - 1) * BLOCK_SIZE;
    QByteArray block = m_fileData.mid(offset, BLOCK_SIZE);

    QByteArray pkt;
    pkt.resize(4);
    pkt[0] = 0; pkt[1] = DATA;
    pkt[2] = (m_blockNum >> 8) & 0xFF;
    pkt[3] =  m_blockNum       & 0xFF;
    pkt.append(block);

    m_lastPacket = pkt;
    m_socket->writeDatagram(pkt, m_serverAddr, m_dataPort);
    m_timer->start(m_timeoutMs);

    int percent = (m_fileSize > 0)
        ? (int)(((qint64)(m_blockNum - 1) * BLOCK_SIZE + block.size()) * 100 / m_fileSize)
        : 100;
    emit transferProgress(qMin(percent, 99));
    emit logMessage(QString("发送块 #%1 (%2 字节)").arg(m_blockNum).arg(block.size()));
}

// ---- Download --------------------------------------------------------------

void TftpClient::receiveFile(const QString &serverIp, quint16 port,
                              const QString &remoteName, const QString &savePath)
{
    if (m_state != Idle) return;

    m_serverAddr = QHostAddress(serverIp);
    m_serverPort = port;
    m_remoteName = remoteName;
    m_localPath  = savePath;
    m_blockNum   = 0;
    m_fileSize   = 0;
    m_state      = Receiving;

    m_file.setFileName(savePath);
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        emit transferFinished(false, QString("无法创建文件: %1").arg(savePath));
        m_state = Idle;
        return;
    }

    m_socket->bind(QHostAddress(QHostAddress::AnyIPv4), quint16(0));
    emit logMessage(QString("开始下载: %1 -> %2").arg(remoteName).arg(savePath));
    sendRrq();
}

void TftpClient::sendRrq()
{
    m_lastPacket = buildRequestPacket(RRQ, m_remoteName);
    m_socket->writeDatagram(m_lastPacket, m_serverAddr, m_serverPort);
    m_timer->start(m_timeoutMs);
    emit logMessage("已发送 RRQ");
}

// ---- ACK -------------------------------------------------------------------

void TftpClient::sendAck(quint16 block)
{
    QByteArray pkt(4, 0);
    pkt[0] = 0; pkt[1] = ACK;
    pkt[2] = (block >> 8) & 0xFF;
    pkt[3] =  block       & 0xFF;
    m_socket->writeDatagram(pkt, m_serverAddr, m_dataPort);
    emit logMessage(QString("发送 ACK #%1").arg(block));
}

// ---- Packet builder --------------------------------------------------------

QByteArray TftpClient::buildRequestPacket(Opcode op, const QString &filename)
{
    QByteArray pkt;
    pkt.append((char)0);
    pkt.append((char)op);
    pkt.append(filename.toUtf8());
    pkt.append((char)0);
    pkt.append("octet");
    pkt.append((char)0);
    return pkt;
}

// ---- Receive dispatcher ----------------------------------------------------

void TftpClient::onReadyRead()
{
    while (m_socket->hasPendingDatagrams()) {
        QByteArray datagram;
        datagram.resize(m_socket->pendingDatagramSize());
        QHostAddress sender;
        quint16 senderPort;
        m_socket->readDatagram(datagram.data(), datagram.size(), &sender, &senderPort);

        if (datagram.size() < 2) continue;
        quint8 opcode = (quint8)datagram[1];

        // capture server TID on first reply
        if (m_dataPort == 0)
            m_dataPort = senderPort;

        // ignore packets not from our server TID
        if (senderPort != m_dataPort) {
            // send error 5 (unknown TID) back
            QByteArray err(5, 0);
            err[1] = ERR; err[2] = 0; err[3] = 5; err[4] = 0;
            m_socket->writeDatagram(err, sender, senderPort);
            continue;
        }

        m_timer->stop();
        m_retryCount = 0;

        switch (opcode) {
        case DATA:  handleDataPacket(datagram, sender, senderPort); break;
        case ACK:   handleAckPacket(datagram);  break;
        case ERR:   handleErrorPacket(datagram); break;
        default:    break;
        }
    }
}

void TftpClient::handleDataPacket(const QByteArray &datagram,
                                   const QHostAddress &/*sender*/, quint16 /*senderPort*/)
{
    if (datagram.size() < 4) return;
    quint16 block = ((quint8)datagram[2] << 8) | (quint8)datagram[3];
    QByteArray data = datagram.mid(4);

    if (block == m_blockNum + 1) {
        m_blockNum = block;
        m_file.write(data);
        m_fileSize += data.size();
        emit logMessage(QString("收到块 #%1 (%2 字节)").arg(block).arg(data.size()));
        sendAck(block);

        if (data.size() < BLOCK_SIZE) {
            // last block
            m_file.close();
            reset();
            emit transferProgress(100);
            emit transferFinished(true, QString("下载完成，共 %1 字节").arg(m_fileSize));
        }
    } else {
        // duplicate block — re-ack
        sendAck(block);
    }
}

void TftpClient::handleAckPacket(const QByteArray &datagram)
{
    if (datagram.size() < 4) return;
    quint16 ack = ((quint8)datagram[2] << 8) | (quint8)datagram[3];

    if (m_blockNum == 0 && ack == 0) {
        // WRQ acknowledged, start sending data
        m_blockNum = 1;
        sendDataBlock();
        return;
    }

    if (ack == m_blockNum) {
        qint64 offset = (qint64)m_blockNum * BLOCK_SIZE;
        if (offset >= m_fileSize) {
            // all blocks sent
            reset();
            emit transferProgress(100);
            emit transferFinished(true, QString("上传完成，共 %1 字节").arg(m_fileSize));
            return;
        }
        m_blockNum++;
        sendDataBlock();
    }
}

void TftpClient::handleErrorPacket(const QByteArray &datagram)
{
    quint16 errCode = 0;
    if (datagram.size() >= 4)
        errCode = ((quint8)datagram[2] << 8) | (quint8)datagram[3];
    QString msg = (datagram.size() > 4)
        ? QString::fromUtf8(datagram.mid(4)).remove(QChar('\0'))
        : QString("未知错误");
    reset();
    emit transferFinished(false, QString("服务器错误 %1: %2").arg(errCode).arg(msg));
}

// ---- Timeout / retry -------------------------------------------------------

void TftpClient::onTimeout()
{
    if (m_state == Idle) return;
    m_retryCount++;
    if (m_retryCount > m_maxRetries) {
        reset();
        emit transferFinished(false, "传输超时，已超过最大重试次数");
        return;
    }
    emit logMessage(QString("超时，第 %1 次重传...").arg(m_retryCount));
    if (!m_lastPacket.isEmpty())
        m_socket->writeDatagram(m_lastPacket, m_serverAddr,
                                m_dataPort ? m_dataPort : m_serverPort);
    m_timer->start(m_timeoutMs);
}
