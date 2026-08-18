#-------------------------------------------------
# TFTP 客户端 - Qt 工程文件
# 编译环境: Qt 5.12.12 + MinGW 7.3.0 (32-bit)
#-------------------------------------------------

QT       += core widgets network

TARGET    = TFTPClient
TEMPLATE  = app

# MinGW 7.3.0 支持 C++17
CONFIG   += c++17
CONFIG   -= app_bundle

# 源文件
SOURCES += \
    main.cpp \
    mainwindow.cpp \
    tftpclient.cpp

# 头文件
HEADERS += \
    mainwindow.h \
    tftpclient.h

# UI 文件 (Qt Designer)
FORMS += \
    mainwindow.ui

# Windows 下生成 GUI 程序 (无控制台窗口)
win32:CONFIG(release, debug|release): {
    QMAKE_LFLAGS += -Wl,-subsystem,windows
}
