#pragma once

#include "Limits.h"
#include "Packet.h"

#include <QMainWindow>
#include <map>

class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QUdpSocket;

class ServerWindow : public QMainWindow {
  Q_OBJECT

public:
  explicit ServerWindow(QWidget* parent = nullptr);

private slots:
  void onStartStopClicked();
  void onSocketReadyRead();

private:
  struct ClientStats {
    int errors = 0;
  };

  void buildUi();
  void appendLog(const QString& text);
  void refreshClientsTable();
  bool validate(const testquest::DecodedValues& v) const;

  bool running_ = false;
  testquest::Limits limits_{};
  bool limitsLoaded_ = false;
  QUdpSocket* socket_ = nullptr;

  QLineEdit* listenIpEdit_ = nullptr;
  QSpinBox* listenPortSpin_ = nullptr;
  QLineEdit* limitsPathEdit_ = nullptr;
  QPushButton* startStopButton_ = nullptr;
  QLabel* statusLabel_ = nullptr;
  QLabel* logLabel_ = nullptr;
  QTableWidget* clientsTable_ = nullptr;

  // key = ip string
  std::map<QString, ClientStats> stats_;
};

