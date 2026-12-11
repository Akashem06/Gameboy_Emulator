/************************************************************************************************
 * @file   net_link_check.cpp
 *
 * @brief  Network link cable test, two consoles in one process linked over TCP on 127.0.0.1
 *
 * @date   2026-12-11
 * @author Aryan Kashem
 *
 * @details Run as net_link_check <rom>
 *          - a declined caller is told so, an accepted one links
 *          - a second caller is hung up on while a link is up
 *          - a caller that doesn't speak the protocol is dropped at the handshake
 *          - a byte swaps between the consoles and both finish the transfer (the interrupt itself is
 *            link_check's job, the running game clears IF here)
 *          - a partner that isn't listening reads as 0xFF
 *          - hanging up unplugs the console
 *          - prints "Passed" or the first failure
 ************************************************************************************************/

/* Standard library Headers */
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>

/* Inter-component Headers */
#include "gameboy.hpp"
#include "link_session.hpp"
#include "net_link.hpp"
#include "tcp_socket.hpp"

/* Intra-component Headers */

static Config s_config = { false, true, false, true, false, true };
static constexpr u32 TRIES = 2000U; /**< Pump rounds before a wait counts as failed, about 2s */

static void s_expect(bool ok, const char *what) {
  if (!ok) {
    printf("Failed: %s\n", what);
    exit(1);
  }
}

static std::unique_ptr<Gameboy> s_boot(const char *rom) {
  auto gameboy = std::make_unique<Gameboy>(&s_config);
  s_expect(gameboy->load_rom_file(rom), "ROM loads");
  return gameboy;
}

/* Pump both sides until the condition holds */
static bool s_until(LinkSession &a, LinkSession &b, const std::function<bool()> &done) {
  for (u32 i = 0U; i < TRIES && !done(); i++) {
    a.wait(1U);
    b.wait(1U);
  }
  return done();
}

static bool s_event_has(LinkSession &session, const char *text) {
  std::string event;
  return session.take_event(event) && event.find(text) != std::string::npos;
}

static void s_queue(Gameboy &gameboy, u8 data, u8 control) {
  gameboy.get_memory_controller().write(0xFF01U, data);
  gameboy.get_memory_controller().write(0xFF02U, control);
}

/* Run both consoles a frame at a time until the sender's transfer finishes */
static bool s_transfer(NetLink &a, NetLink &b, Gameboy &sender) {
  for (u32 frame = 0U; frame < 120U; frame++) {
    a.run_frame(2U);
    b.run_frame(2U);
    a.idle(1U);
    b.idle(1U);
    if ((sender.get_serial().read_control() & 0x80U) == 0U) {
      return true;
    }
  }
  return false;
}

static void s_check_handshakes(LinkSession &host, LinkSession &guest) {
  s_expect(host.host(0U), "host listens");
  u16 port = host.get_port();

  guest.join("127.0.0.1", port);
  s_expect(s_until(host, guest, [&] { return host.get_state() == LinkState::Incoming; }), "host sees the caller");
  s_expect(host.get_peer() == "127.0.0.1", "caller's address");
  host.reject_incoming();
  s_expect(s_until(host, guest, [&] { return guest.get_state() == LinkState::Off; }), "declined caller hangs up");
  s_expect(s_event_has(guest, "declined"), "declined caller is told");

  guest.join("127.0.0.1", port);
  s_expect(s_until(host, guest, [&] { return host.get_state() == LinkState::Incoming; }), "caller rings again");
  host.accept_incoming();
  s_expect(s_until(host, guest, [&] { return host.get_state() == LinkState::Linked && guest.get_state() == LinkState::Linked; }),
           "accepted caller links");

  TcpSocket third;
  s_expect(third.connect("127.0.0.1", port), "third caller dials");
  u8 byte;
  s_expect(s_until(host, guest, [&] { return third.receive(&byte, 1U) < 0; }), "third caller is hung up on");
  s_expect(host.get_state() == LinkState::Linked, "link survives the third caller");
}

static void s_check_bad_caller() {
  LinkSession host;
  LinkSession idle;
  s_expect(host.host(0U), "second host listens");
  TcpSocket stranger;
  s_expect(stranger.connect("127.0.0.1", host.get_port()), "stranger dials");
  s_expect(s_until(host, idle, [&] { return host.get_state() == LinkState::Incoming; }), "stranger rings");
  host.accept_incoming();
  const u8 junk[8] = { 'G', 'E', 'T', ' ', '/', ' ', 'H', 'T' };
  s_expect(s_until(host, idle, [&] { return stranger.connect_status() == ConnectStatus::Connected; }), "stranger connected");
  s_expect(stranger.send_all(junk, sizeof(junk)), "stranger sends junk");
  s_expect(s_until(host, idle, [&] { return host.get_state() == LinkState::Hosting; }), "junk is dropped at the handshake");
  s_expect(s_event_has(host, "compatible"), "host says why");
}

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "usage: net_link_check <rom>\n");
    return 2;
  }

  LinkSession host;
  LinkSession guest;
  s_check_handshakes(host, guest);
  s_check_bad_caller();

  auto left = s_boot(argv[1]);
  auto right = s_boot(argv[1]);
  NetLink left_link(host);
  NetLink right_link(guest);
  left_link.plug(left.get());
  right_link.plug(right.get());
  left_link.update();
  right_link.update();
  s_expect(left->get_serial().is_linked() && right->get_serial().is_linked(), "both consoles plugged in");

  s_queue(*right, 0x99U, 0x80U);
  s_queue(*left, 0x42U, 0x81U);
  s_expect(s_transfer(left_link, right_link, *left), "transfer finishes");
  s_expect(left->get_serial().read() == 0x99U && right->get_serial().read() == 0x42U, "bytes swapped");
  s_expect((right->get_serial().read_control() & 0x80U) == 0U, "receiver's SC bit 7 cleared");

  s_queue(*right, 0x55U, 0x00U);
  s_queue(*left, 0x42U, 0x81U);
  s_expect(s_transfer(left_link, right_link, *left), "transfer to an idle partner finishes");
  s_expect(left->get_serial().read() == 0xFFU && right->get_serial().read() == 0x55U, "idle partner reads 0xFF");

  guest.stop();
  s_expect(s_until(host, guest, [&] { return host.get_state() == LinkState::Hosting; }), "host notices the hang up");
  left_link.update();
  s_expect(!left->get_serial().is_linked(), "hanging up unplugs the console");

  printf("Passed\n");
  return 0;
}
