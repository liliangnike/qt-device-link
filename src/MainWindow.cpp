#include "MainWindow.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDateTime>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QTableWidget>
#include <QToolBar>
#include <QVBoxLayout>
#include <QColor>           // Color name
#include <QTextCharFormat>  // Characters format (color, bold, size, .etc)
#include <QTextCursor>      // Cursor in QPlainTextEdit
#include <QComboBox>
#include <QFileDialog>
#include <QSerialPortInfo>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(tr("DeviceLink — My Qt Lab"));
    resize(900, 600);

    buildUi();
    buildMenus();
    loadSettings();

    connect(this, &MainWindow::statusMessage, m_statusLabel, &QLabel::setText);
    setConnectedUi(false);

    connect(&m_session, &TcpSession::connected, this, &MainWindow::onConnected);
    connect(&m_session, &TcpSession::disconnected, this, &MainWindow::onDisconnected);
    connect(&m_session, &TcpSession::errorText, this, &MainWindow::onError);
    connect(&m_session, &TcpSession::bytesReceived, this, &MainWindow::onBytes);

    connect(&m_serial, &SerialSession::connected, this, &MainWindow::onConnected);
    connect(&m_serial, &SerialSession::disconnected, this, &MainWindow::onDisconnected);
    connect(&m_serial, &SerialSession::errorText, this, &MainWindow::onError);
    connect(&m_serial, &SerialSession::bytesReceived, this, &MainWindow::onBytes);

    connect(&m_echo, &LocalEchoServer::logLine, this, &MainWindow::appendLog);

    if(m_db_store.open()) {
        appendLog(tr("DB opened: %1").arg(m_db_store.getDatabasePath()));
    }
    else {
        appendLog(tr("DB: %1").arg(m_db_store.getLastError()));
    }

    onStartLocalEcho();
}

QColor MainWindow::getLogColor(const QString &line)
{
    if (line.startsWith(QStringLiteral("TX")))
        return QColor("#2e7d32");
    else if(line.startsWith(QStringLiteral("RX")))
        return QColor("#1565c0");
    else if(line.startsWith(QStringLiteral("Error")))
        return QColor("#c62828");
    else if(line == tr("Connected") || line == tr("Disconnected"))
        return QColor("#616161");

    return QColor("#202124");
}

void MainWindow::buildUi()
{
    auto *central = new QWidget(this);
    setCentralWidget(central);  // QMainWindow only can set one central widget

    // Channel
    m_channelCombo = new QComboBox(central);
    m_channelCombo->addItem(tr("TCP"));
    m_channelCombo->addItem(tr("Serial"));

    auto *channelRow = new QHBoxLayout;
    channelRow->addWidget(new QLabel(tr("Channel"), central));
    channelRow->addWidget(m_channelCombo);

    // Tcp Session
    m_hostEdit = new QLineEdit(central);
    m_hostEdit->setPlaceholderText(tr("127.0.0.1"));
    m_portSpin = new QSpinBox(central);
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(19000);
    m_connectBtn = new QPushButton(tr("Connect"), central);
    m_disconnectBtn = new QPushButton(tr("Disconnect"), central);
    m_echoBtn = new QPushButton(tr("Start local echo"), central);

    auto *connRow = new QHBoxLayout;
    connRow->addWidget(new QLabel(tr("Host"), central));
    connRow->addWidget(m_hostEdit, 1);
    connRow->addWidget(new QLabel(tr("Port"), central));
    connRow->addWidget(m_portSpin);
    connRow->addWidget(m_echoBtn);

    auto *btnRow = new QHBoxLayout;
    btnRow->addWidget(m_connectBtn);
    btnRow->addWidget(m_disconnectBtn);
    btnRow->addStretch();

    m_tcpRowWidget = new QWidget(central);  // central widget as parent
    m_tcpRowWidget->setLayout(connRow);

    // Serial Port
    m_serialPortCombo = new QComboBox(central);
    m_baudCombo = new QComboBox(central);
    m_baudCombo->addItems({
        QStringLiteral("9600"),
        QStringLiteral("115200"),
        QStringLiteral("57600")
    });
    m_baudCombo->setCurrentText(QStringLiteral("115200"));

    m_refreshPortBtn = new QPushButton(tr("Refresh Ports"), central);

    auto *serialRow = new QHBoxLayout;
    serialRow->addWidget(new QLabel(tr("Serial Port"), central));
    serialRow->addWidget(m_serialPortCombo, 1);
    serialRow->addWidget(new QLabel(tr("Baud"), central));
    serialRow->addWidget(m_baudCombo);
    serialRow->addWidget(m_refreshPortBtn);

    m_serialRowWidget = new QWidget(central);
    m_serialRowWidget->setLayout(serialRow);

    // Data Sending Box
    m_sendEdit = new QLineEdit(central);
    m_sendEdit->setPlaceholderText(tr("Text to send (Enter)"));
    m_sendBtn = new QPushButton(tr("Send"), central);
    auto *sendRow = new QHBoxLayout;
    sendRow->addWidget(m_sendEdit, 1);
    sendRow->addWidget(m_sendBtn);

    // Log Window
    m_log = new QPlainTextEdit(central);
    m_log->setReadOnly(true);
    m_log->setPlaceholderText(tr("Raw RX/TX log"));

    m_table = new QTableWidget(0, 4, central);
    m_table->setHorizontalHeaderLabels({tr("Time"), tr("Len"), tr("Payload"), tr("Hex")});
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);

    auto *split = new QSplitter(Qt::Vertical, central);
    split->addWidget(m_log);
    split->addWidget(m_table);
    split->setStretchFactor(0, 2);
    split->setStretchFactor(1, 1);

    // Main Layout
    auto *layout = new QVBoxLayout(central);
    layout->addLayout(channelRow);
    layout->addWidget(m_tcpRowWidget);
    layout->addWidget(m_serialRowWidget);
    layout->addLayout(btnRow);
    layout->addLayout(sendRow);
    layout->addWidget(split, 1);

    m_statusLabel = new QLabel(tr("Disconnected"), this);
    statusBar()->addWidget(m_statusLabel);

    m_rxLabel = new QLabel(tr("RX: 0 bytes"), this);
    statusBar()->addWidget(m_rxLabel);

    connect(m_connectBtn, &QPushButton::clicked, this, &MainWindow::onConnect);
    connect(m_disconnectBtn, &QPushButton::clicked, this, &MainWindow::onDisconnect);
    connect(m_sendBtn, &QPushButton::clicked, this, &MainWindow::onSend);
    connect(m_sendEdit, &QLineEdit::returnPressed, this, &MainWindow::onSend);
    connect(m_echoBtn, &QPushButton::clicked, this, &MainWindow::onStartLocalEcho);
    connect(m_channelCombo, &QComboBox::currentIndexChanged, this, &MainWindow::onChannelChanged);
    connect(m_refreshPortBtn, &QPushButton::clicked, this, &MainWindow::onRefreshPorts);

    refreshSerialPorts();
    updateChannelUi();
}

void MainWindow::buildMenus()
{
    auto *fileMenu = menuBar()->addMenu(tr("&File"));
    m_connectAct = fileMenu->addAction(tr("Connect"), this, &MainWindow::onConnect);
    fileMenu->addSeparator();
    m_disconnectAct = fileMenu->addAction(tr("Disconnect"), this, &MainWindow::onDisconnect);
    fileMenu->addSeparator();
    fileMenu->addAction(tr("Clear log"), this, &MainWindow::onClearLog);
    fileMenu->addSeparator();
    fileMenu->addAction(tr("Clear frame history"), this, &MainWindow::onClearFrameHistory);
    fileMenu->addSeparator();
    fileMenu->addAction(tr("Reload history"), this, &MainWindow::onReloadHistory);
    fileMenu->addAction(tr("Export frames to CSV…"), this, &MainWindow::onExportFramesToCsv);
    fileMenu->addSeparator();
    fileMenu->addAction(tr("E&xit"), this, &QWidget::close);

    auto *tb = addToolBar(tr("Main"));
    tb->addAction(tr("Clear log"), this, &MainWindow::onClearLog);

    auto *helpMenu = menuBar()->addMenu(tr("&Help"));
    helpMenu->addAction(tr("About"), this, &MainWindow::onAbout);
    helpMenu->addAction(tr("Qt basics"), this, &MainWindow::onQtBasics);
}

void MainWindow::loadSettings()
{
    QSettings s;

    const QString host = s.value("host", QStringLiteral("127.0.0.1")).toString();
    const int port = s.value("port", 19000).toInt();

    m_hostEdit->setText(host);
    m_portSpin->setValue(port);
}

void MainWindow::saveSettings()
{
    QSettings s;
    s.setValue("host", m_hostEdit->text());
    s.setValue("port", m_portSpin->value());
}

void MainWindow::setConnectedUi(bool on)
{
    m_connectBtn->setEnabled(!on);
    m_disconnectBtn->setEnabled(on);
    m_sendBtn->setEnabled(on);
    m_sendEdit->setEnabled(on);
    m_hostEdit->setEnabled(!on);
    m_portSpin->setEnabled(!on);
    m_channelCombo->setEnabled(!on);
    m_serialPortCombo->setEnabled(!on);
    m_baudCombo->setEnabled(!on);
    m_refreshPortBtn->setEnabled(!on);
    if (m_connectAct)
        m_connectAct->setEnabled(!on);
    if (m_disconnectAct)
        m_disconnectAct->setEnabled(on);
    emit statusMessage(on ? tr("Connected") : tr("Disconnected"));
}

void MainWindow::appendLog(const QString &line)
{
    const QString ts = QDateTime::currentDateTime().toString("HH:mm:ss.zzz");
    const QString fullLine = QStringLiteral("[%1] %2").arg(ts, line);

    // comment out the original log print
    // m_log->appendPlainText(QStringLiteral("[%1] %2").arg(ts, line));

    const QColor color = getLogColor(line);

    // bind cursor to the internal log document
    QTextCursor cursor(m_log->document());

    // Move the cursor to the end of the doc
    cursor.movePosition(QTextCursor::End);

    // if the doc is not empty, enter a new line
    if(!m_log->document()->isEmpty()) {
        cursor.insertBlock();
    }

    // use which color for the line
    QTextCharFormat fmt;
    fmt.setForeground(color);

    // insert the line
    cursor.insertText(fullLine, fmt);

    // Update cursor and make sure it is visible in the latest line
    m_log->setTextCursor(cursor);
    m_log->ensureCursorVisible();

}

void MainWindow::addFrameRow(const DeviceFrame &fr)
{
    const int row = m_table->rowCount();
    m_table->insertRow(row);
    m_table->setItem(row, 0, new QTableWidgetItem(
        QDateTime::currentDateTime().toString("HH:mm:ss")));
    m_table->setItem(row, 1, new QTableWidgetItem(QString::number(fr.length)));
    m_table->setItem(row, 2, new QTableWidgetItem(QString::fromUtf8(fr.payload)));
    m_table->setItem(row, 3, new QTableWidgetItem(QString::fromLatin1(fr.payload.toHex(' '))));
    m_table->scrollToBottom();

    if(!m_db_store.insertFrame(
        isTcpMode() ? QStringLiteral("tcp") : QStringLiteral("serial"),
        fr.length,
        fr.payload)) {
        // fail to insert
        appendLog(tr("DB: %1").arg(m_db_store.getLastError()));
    }
}

void MainWindow::onConnect()
{
    if(isTcpMode()) {
        const QString host = m_hostEdit->text();
        if(host.trimmed().isEmpty()) {
            QMessageBox::warning(this, tr("Connect"), tr("Host IP is empty!"));
            return;
        }

        saveSettings();
        m_parser.reset();
        appendLog(tr("Connecting to %1:%2 ...")
                      .arg(host)
                      .arg(m_portSpin->value()));

        // QString function trimmed is same as Python string strip()
        m_session.connectTo(host.trimmed(),
                            static_cast<quint16>(m_portSpin->value()));
    }
    else { // Serial Port Session
        const QString portName = m_serialPortCombo->currentText().trimmed();
        if(portName.isEmpty()) {
            QMessageBox::warning(this, tr("Connect"), tr("Serial Port is empty!"));
            return;
        }
        const qint32 baud = m_baudCombo->currentText().toInt();
        m_parser.reset();
        appendLog(tr("Opening serial port %1 @ %2 ...").arg(portName).arg(baud));
        m_serial.openPort(portName, baud);
    }
}

void MainWindow::onDisconnect()
{
    if(m_session.isConnected())
        m_session.disconnectFromHost();
    if(m_serial.isConnected())
        m_serial.closePort();
}

void MainWindow::onSend()
{
    const QString text = m_sendEdit->text();
    if (text.isEmpty())
        return;
    QByteArray payload = text.toUtf8();
    QByteArray frame;
    const quint16 len = static_cast<quint16>(payload.size());
    frame.append(char((len >> 8) & 0xFF));
    frame.append(char(len & 0xFF));
    frame.append(payload);
    if(isTcpMode()) {
        if(!m_session.isConnected()) {
            appendLog(tr("TCP session is not connected."));
            return;
        }
        m_session.sendBytes(frame);
    }
    else {
        if(!m_serial.isConnected()) {
            appendLog(tr("Serial port is not connected."));
            return;
        }
        m_serial.sendBytes(frame);
    }
    appendLog(tr("TX  len=%1  %2").arg(len).arg(text));
    m_sendEdit->clear();
}

void MainWindow::onConnected()
{
    setConnectedUi(true);
    clearRxBytes();
    appendLog(tr("Connected"));
}

void MainWindow::onDisconnected()
{
    setConnectedUi(false);
    clearRxBytes();
    m_parser.reset();
    appendLog(tr("Disconnected"));
}

void MainWindow::onError(const QString &text)
{
    appendLog(tr("Error: %1").arg(text));
}

void MainWindow::onBytes(const QByteArray &data)
{
    qsizetype data_sz = data.size();

    m_rxBytes += data_sz;
    updateRxStatus();

    appendLog(tr("RX  %1 bytes  %2")
                  .arg(data_sz)
                  .arg(QString::fromUtf8(data.toHex(' '))));

    m_parser.feed(data);
    const auto frames = m_parser.takeFrames();
    for (const auto &fr : frames)
        addFrameRow(fr);
}

void MainWindow::updateRxStatus()
{
    m_rxLabel->setText(tr("RX: %1 bytes").arg(m_rxBytes));
}

void MainWindow::clearRxBytes()
{
    m_rxBytes = 0;
    updateRxStatus();
}

void MainWindow::refreshSerialPorts()
{
    m_serialPortCombo->clear();
    for(const QSerialPortInfo& info : QSerialPortInfo::availablePorts()) {
        m_serialPortCombo->addItem(info.portName());
    }
}

void MainWindow::updateChannelUi()
{
    const bool isTcp = isTcpMode();

    m_tcpRowWidget->setVisible(isTcp);
    m_serialRowWidget->setVisible(!isTcp);
    m_echoBtn->setVisible(isTcp);
}

void MainWindow::onStartLocalEcho()
{
    if(!isTcpMode()) return;
    const auto port = static_cast<quint16>(m_portSpin->value());
    if (m_echo.start(port)) {
        // m_hostEdit->setText(QStringLiteral("127.0.0.1"));
        m_echoBtn->setEnabled(false);
    }
}

void MainWindow::onChannelChanged(int index)
{
    updateChannelUi();
}

void MainWindow::onRefreshPorts()
{
    refreshSerialPorts();
}

void MainWindow::onClearFrameHistory()
{
    const auto ans = QMessageBox::question(
        this,
        tr("Clear frame history"),
        tr("Delete all rows in the SQLite frames table?"),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);

    if(ans != QMessageBox::Yes) return;

    if(!m_db_store.clearAll()) {
        appendLog(tr("DB: %1").arg(m_db_store.getLastError()));
        return;
    }

    appendLog(tr("Frame history cleared in database."));
}

void MainWindow::onReloadHistory()
{
    if(!m_db_store.isOpen()) {
        appendLog(tr("Database not open."));
        return;
    }

    const auto rows = m_db_store.fetchRecent(100);
    m_table->setRowCount(0);
    for (int idx = 0; idx < rows.size(); ++idx) {
        const StoredFrame &frame = rows[idx];
        m_table->insertRow(idx);
        m_table->setItem(idx, 0, new QTableWidgetItem(frame.ts));
        m_table->setItem(idx, 1, new QTableWidgetItem(QString::number(frame.len)));
        m_table->setItem(idx, 2, new QTableWidgetItem(QString::fromUtf8(frame.payload)));
        m_table->setItem(idx, 3, new QTableWidgetItem(frame.hex));
    }
    m_table->scrollToBottom();
    appendLog(tr("Reloaded %1 frame(s) from database.").arg(rows.size()));
}

void MainWindow::onExportFramesToCsv()
{
    if(!m_db_store.isOpen()) {
        appendLog(tr("DB: %1").arg(m_db_store.getLastError()));
        return;
    }

    const QString path = QFileDialog::getSaveFileName(
        this,
        tr("Export frames to CSV"),
        QString(),
        tr("CSV files (*.csv);;All files (*.*)"));

    if(path.isEmpty())
        return;

    if(!m_db_store.exportAllFramesToCsv(path)) {
        appendLog(tr("DB export: %1").arg(m_db_store.getLastError()));
        return;
    }

    appendLog(tr("Exported frames to %1").arg(path));
}

void MainWindow::onClearLog()
{
    m_log->clear();
    clearRxBytes();
    m_table->setRowCount(0);
}

void MainWindow::onAbout()
{
    QMessageBox::about(
        this, tr("About DeviceLink"),
        tr("Qt 6 Widgets lab: device debug console.\n"
           "Channel: TCP (QTcpSocket) or Serial (QSerialPort).\n"
           "Frame: uint16 BE length + UTF-8 payload; shared FrameParser.\n"
           "TCP demo: 127.0.0.1:19000 with in-app local echo.\n"
           "RX/TX on GUI thread; fine for lab traffic.\n"
           "SQLite frame history: %1\n"
           "Not done: QML, Model/View table, moveToThread, Modbus, MySQL.")
            .arg(m_db_store.isOpen() ? m_db_store.getDatabasePath() : m_db_store.getLastError()));
}

void MainWindow::onQtBasics()
{
    QMessageBox::about(
        this,
        tr("Qt Basics"),
        tr("Qt Modules: Widgets, Network, Sql, Concurrent, Multimedia, Charts, .etc\n"
           "Signal: trigger event\n"
           "Slots: action executor."));
}
void MainWindow::closeEvent(QCloseEvent *event)
{
    saveSettings();
    m_db_store.close();
    QMainWindow::closeEvent(event);
}
