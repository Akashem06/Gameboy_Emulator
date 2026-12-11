#pragma once

/************************************************************************************************
 * @file   tcp_socket.hpp
 *
 * @brief  Small non-blocking TCP socket over Winsock and POSIX sockets
 *
 * @date   2026-12-11
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <cstddef>
#include <cstdint>
#include <string>

/* Inter-component Headers */
#include "common.hpp"

/* Intra-component Headers */

/**
 * @defgroup TcpSocket
 * @brief    TCP for the network link cable
 * @{
 */

/** @brief  Progress of a connect() */
enum class ConnectStatus {
  Pending,   /**< Still dialling */
  Connected, /**< Ready to send and receive */
  Failed,    /**< Refused, unreachable or timed out */
};

/**
 * @class   TcpSocket
 * @brief   Owns one IPv4 TCP socket, listening or connected, always non-blocking
 * @details Everything returns at once, so the emulator can poll it from its frame loop. Connected sockets
 *          turn off Nagle's algorithm, link packets are 8 bytes and each one is waited on. Move only
 */
class TcpSocket {
 public:
  TcpSocket() = default;
  ~TcpSocket();
  TcpSocket(TcpSocket &&other) noexcept;
  TcpSocket &operator=(TcpSocket &&other) noexcept;
  TcpSocket(const TcpSocket &) = delete;
  TcpSocket &operator=(const TcpSocket &) = delete;

  /**
   * @brief   Listen on every network interface
   * @param   port TCP port, 0 lets the system pick one, see local_port()
   * @return  False if the port is taken or sockets aren't available
   */
  bool listen(u16 port);

  /**
   * @brief   Take the next waiting connection off a listening socket
   * @param   peer Receives the caller's IPv4 address
   * @return  The connection, or a closed socket if nobody is waiting
   */
  TcpSocket accept(std::string &peer);

  /**
   * @brief   Start dialling a host, finish with connect_status()
   * @param   host IPv4 address or a name to look up, the lookup itself can block briefly
   * @param   port TCP port
   * @return  False if the name doesn't resolve or the socket couldn't be made
   */
  bool connect(const std::string &host, u16 port);

  /** @brief  Check on a connect() without waiting */
  ConnectStatus connect_status();

  /**
   * @brief   Send everything, waiting briefly if the send buffer is full
   * @return  False if the connection broke
   */
  bool send_all(const u8 *data, size_t length);

  /**
   * @brief   Read whatever has arrived
   * @return  Bytes read, 0 if nothing is waiting, -1 once the connection closed or broke
   */
  long receive(u8 *buffer, size_t capacity);

  /**
   * @brief   Wait until data or a connection arrives
   * @param   timeout_ms Longest wait
   * @return  True if something is ready
   */
  bool wait_readable(u32 timeout_ms);

  /** @brief  Close the socket, safe to call twice */
  void close();

  /** @brief  True while the socket is open */
  bool is_open() const {
    return handle != INVALID;
  }

  /** @brief  Port the socket is bound to, useful after listen(0) */
  u16 local_port() const;

  /**
   * @brief   This computer's address on its local network, the one other players on the same Wi-Fi dial
   * @details Asks the routing table which interface reaches the internet. Nothing is sent
   * @return  Dotted IPv4 address, 127.0.0.1 if there is no network
   */
  static std::string local_address();

 private:
  static constexpr intptr_t INVALID = -1; /**< No socket */

  explicit TcpSocket(intptr_t h) : handle(h) {}
  bool open_socket(int type);

  intptr_t handle = INVALID; /**< Native socket, a SOCKET on Windows and a descriptor elsewhere */
};

/** @} */
