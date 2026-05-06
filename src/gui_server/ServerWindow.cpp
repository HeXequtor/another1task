#include "ServerWindow.h"

#include "Packet.h"

#include <QDateTime>
#include <QFormLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QHostAddress>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QUdpSocket>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <array>
#include <vector>

ServerWindow::ServerWindow(QWidget* parent) : QMainWindow(parent) {
  buildUi();

  socket_ = new QUdpSocket(this);
  connect(socket_, &QUdpSocket::readyRead, this, &ServerWindow::onSocketReadyRead);
}

void ServerWindow::buildUi() {
  auto* central = new QWidget(this);
  auto* root = new QVBoxLayout(central);

  auto* netGroup = new QGroupBox("Server settings");
  auto* netForm = new QFormLayout(netGroup);
  listenIpEdit_ = new QLineEdit("0.0.0.0");
  listenPortSpin_ = new QSpinBox();
  listenPortSpin_->setRange(1, 65535);
  listenPortSpin_->setValue(9000);
  limitsPathEdit_ = new QLineEdit("limits.json");
  netForm->addRow("Listen IP", listenIpEdit_);
  netForm->addRow("Listen port", listenPortSpin_);
  netForm->addRow("limits.json path", limitsPathEdit_);

  auto* controls = new QHBoxLayout();
  startStopButton_ = new QPushButton("Start server");
  statusLabel_ = new QLabel("Status: stopped");
  controls->addWidget(startStopButton_);
  controls->addWidget(statusLabel_, 1);
  connect(startStopButton_, &QPushButton::clicked, this, &ServerWindow::onStartStopClicked);

  clientsTable_ = new QTableWidget(0, 2, this);
  clientsTable_->setHorizontalHeaderLabels({"Client IP", "Errors"});
  clientsTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  clientsTable_->setSortingEnabled(false);

  logLabel_ = new QLabel();
  logLabel_->setWordWrap(true);
  logLabel_->setMinimumHeight(100);
  logLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);

  root->addWidget(netGroup);
  root->addLayout(controls);
  root->addWidget(new QLabel("Clients sorted by error count:"));
  root->addWidget(clientsTable_);
  root->addWidget(new QLabel("Log:"));
  root->addWidget(logLabel_);

  setCentralWidget(central);
  setWindowTitle("TestQuest GUI Server");
  resize(640, 560);
}

void ServerWindow::appendLog(const QString& text) {
  const QString now = QDateTime::currentDateTime().toString("hh:mm:ss");
  const QString oldText = logLabel_->text();
  const QString combined = QString("[%1] %2\n%3").arg(now, text, oldText);
  logLabel_->setText(combined.left(3000));
}

bool ServerWindow::validate(const testquest::DecodedValues& v) const {
  if (!limitsLoaded_) return false;
  auto within = [](double value, double mn, double mx) {
    return value >= mn && value <= mx;
  };
  return within(v.x, limits_.x.min, limits_.x.max) &&
         within(v.y, limits_.y.min, limits_.y.max) &&
         within(v.v, limits_.v.min, limits_.v.max) &&
         within(v.m, limits_.m.min, limits_.m.max) &&
         within(v.s, limits_.s.min, limits_.s.max) &&
         within(v.a, limits_.a.min, limits_.a.max) &&
         within(v.p, limits_.p.min, limits_.p.max);
}

void ServerWindow::refreshClientsTable() {
  std::vector<std::pair<QString, ClientStats>> rows(stats_.begin(), stats_.end());
  std::sort(rows.begin(), rows.end(), [](const auto& l, const auto& r) {
    if (l.second.errors != r.second.errors) return l.second.errors > r.second.errors;
    return l.first < r.first;
  });

  clientsTable_->setRowCount(static_cast<int>(rows.size()));
  for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
    clientsTable_->setItem(i, 0, new QTableWidgetItem(rows[static_cast<size_t>(i)].first));
    clientsTable_->setItem(i, 1, new QTableWidgetItem(QString::number(rows[static_cast<size_t>(i)].second.errors)));
  }
}

void ServerWindow::onStartStopClicked() {
  if (running_) {
    socket_->close();
    running_ = false;
    listenIpEdit_->setEnabled(true);
    listenPortSpin_->setEnabled(true);
    limitsPathEdit_->setEnabled(true);
    startStopButton_->setText("Start server");
    statusLabel_->setText("Status: stopped");
    appendLog("Server stopped");
    return;
  }

  try {
    limits_ = testquest::loadLimitsJson(limitsPathEdit_->text().toStdString());
    limitsLoaded_ = true;
  } catch (const std::exception& e) {
    QMessageBox::critical(this, "limits.json error", e.what());
    return;
  }

  QHostAddress addr(listenIpEdit_->text());
  if (addr.isNull()) {
    QMessageBox::critical(this, "Address error", "Invalid listen IP.");
    return;
  }

  if (!socket_->bind(addr, static_cast<quint16>(listenPortSpin_->value()))) {
    QMessageBox::critical(this, "Bind error", "Cannot bind UDP socket.");
    return;
  }

  running_ = true;
  listenIpEdit_->setEnabled(false);
  listenPortSpin_->setEnabled(false);
  limitsPathEdit_->setEnabled(false);
  startStopButton_->setText("Stop server");
  statusLabel_->setText("Status: running");
  appendLog("Server started");
}

void ServerWindow::onSocketReadyRead() {
  while (socket_->hasPendingDatagrams()) {
    QByteArray datagram;
    datagram.resize(static_cast<int>(socket_->pendingDatagramSize()));
    QHostAddress clientAddr;
    quint16 clientPort = 0;
    socket_->readDatagram(datagram.data(), datagram.size(), &clientAddr, &clientPort);

    if (datagram.size() != 8) {
      appendLog(QString("Ignored datagram with invalid size=%1").arg(datagram.size()));
      continue;
    }

    std::array<uint8_t, 8> bytes{};
    for (int i = 0; i < 8; ++i) {
      bytes[static_cast<size_t>(i)] = static_cast<uint8_t>(datagram[i]);
    }
    const auto decoded = testquest::deserializePacket(bytes.data());
    const bool ok = validate(decoded);

    const QString ip = clientAddr.toString();
    auto& st = stats_[ip];
    if (!ok) {
      st.errors += 1;
    }
    refreshClientsTable();

    std::array<char, 2> reply{static_cast<char>(0), static_cast<char>(ok ? 1 : 0)};
    socket_->writeDatagram(reply.data(), static_cast<qint64>(reply.size()), clientAddr, clientPort);

    appendLog(QString("From %1:%2 -> %3").arg(ip).arg(clientPort).arg(ok ? "CORRECT" : "INCORRECT"));
  }
}

