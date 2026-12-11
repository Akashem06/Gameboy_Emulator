/************************************************************************************************
 * @file   tcp_socket.cpp
 *
 * @brief  Small non-blocking TCP socket over Winsock and POSIX sockets
 *
 * @date   2026-12-11
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#endif

#include <cstring>

/* Inter-component Headers */

/* Intra-component Headers */
#include "tcp_socket.hpp"

#ifdef _WIN32
using NativeSocket = SOCKET;
using pollfd_t = WSAPOLLFD;
static int s_poll(pollfd_t *fds, unsigned count, int timeout) {
  return WSAPoll(fds, count, timeout);
}
static void s_close(NativeSocket s) {
  closesocket(s);
}
static bool s_would_block() {
  int error = WSAGetLastError();
  return error == WSAEWOULDBLOCK || error == WSAEINPROGRESS;
}
static constexpr int SEND_FLAGS = 0;
#else
using NativeSocket = int;
using pollfd_t = pollfd;
static int s_poll(pollfd_t *fds, unsigned count, int timeout) {
  return poll(fds, count, timeout);
}
static void s_close(NativeSocket s) {
  ::close(s);
}
static bool s_would_block() {
  return errno == EWOULDBLOCK || errno == EAGAIN || errno == EINPROGRESS;
}
static constexpr int SEND_FLAGS = MSG_NOSIGNAL;  // A dropped peer returns an error instead of killing us with SIGPIPE
#endif

static constexpr u32 SEND_WAIT_MS = 1000U; /**< Longest send_all() waits on a full send buffer */

/* Winsock needs starting once per process, POSIX sockets need nothing */
static bool s_startup() {
#ifdef _WIN32
  static bool started = [] {
    WSADATA data;
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
  }();
  return started;
#else
  return true;
#endif
}

static NativeSocket s_native(intptr_t handle) {
  return static_cast<NativeSocket>(handle);
}

static void s_set_non_blocking(NativeSocket s) {
#ifdef _WIN32
  u_long on = 1;
  ioctlsocket(s, FIONBIO, &on);
#else
  fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#endif
}

static void s_set_no_delay(NativeSocket s) {
  int on = 1;
  setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char *>(&on), sizeof(on));
}

static bool s_poll_one(intptr_t handle, short events, u32 timeout_ms) {
  pollfd_t fd = {};
  fd.fd = s_native(handle);
  fd.events = events;
  return s_poll(&fd, 1U, static_cast<int>(timeout_ms)) > 0 && (fd.revents & (events | POLLERR | POLLHUP)) != 0;
}

TcpSocket::~TcpSocket() {
  close();
}

TcpSocket::TcpSocket(TcpSocket &&other) noexcept : handle(other.handle) {
  other.handle = INVALID;
}

TcpSocket &TcpSocket::operator=(TcpSocket &&other) noexcept {
  if (this != &other) {
    close();
    handle = other.handle;
    other.handle = INVALID;
  }
  return *this;
}

bool TcpSocket::open_socket(int type) {
  close();
  if (!s_startup()) {
    return false;
  }
  NativeSocket s = socket(AF_INET, type, 0);
#ifdef _WIN32
  if (s == INVALID_SOCKET) {
    return false;
  }
#else
  if (s < 0) {
    return false;
  }
#endif
  handle = static_cast<intptr_t>(s);
  return true;
}

bool TcpSocket::listen(u16 port) {
  if (!open_socket(SOCK_STREAM)) {
    return false;
  }

  int on = 1;
  setsockopt(s_native(handle), SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char *>(&on), sizeof(on));
  sockaddr_in address = {};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_ANY);
  address.sin_port = htons(port);
  if (bind(s_native(handle), reinterpret_cast<sockaddr *>(&address), sizeof(address)) != 0 || ::listen(s_native(handle), 4) != 0) {
    close();
    return false;
  }
  s_set_non_blocking(s_native(handle));
  return true;
}

TcpSocket TcpSocket::accept(std::string &peer) {
  sockaddr_in address = {};
  socklen_t length = sizeof(address);
  NativeSocket s = ::accept(s_native(handle), reinterpret_cast<sockaddr *>(&address), &length);
#ifdef _WIN32
  if (s == INVALID_SOCKET) {
    return TcpSocket();
  }
#else
  if (s < 0) {
    return TcpSocket();
  }
#endif

  char text[INET_ADDRSTRLEN] = {};
  inet_ntop(AF_INET, &address.sin_addr, text, sizeof(text));
  peer = text;
  s_set_non_blocking(s);
  s_set_no_delay(s);
  return TcpSocket(static_cast<intptr_t>(s));
}

bool TcpSocket::connect(const std::string &host, u16 port) {
  if (!open_socket(SOCK_STREAM)) {
    return false;
  }

  addrinfo hints = {};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  addrinfo *found = nullptr;
  if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &found) != 0 || found == nullptr) {
    close();
    return false;
  }

  s_set_non_blocking(s_native(handle));
  s_set_no_delay(s_native(handle));
  int result = ::connect(s_native(handle), found->ai_addr, static_cast<socklen_t>(found->ai_addrlen));
  freeaddrinfo(found);
  if (result != 0 && !s_would_block()) {
    close();
    return false;
  }
  return true;
}

ConnectStatus TcpSocket::connect_status() {
  if (!is_open()) {
    return ConnectStatus::Failed;
  }
  if (!s_poll_one(handle, POLLOUT, 0U)) {
    return ConnectStatus::Pending;
  }

  int error = 0;
  socklen_t length = sizeof(error);
  getsockopt(s_native(handle), SOL_SOCKET, SO_ERROR, reinterpret_cast<char *>(&error), &length);
  return error == 0 ? ConnectStatus::Connected : ConnectStatus::Failed;
}

bool TcpSocket::send_all(const u8 *data, size_t length) {
  while (length > 0U && is_open()) {
    long sent = static_cast<long>(::send(s_native(handle), reinterpret_cast<const char *>(data), static_cast<int>(length), SEND_FLAGS));
    if (sent > 0) {
      data += sent;
      length -= static_cast<size_t>(sent);
    } else if (sent < 0 && s_would_block()) {
      if (!s_poll_one(handle, POLLOUT, SEND_WAIT_MS)) {
        return false;
      }
    } else {
      return false;
    }
  }
  return length == 0U;
}

long TcpSocket::receive(u8 *buffer, size_t capacity) {
  if (!is_open()) {
    return -1;
  }
  long got = static_cast<long>(::recv(s_native(handle), reinterpret_cast<char *>(buffer), static_cast<int>(capacity), 0));
  if (got > 0) {
    return got;
  }
  return got < 0 && s_would_block() ? 0 : -1;
}

bool TcpSocket::wait_readable(u32 timeout_ms) {
  return is_open() && s_poll_one(handle, POLLIN, timeout_ms);
}

void TcpSocket::close() {
  if (is_open()) {
    s_close(s_native(handle));
    handle = INVALID;
  }
}

u16 TcpSocket::local_port() const {
  sockaddr_in address = {};
  socklen_t length = sizeof(address);
  if (!is_open() || getsockname(s_native(handle), reinterpret_cast<sockaddr *>(&address), &length) != 0) {
    return 0U;
  }
  return ntohs(address.sin_port);
}

std::string TcpSocket::local_address() {
  /* Connecting a UDP socket only picks a route, so this learns the outgoing interface without sending */
  TcpSocket probe;
  if (!probe.open_socket(SOCK_DGRAM)) {
    return "127.0.0.1";
  }

  sockaddr_in target = {};
  target.sin_family = AF_INET;
  target.sin_port = htons(9U);
  inet_pton(AF_INET, "192.0.2.1", &target.sin_addr);  // TEST-NET-1, never answers
  sockaddr_in self = {};
  socklen_t length = sizeof(self);
  if (::connect(s_native(probe.handle), reinterpret_cast<sockaddr *>(&target), sizeof(target)) != 0 ||
      getsockname(s_native(probe.handle), reinterpret_cast<sockaddr *>(&self), &length) != 0) {
    return "127.0.0.1";
  }

  char text[INET_ADDRSTRLEN] = {};
  inet_ntop(AF_INET, &self.sin_addr, text, sizeof(text));
  return text;
}
