#include "Limits.h"
#include "Packet.h"

#include <array>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <deque>
#include <iostream>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <condition_variable>
#include <vector>

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

using testquest::DecodedValues;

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

sockaddr_in resolveBindAddr(const std::string& ip, uint16_t port) {
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(port);
  if (ip == "0.0.0.0") {
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    return addr;
  }
  if (::inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) != 1) {
    throw std::runtime_error("Invalid IPv4 address: " + ip);
  }
  return addr;
}

struct Job {
  std::array<uint8_t, 8> bytes{};
  sockaddr_in clientAddr{};
};

class JobQueue {
public:
  void push(Job j) {
    {
      std::lock_guard<std::mutex> lk(m_);
      q_.push_back(std::move(j));
    }
    cv_.notify_one();
  }

  Job pop() {
    std::unique_lock<std::mutex> lk(m_);
    cv_.wait(lk, [&] { return !q_.empty(); });
    Job j = std::move(q_.front());
    q_.pop_front();
    return j;
  }

private:
  std::mutex m_;
  std::condition_variable cv_;
  std::deque<Job> q_;
};

bool isWithinLimits(const DecodedValues& v, const testquest::Limits& lim) {
  auto within = [](double x, double mn, double mx) {
    return x >= mn && x <= mx;
  };
  return within(v.x, lim.x.min, lim.x.max) &&
         within(v.y, lim.y.min, lim.y.max) &&
         within(v.v, lim.v.min, lim.v.max) &&
         within(v.m, lim.m.min, lim.m.max) &&
         within(v.s, lim.s.min, lim.s.max) &&
         within(v.a, lim.a.min, lim.a.max) &&
         within(v.p, lim.p.min, lim.p.max);
}

} // namespace

int main(int argc, char** argv) {
  try {
    if (hasFlag(argc, argv, "--help")) {
      std::cout << "Usage: testquest_server --listen-port PORT [--listen-ip IP] [--limits path] [--workers N]\n";
      return 0;
    }

    auto listenPortOpt = getOpt(argc, argv, "--listen-port");
    if (!listenPortOpt) {
      std::cerr << "Missing required arg: --listen-port\n";
      return 2;
    }

    const uint16_t listenPort = parseU16(*listenPortOpt);
    const std::string listenIp = getOpt(argc, argv, "--listen-ip").value_or("0.0.0.0");
    const std::string limitsPath = getOpt(argc, argv, "--limits").value_or("limits.json");
    const int workers = std::max(1, std::stoi(getOpt(argc, argv, "--workers").value_or("2")));

    const testquest::Limits limits = testquest::loadLimitsJson(limitsPath);

    int fd = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
      throw std::runtime_error("socket() failed: " + std::string(std::strerror(errno)));
    }

    sockaddr_in bindAddr = resolveBindAddr(listenIp, listenPort);
    if (::bind(fd, reinterpret_cast<sockaddr*>(&bindAddr), sizeof(bindAddr)) < 0) {
      ::close(fd);
      throw std::runtime_error("bind() failed: " + std::string(std::strerror(errno)));
    }

    std::cout << "Server started on " << listenIp << ":" << listenPort
              << ", limits from " << limitsPath << ", workers=" << workers << "\n";

    JobQueue queue;

    std::vector<std::thread> threads;
    threads.reserve(static_cast<size_t>(workers));

    for (int i = 0; i < workers; ++i) {
      threads.emplace_back([&queue, fd, &limits] {
        while (true) {
          Job job = queue.pop();
          const DecodedValues v = testquest::deserializePacket(job.bytes.data());
          const bool ok = isWithinLimits(v, limits);

          std::array<uint8_t, 2> resp{};
          resp[0] = 0;
          resp[1] = ok ? 1 : 0;

          const ssize_t sent = ::sendto(fd, resp.data(), resp.size(), 0,
                                        reinterpret_cast<const sockaddr*>(&job.clientAddr),
                                        sizeof(job.clientAddr));
          (void)sent;
        }
      });
    }

    std::array<uint8_t, 8> buf{};
    while (true) {
      sockaddr_in clientAddr{};
      socklen_t clientLen = sizeof(clientAddr);
      ssize_t n = ::recvfrom(fd, buf.data(), buf.size(), 0,
                              reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);
      if (n < 0) {
        // socket interrupted or other error
        continue;
      }
      if (n != static_cast<ssize_t>(buf.size())) {
        continue; // ignore invalid packet sizes
      }

      Job job;
      job.bytes = buf;
      job.clientAddr = clientAddr;
      queue.push(std::move(job));
    }

    for (auto& t : threads) t.join();
    ::close(fd);
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << "\n";
    return 1;
  }
}

