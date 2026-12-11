/************************************************************************************************
 * @file   link_session.cpp
 *
 * @brief  A link cable connection to another emulator over TCP, link protocol 1.4
 *
 * @date   2026-12-11
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <cstddef>

/* Inter-component Headers */

/* Intra-component Headers */
#include "link_session.hpp"

static constexpr size_t PACKET_BYTES = 8U;
static constexpr u8 RUNNING = 0x01U; /**< Status flag, the emulator is running */

static void s_encode(const LinkPacket &packet, u8 *out) {
  out[0] = packet.command;
  out[1] = packet.b2;
  out[2] = packet.b3;
  out[3] = packet.b4;
  for (u32 i = 0U; i < 4U; i++) {
    out[4U + i] = static_cast<u8>(packet.timestamp >> (8U * i));
  }
}

static LinkPacket s_decode(const u8 *in) {
  LinkPacket packet;
  packet.command = in[0];
  packet.b2 = in[1];
  packet.b3 = in[2];
  packet.b4 = in[3];
  for (u32 i = 0U; i < 4U; i++) {
    packet.timestamp |= static_cast<u32>(in[4U + i]) << (8U * i);
  }
  return packet;
}

bool LinkSession::host(u16 port) {
  stop();
  if (!listener.listen(port)) {
    post("Couldn't host on port " + std::to_string(port) + ", is it in use?");
    return false;
  }
  state = LinkState::Hosting;
  return true;
}

void LinkSession::join(const std::string &address, u16 port) {
  stop();
  peer = address;
  if (!connection.connect(address, port)) {
    post("Couldn't find " + address);
    return;
  }
  state = LinkState::Connecting;
  set_deadline(DIAL_SECONDS);
}

void LinkSession::accept_incoming() {
  if (state != LinkState::Incoming) {
    return;
  }
  connection = std::move(caller);
  state = LinkState::Handshake;
  set_deadline(DIAL_SECONDS);
  send_version();
}

void LinkSession::reject_incoming() {
  if (state != LinkState::Incoming) {
    return;
  }
  caller.close();
  state = LinkState::Hosting;
  post("Declined " + peer);
}

void LinkSession::stop() {
  listener.close();
  caller.close();
  connection.close();
  received.clear();
  inbox.clear();
  state = LinkState::Off;
}

void LinkSession::update() {
  take_callers();
  switch (state) {
    case LinkState::Incoming:
      if (past_deadline()) {
        reject_incoming();
      }
      break;
    case LinkState::Connecting:
      finish_dialling();
      break;
    case LinkState::Handshake:
    case LinkState::Linked:
      read_packets();
      break;
    default:
      break;
  }
}

void LinkSession::wait(u32 timeout_ms) {
  if (state == LinkState::Linked && inbox.empty()) {
    connection.wait_readable(timeout_ms);
  }
  update();
}

void LinkSession::take_callers() {
  if (!listener.is_open()) {
    return;
  }

  /* One player at a time, anyone else is hung up on straight away */
  std::string address;
  for (TcpSocket call = listener.accept(address); call.is_open(); call = listener.accept(address)) {
    if (state != LinkState::Hosting) {
      continue;
    }
    caller = std::move(call);
    peer = address;
    state = LinkState::Incoming;
    set_deadline(ANSWER_SECONDS);
    post(address + " wants to link");
  }
}

void LinkSession::finish_dialling() {
  switch (connection.connect_status()) {
    case ConnectStatus::Connected:
      state = LinkState::Handshake;
      set_deadline(ANSWER_SECONDS);
      send_version();
      post("Waiting for " + peer + " to accept");
      break;
    case ConnectStatus::Failed:
      drop("Couldn't reach " + peer);
      break;
    default:
      if (past_deadline()) {
        drop("No answer from " + peer);
      }
      break;
  }
}

void LinkSession::read_packets() {
  u8 chunk[512];
  for (long got = connection.receive(chunk, sizeof(chunk)); got != 0; got = connection.receive(chunk, sizeof(chunk))) {
    if (got < 0) {
      drop(state == LinkState::Linked ? peer + " disconnected" : peer + " declined or hung up");
      return;
    }
    received.insert(received.end(), chunk, chunk + got);
  }

  size_t whole = received.size() - received.size() % PACKET_BYTES;
  for (size_t offset = 0U; offset < whole && state != LinkState::Off; offset += PACKET_BYTES) {
    LinkPacket packet = s_decode(&received[offset]);
    if (state == LinkState::Handshake) {
      handle_handshake(packet);
    } else if (packet.command == link_command::WANT_DISCONNECT) {
      drop(peer + " disconnected");
    } else if (packet.command != link_command::VERSION) {
      inbox.push_back(packet);
    }
  }
  if (state == LinkState::Off || state == LinkState::Hosting) {
    return;
  }
  received.erase(received.begin(), received.begin() + static_cast<std::ptrdiff_t>(whole));

  if (inbox.size() > MAX_QUEUED) {
    drop(peer + " sent too much data");
  } else if (state == LinkState::Handshake && past_deadline()) {
    drop("No answer from " + peer);
  }
}

void LinkSession::handle_handshake(const LinkPacket &packet) {
  if (packet.command != link_command::VERSION || packet.b2 != 1U || packet.b3 != 4U || packet.b4 != 0U) {
    drop(peer + " isn't a compatible link cable");
    return;
  }

  LinkPacket status;
  status.command = link_command::STATUS;
  status.b2 = RUNNING;
  state = LinkState::Linked;
  send(status);
  post("Linked with " + peer);
}

void LinkSession::send_version() {
  u8 bytes[PACKET_BYTES];
  s_encode({ link_command::VERSION, 1U, 4U, 0U, 0U }, bytes);
  if (!connection.send_all(bytes, sizeof(bytes))) {
    drop("Lost the connection to " + peer);
  }
}

bool LinkSession::send(const LinkPacket &packet) {
  if (state != LinkState::Linked) {
    return false;
  }
  u8 bytes[PACKET_BYTES];
  s_encode(packet, bytes);
  if (!connection.send_all(bytes, sizeof(bytes))) {
    drop("Lost the connection to " + peer);
    return false;
  }
  return true;
}

bool LinkSession::next(LinkPacket &packet) {
  if (inbox.empty()) {
    return false;
  }
  packet = inbox.front();
  inbox.pop_front();
  return true;
}

bool LinkSession::take_event(std::string &text) {
  if (event.empty()) {
    return false;
  }
  text = std::move(event);
  event.clear();
  return true;
}

void LinkSession::drop(const std::string &why) {
  connection.close();
  caller.close();
  received.clear();
  inbox.clear();
  state = listener.is_open() ? LinkState::Hosting : LinkState::Off;
  post(why);
}

void LinkSession::set_deadline(u32 seconds) {
  deadline = Clock::now() + std::chrono::seconds(seconds);
}

bool LinkSession::past_deadline() const {
  return Clock::now() >= deadline;
}

void LinkSession::post(const std::string &text) {
  event = text;
}
