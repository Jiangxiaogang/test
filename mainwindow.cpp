#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QFileDialog>
#include <QMessageBox>
#include <QDateTime>
#include <QFileInfo>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_tftp(new TftpClient(this))
{
    ui->setupUi(this);

    connect(ui->btnBrowseUpload,   &QPushButton::clicked, this, &MainWindow::onBrowseLocalUpload);
    connect(ui->btnBrowseDownload, &QPushButton::clicked, this, &MainWindow::onBrowseLocalDownload);
    connect(ui->btnSend,           &QPushButton::clicked, this, &MainWindow::onSendFile);
    connect(ui->btnReceive,        &QPushButton::clicked, this, &MainWindow::onReceiveFile);
    connect(ui->btnClearLog,       &QPushButton::clicked, ui->plainTextEditLog, &QPlainTextEdit::clear);

    connect(m_tftp, &TftpClient::transferProgress, this, &MainWindow::onTransferProgress);
    connect(m_tftp, &TftpClient::transferFinished, this, &MainWindow::onTransferFinished);
    connect(m_tftp, &TftpClient::logMessage,       this, &MainWindow::onLogMessage);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::onBrowseLocalUpload()
{
    QString path = QFileDialog::getOpenFileName(this, "选择要上传的文件");
    if (!path.isEmpty()) {
        ui->lineEditLocalUpload->setText(path);
        if (ui->lineEditRemoteUpload->text().isEmpty())
            ui->lineEditRemoteUpload->setText(QFileInfo(path).fileName());
    }
}

void MainWindow::onBrowseLocalDownload()
{
    QString path = QFileDialog::getSaveFileName(this, "选择保存位置",
                       ui->lineEditRemoteDownload->text());
    if (!path.isEmpty())
        ui->lineEditLocalDownload->setText(path);
}

void MainWindow::onSendFile()
{
    QString ip         = ui->lineEditIp->text().trimmed();
    quint16 port       = (quint16)ui->spinBoxPort->value();
    int timeoutMs      = ui->spinBoxTimeout->value();
    int maxRetries     = ui->spinBoxRetries->value();
    QString localPath  = ui->lineEditLocalUpload->text().trimmed();
    QString remoteName = ui->lineEditRemoteUpload->text().trimmed();

    if (ip.isEmpty() || localPath.isEmpty() || remoteName.isEmpty()) {
        QMessageBox::warning(this, "参数不完整", "请填写服务器 IP、本地文件路径和远端文件名。");
        return;
    }

    // 设置传输参数
    m_tftp->setTransferParams(timeoutMs, maxRetries);

    setUiEnabled(false);
    ui->progressBar->setValue(0);
    m_tftp->sendFile(ip, port, localPath, remoteName);
}

void MainWindow::onReceiveFile()
{
    QString ip         = ui->lineEditIp->text().trimmed();
    quint16 port       = (quint16)ui->spinBoxPort->value();
    int timeoutMs      = ui->spinBoxTimeout->value();
    int maxRetries     = ui->spinBoxRetries->value();
    QString remoteName = ui->lineEditRemoteDownload->text().trimmed();
    QString savePath   = ui->lineEditLocalDownload->text().trimmed();

    if (ip.isEmpty() || remoteName.isEmpty() || savePath.isEmpty()) {
        QMessageBox::warning(this, "参数不完整", "请填写服务器 IP、远端文件名和本地保存路径。");
        return;
    }

    // 设置传输参数
    m_tftp->setTransferParams(timeoutMs, maxRetries);

    setUiEnabled(false);
    ui->progressBar->setValue(0);
    m_tftp->receiveFile(ip, port, remoteName, savePath);
}

void MainWindow::onTransferProgress(int percent)
{
    ui->progressBar->setValue(percent);
}

void MainWindow::onTransferFinished(bool success, const QString &message)
{
    setUiEnabled(true);
    ui->progressBar->setValue(success ? 100 : ui->progressBar->value());
    appendLog(QString("[%1] %2").arg(success ? "完成" : "失败").arg(message));
    QMessageBox::information(this, success ? "成功" : "失败", message);
}

void MainWindow::onLogMessage(const QString &msg)
{
    appendLog(msg);
}

void MainWindow::setUiEnabled(bool enabled)
{
    ui->groupServer->setEnabled(enabled);
    ui->groupUpload->setEnabled(enabled);
    ui->groupDownload->setEnabled(enabled);
}

void MainWindow::appendLog(const QString &text)
{
    QString ts = QDateTime::currentDateTime().toString("hh:mm:ss");
    ui->plainTextEditLog->appendPlainText(QString("[%1] %2").arg(ts).arg(text));
}
