#include "Packet.h"

#include <array>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>

#include <netdb.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <arpa/inet.h>
#include <unistd.h>

using testquest::ClientInputs;

namespace {

std::optional<std::string> getOpt(int argc, char** argv, const std::string& key) {
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == key && i + 1 < argc) {
      return std::string(argv[i + 1]);
    }
  }
  return std::nullopt;
}

bool hasFlag(int argc, char** argv, const std::string& key) {
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == key) return true;
  }
  return false;
}

uint16_t parseU16(const std::string& s) {
  long long v = 0;
  try {
    size_t idx = 0;
    v = std::stoll(s, &idx, 10);
    if (idx != s.size()) throw std::runtime_error("bad");
  } catch (...) {
    throw std::runtime_error("Invalid number: " + s);
  }
  if (v < 0 || v > 65535) throw std::runtime_error("Out of range: " + s);
  return static_cast<uint16_t>(v);
}

int bindAndGetSocket(uint16_t localPort) {
  int fd = ::socket(AF_INET, SOCK_DGRAM, 0);
  if (fd < 0) {
    throw std::runtime_error("socket() failed: " + std::string(std::strerror(errno)));
  }

  if (localPort != 0 || true) {
    // Если localPort==0, bind укажем тоже (получим эфемерный порт).
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(localPort);
    if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
      ::close(fd);
      throw std::runtime_error("bind() failed: " + std::string(std::strerror(errno)));
    }
  }

  return fd;
}

sockaddr_in resolveIPv4(const std::string& ip, uint16_t port) {
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(port);
  if (::inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) != 1) {
    throw std::runtime_error("Invalid IPv4 address: " + ip);
  }
  return addr;
}

void setRecvTimeoutMs(int fd, int timeoutMs) {
  timeval tv{};
  tv.tv_sec = timeoutMs / 1000;
  tv.tv_usec = (timeoutMs % 1000) * 1000;
  ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
}

} // namespace

int main(int argc, char** argv) {
  try {
    if (hasFlag(argc, argv, "--help")) {
      std::cout << "Usage: testquest_client --server-ip IP --server-port PORT --local-port PORT "
                   "[--timeout-ms MS]\n";
      return 0;
    }

    auto serverIpOpt = getOpt(argc, argv, "--server-ip");
    auto serverPortOpt = getOpt(argc, argv, "--server-port");
    auto localPortOpt = getOpt(argc, argv, "--local-port");

    if (!serverIpOpt || !serverPortOpt) {
      std::cerr << "Missing required args: --server-ip, --server-port\n";
      return 2;
    }

    const std::string serverIp = *serverIpOpt;
    const uint16_t serverPort = parseU16(*serverPortOpt);
    const uint16_t localPort = localPortOpt ? parseU16(*localPortOpt) : 0;

    int timeoutMs = 3000;
    if (auto t = getOpt(argc, argv, "--timeout-ms")) {
      timeoutMs = std::stoi(*t);
      if (timeoutMs <= 0) throw std::runtime_error("--timeout-ms must be positive");
    }

    int fd = bindAndGetSocket(localPort);
    setRecvTimeoutMs(fd, timeoutMs);

    sockaddr_in serverAddr = resolveIPv4(serverIp, serverPort);

    ClientInputs in;
    std::cout << "Enter X (0..63): ";
    std::cin >> in.x;
    std::cout << "Enter Y (-32..31): ";
    std::cin >> in.y;
    std::cout << "Enter V (0..255): ";
    std::cin >> in.v;
    std::cout << "Enter M (0..3): ";
    std::cin >> in.m;
    std::cout << "Enter S (0..3): ";
    std::cin >> in.s;
    std::cout << "Enter A (-12.8..12.7), step 0.1: ";
    std::cin >> in.a;
    std::cout << "Enter P (0..130): ";
    std::cin >> in.p;
    std::cout << "Enter R (0..65535): ";
    std::cin >> in.r;

    auto payloadOpt = testquest::serializeClientInputs(in);
    if (!payloadOpt) {
      std::cerr << "Cannot pack inputs into required bit fields.\n";
      ::close(fd);
      return 3;
    }

    const auto payload = *payloadOpt;

    ssize_t sent = ::sendto(fd, payload.data(), payload.size(), 0,
                              reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr));
    if (sent < 0) {
      ::close(fd);
      throw std::runtime_error("sendto() failed: " + std::string(std::strerror(errno)));
    }

    std::array<uint8_t, 2> resp{};
    sockaddr_in from{};
    socklen_t fromLen = sizeof(from);
    ssize_t recvd = ::recvfrom(fd, resp.data(), resp.size(), 0,
                                reinterpret_cast<sockaddr*>(&from), &fromLen);

    if (recvd < 0) {
      ::close(fd);
      if (errno == EAGAIN || errno == EWOULDBLOCK) {
        std::cerr << "Timeout waiting for server response.\n";
        return 4;
      }
      throw std::runtime_error("recvfrom() failed: " + std::string(std::strerror(errno)));
    }

    if (recvd != static_cast<ssize_t>(resp.size())) {
      std::cerr << "Unexpected response size: " << recvd << "\n";
      ::close(fd);
      return 5;
    }

    if (resp[0] != 0) {
      std::cerr << "Unexpected message id: " << static_cast<int>(resp[0]) << "\n";
      ::close(fd);
      return 6;
    }

    const bool ok = resp[1] != 0;
    std::cout << "Server ответ: " << (ok ? "КОРРЕКТНЫЕ данные" : "НЕКОРРЕКТНЫЕ данные") << "\n";

    ::close(fd);
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << "\n";
    return 1;
  }
}

