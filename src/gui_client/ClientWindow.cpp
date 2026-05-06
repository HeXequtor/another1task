#include "ClientWindow.h"

#include <QDateTime>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHostAddress>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QUdpSocket>
#include <QVBoxLayout>
#include <QWidget>

ClientWindow::ClientWindow(QWidget* parent) : QMainWindow(parent) {
  buildUi();

  timer_ = new QTimer(this);
  timer_->setInterval(1000);
  connect(timer_, &QTimer::timeout, this, &ClientWindow::onTimerTick);

  socket_ = new QUdpSocket(this);
  connect(socket_, &QUdpSocket::readyRead, this, &ClientWindow::onSocketReadyRead);
}

void ClientWindow::buildUi() {
  auto* central = new QWidget(this);
  auto* root = new QVBoxLayout(central);

  auto* netGroup = new QGroupBox("Network");
  auto* netForm = new QFormLayout(netGroup);
  serverIpEdit_ = new QLineEdit("127.0.0.1");
  serverPortSpin_ = new QSpinBox();
  serverPortSpin_->setRange(1, 65535);
  serverPortSpin_->setValue(9000);
  localPortSpin_ = new QSpinBox();
  localPortSpin_->setRange(0, 65535);
  localPortSpin_->setValue(10000);
  netForm->addRow("Server IP", serverIpEdit_);
  netForm->addRow("Server port", serverPortSpin_);
  netForm->addRow("Local port", localPortSpin_);

  auto* dataGroup = new QGroupBox("Payload fields");
  auto* dataGrid = new QGridLayout(dataGroup);

  xSpin_ = new QSpinBox();
  xSpin_->setRange(0, 63);
  ySpin_ = new QSpinBox();
  ySpin_->setRange(-32, 31);
  vSpin_ = new QSpinBox();
  vSpin_->setRange(0, 255);
  mSpin_ = new QSpinBox();
  mSpin_->setRange(0, 3);
  sSpin_ = new QSpinBox();
  sSpin_->setRange(0, 3);
  aSpin_ = new QDoubleSpinBox();
  aSpin_->setRange(-12.8, 12.7);
  aSpin_->setDecimals(1);
  aSpin_->setSingleStep(0.1);
  pSpin_ = new QSpinBox();
  pSpin_->setRange(0, 130);
  rSpin_ = new QSpinBox();
  rSpin_->setRange(0, 65535);

  dataGrid->addWidget(new QLabel("X"), 0, 0);
  dataGrid->addWidget(xSpin_, 0, 1);
  dataGrid->addWidget(new QLabel("Y"), 0, 2);
  dataGrid->addWidget(ySpin_, 0, 3);
  dataGrid->addWidget(new QLabel("V"), 1, 0);
  dataGrid->addWidget(vSpin_, 1, 1);
  dataGrid->addWidget(new QLabel("M"), 1, 2);
  dataGrid->addWidget(mSpin_, 1, 3);
  dataGrid->addWidget(new QLabel("S"), 2, 0);
  dataGrid->addWidget(sSpin_, 2, 1);
  dataGrid->addWidget(new QLabel("A"), 2, 2);
  dataGrid->addWidget(aSpin_, 2, 3);
  dataGrid->addWidget(new QLabel("P"), 3, 0);
  dataGrid->addWidget(pSpin_, 3, 1);
  dataGrid->addWidget(new QLabel("R"), 3, 2);
  dataGrid->addWidget(rSpin_, 3, 3);

  auto* controls = new QHBoxLayout();
  startStopButton_ = new QPushButton("Start 1 Hz sending");
  statusLabel_ = new QLabel("Status: stopped");
  controls->addWidget(startStopButton_);
  controls->addWidget(statusLabel_, 1);
  connect(startStopButton_, &QPushButton::clicked, this, &ClientWindow::onStartStopClicked);

  lastReplyLabel_ = new QLabel("Last reply: (none)");
  logLabel_ = new QLabel();
  logLabel_->setWordWrap(true);
  logLabel_->setMinimumHeight(80);
  logLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);

  root->addWidget(netGroup);
  root->addWidget(dataGroup);
  root->addLayout(controls);
  root->addWidget(lastReplyLabel_);
  root->addWidget(logLabel_);

  setCentralWidget(central);
  setWindowTitle("TestQuest GUI Client");
  resize(520, 500);
}

testquest::ClientInputs ClientWindow::readInputs() const {
  testquest::ClientInputs in;
  in.x = xSpin_->value();
  in.y = ySpin_->value();
  in.v = vSpin_->value();
  in.m = mSpin_->value();
  in.s = sSpin_->value();
  in.a = aSpin_->value();
  in.p = pSpin_->value();
  in.r = static_cast<uint16_t>(rSpin_->value());
  return in;
}

void ClientWindow::setRunning(bool running) {
  running_ = running;
  serverIpEdit_->setEnabled(!running);
  serverPortSpin_->setEnabled(!running);
  localPortSpin_->setEnabled(!running);

  startStopButton_->setText(running ? "Stop" : "Start 1 Hz sending");
  statusLabel_->setText(running ? "Status: running" : "Status: stopped");
}

void ClientWindow::appendLog(const QString& line) {
  const QString now = QDateTime::currentDateTime().toString("hh:mm:ss");
  const QString oldText = logLabel_->text();
  const QString combined = QString("[%1] %2\n%3").arg(now, line, oldText);
  logLabel_->setText(combined.left(2000));
}

void ClientWindow::onStartStopClicked() {
  if (running_) {
    timer_->stop();
    socket_->close();
    setRunning(false);
    return;
  }

  QHostAddress localAddr(QHostAddress::AnyIPv4);
  if (!socket_->bind(localAddr, static_cast<quint16>(localPortSpin_->value()))) {
    QMessageBox::critical(this, "Bind error", "Cannot bind UDP local port.");
    return;
  }

  setRunning(true);
  timer_->start();
  onTimerTick();
}

void ClientWindow::onTimerTick() {
  const QHostAddress serverAddr(serverIpEdit_->text());
  if (serverAddr.isNull()) {
    appendLog("Invalid server IP");
    return;
  }

  const auto payloadOpt = testquest::serializeClientInputs(readInputs());
  if (!payloadOpt) {
    appendLog("Failed to serialize payload.");
    return;
  }
  const auto& payload = *payloadOpt;

  const qint64 sent = socket_->writeDatagram(reinterpret_cast<const char*>(payload.data()),
                                             static_cast<qint64>(payload.size()),
                                             serverAddr,
                                             static_cast<quint16>(serverPortSpin_->value()));
  if (sent != static_cast<qint64>(payload.size())) {
    appendLog("UDP send failed.");
  } else {
    appendLog("Packet sent.");
  }
}

void ClientWindow::onSocketReadyRead() {
  while (socket_->hasPendingDatagrams()) {
    QByteArray datagram;
    datagram.resize(static_cast<int>(socket_->pendingDatagramSize()));
    QHostAddress from;
    quint16 fromPort = 0;
    socket_->readDatagram(datagram.data(), datagram.size(), &from, &fromPort);

    if (datagram.size() != 2) {
      appendLog(QString("Invalid reply size=%1").arg(datagram.size()));
      continue;
    }
    const uint8_t id = static_cast<uint8_t>(datagram[0]);
    const uint8_t okFlag = static_cast<uint8_t>(datagram[1]);
    if (id != 0) {
      appendLog(QString("Unexpected reply id=%1").arg(id));
      continue;
    }

    const QString verdict = okFlag ? "CORRECT" : "INCORRECT";
    lastReplyLabel_->setText(QString("Last reply: %1 (%2:%3)")
                                 .arg(verdict, from.toString())
                                 .arg(fromPort));
    appendLog(QString("Reply received: %1").arg(verdict));
  }
}

