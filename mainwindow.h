#pragma once

#include <QMainWindow>
#include "tftpclient.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onBrowseLocalUpload();
    void onBrowseLocalDownload();
    void onSendFile();
    void onReceiveFile();
    void onTransferProgress(int percent);
    void onTransferFinished(bool success, const QString &message);
    void onLogMessage(const QString &msg);

private:
    Ui::MainWindow *ui;
    TftpClient     *m_tftp;

    void setUiEnabled(bool enabled);
    void appendLog(const QString &text);
};
