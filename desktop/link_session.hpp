#pragma once

/************************************************************************************************
 * @file   link_session.hpp
 *
 * @brief  A link cable connection to another emulator over TCP, link protocol 1.4
 *
 * @date   2026-12-11
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <chrono>
#include <deque>
#include <string>
#include <vector>

/* Inter-component Headers */
#include "common.hpp"

/* Intra-component Headers */
#include "tcp_socket.hpp"

/**
 * @defgroup LinkSession
 * @brief    Hosting, joining and the packet stream of a network link cable
 * @{
 */

/** @brief  One 8 byte packet, command then three bytes then a little endian timestamp */
struct LinkPacket {
  u8 command = 0U;    /**< One of the link_command values */
  u8 b2 = 0U;         /**< First argument */
  u8 b3 = 0U;         /**< Second argument */
  u8 b4 = 0U;         /**< Third argument */
  u32 timestamp = 0U; /**< Sender's clock in 2 MiHz ticks, 31 bits */
};

/** @brief  Packet commands of the link protocol */
namespace link_command {
constexpr u8 VERSION = 1U;           /**< Sent first by both sides, must be 1.4 */
constexpr u8 JOYPAD = 101U;          /**< Remote button press, ignored */
constexpr u8 SYNC1 = 104U;           /**< The master's byte and its clock */
constexpr u8 SYNC2 = 105U;           /**< The slave's byte back */
constexpr u8 SYNC3 = 106U;           /**< b2 = 1, nobody was listening, b2 = 0, a plain clock update */
constexpr u8 STATUS = 108U;          /**< Running and paused flags */
constexpr u8 WANT_DISCONNECT = 109U; /**< The other side is leaving on purpose */
}  // namespace link_command

/** @brief  Where a session is */
enum class LinkState {
  Off,        /**< Not hosting or joined */
  Hosting,    /**< Listening, nobody linked yet */
  Incoming,   /**< Someone dialled in, waiting for this player to accept or decline */
  Connecting, /**< Dialling a host */
  Handshake,  /**< Connected, waiting for the other side's version, which on a join means the host accepted */
  Linked,     /**< Packets flow */
};

/**
 * @class   LinkSession
 * @brief   One link to one other player, either side can host
 * @details Everything runs on the frame loop's thread and never blocks for long, call update() every frame.
 *          The host is asked about every caller and has to accept it. While a link is up or a request is
 *          waiting, further callers are hung up on. Both sides then swap version packets and a caller with
 *          the wrong version, or one that doesn't speak the protocol, is dropped. Packets aren't encrypted,
 *          they only carry the bytes the games exchange over the cable
 */
class LinkSession {
 public:
  static constexpr u16 DEFAULT_PORT = 8765U; /**< Port used when the player doesn't pick one */

  /**
   * @brief   Hang up and start listening for a player
   * @param   port TCP port, 0 lets the system pick one
   * @return  False if the port can't be opened
   */
  bool host(u16 port);

  /**
   * @brief   Hang up and dial a host
   * @param   address IPv4 address or host name
   * @param   port TCP port
   */
  void join(const std::string &address, u16 port);

  /** @brief  Let the waiting caller in */
  void accept_incoming();

  /** @brief  Turn the waiting caller away */
  void reject_incoming();

  /** @brief  Hang up and stop hosting */
  void stop();

  /** @brief  Take in callers, finish dialling and read packets, never blocks */
  void update();

  /**
   * @brief   Wait for the other side's next packet, then update()
   * @param   timeout_ms Longest wait, returns at once unless linked
   */
  void wait(u32 timeout_ms);

  /**
   * @brief   Send a packet if linked
   * @return  False if not linked, a broken connection drops the link
   */
  bool send(const LinkPacket &packet);

  /**
   * @brief   Take the oldest packet that arrived
   * @return  False if none is waiting
   */
  bool next(LinkPacket &packet);

  /**
   * @brief   Take the latest news worth showing, like a caller arriving or the link dropping
   * @return  False if nothing happened since the last call
   */
  bool take_event(std::string &text);

  /** @brief  Current state */
  LinkState get_state() const {
    return state;
  }

  /** @brief  Address of the other player, or of the caller while one is waiting */
  const std::string &get_peer() const {
    return peer;
  }

  /** @brief  Port being hosted on, 0 when not hosting */
  u16 get_port() const {
    return listener.local_port();
  }

 private:
  using Clock = std::chrono::steady_clock;

  static constexpr u32 ANSWER_SECONDS = 60U;  /**< How long a caller waits for the host to accept */
  static constexpr u32 DIAL_SECONDS = 10U;    /**< How long dialling may take */
  static constexpr size_t MAX_QUEUED = 1024U; /**< Packets held unread before the peer counts as flooding */

  void take_callers();
  void finish_dialling();
  void read_packets();
  void handle_handshake(const LinkPacket &packet);
  void send_version();
  void drop(const std::string &why);
  void set_deadline(u32 seconds);
  bool past_deadline() const;
  void post(const std::string &text);

  LinkState state = LinkState::Off; /**< Where the session is */
  TcpSocket listener;               /**< Open while hosting */
  TcpSocket connection;             /**< The other player */
  TcpSocket caller;                 /**< Waiting for accept_incoming() or reject_incoming() */
  std::string peer;                 /**< Other player's address */
  std::vector<u8> received;         /**< Bytes short of a whole packet */
  std::deque<LinkPacket> inbox;     /**< Whole packets not yet taken */
  Clock::time_point deadline;       /**< When the current wait gives up */
  std::string event;                /**< News for take_event() */
};

/** @} */
