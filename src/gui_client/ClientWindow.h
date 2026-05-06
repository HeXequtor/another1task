#pragma once

#include "Packet.h"

#include <QHostAddress>
#include <QMainWindow>

class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QDoubleSpinBox;
class QTimer;
class QUdpSocket;

class ClientWindow : public QMainWindow {
  Q_OBJECT

public:
  explicit ClientWindow(QWidget* parent = nullptr);

private slots:
  void onStartStopClicked();
  void onTimerTick();
  void onSocketReadyRead();

private:
  void buildUi();
  testquest::ClientInputs readInputs() const;
  void setRunning(bool running);
  void appendLog(const QString& line);

  bool running_ = false;
  QTimer* timer_ = nullptr;
  QUdpSocket* socket_ = nullptr;

  QLineEdit* serverIpEdit_ = nullptr;
  QSpinBox* serverPortSpin_ = nullptr;
  QSpinBox* localPortSpin_ = nullptr;

  QSpinBox* xSpin_ = nullptr;
  QSpinBox* ySpin_ = nullptr;
  QSpinBox* vSpin_ = nullptr;
  QSpinBox* mSpin_ = nullptr;
  QSpinBox* sSpin_ = nullptr;
  QDoubleSpinBox* aSpin_ = nullptr;
  QSpinBox* pSpin_ = nullptr;
  QSpinBox* rSpin_ = nullptr;

  QPushButton* startStopButton_ = nullptr;
  QLabel* statusLabel_ = nullptr;
  QLabel* lastReplyLabel_ = nullptr;
  QLabel* logLabel_ = nullptr;
};

