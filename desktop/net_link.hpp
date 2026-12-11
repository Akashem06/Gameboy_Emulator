#pragma once

/************************************************************************************************
 * @file   net_link.hpp
 *
 * @brief  Link cable to another emulator over a LinkSession
 *
 * @date   2026-12-11
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <chrono>

/* Inter-component Headers */
#include "gameboy.hpp"
#include "link_port.hpp"

/* Intra-component Headers */
#include "link_session.hpp"

/**
 * @defgroup NetLink
 * @brief    Serial transfers carried over the network
 * @{
 */

/**
 * @class   NetLink
 * @brief   Plugs a console's serial port into a LinkSession and runs the console so the two sides meet
 * @details The side that clocks a transfer sends its byte and stops until the other side's byte comes back,
 *          so neither game ever sees a byte that hasn't arrived. The other side applies a byte once its own
 *          clock has moved as far past the previous byte as the sender's did, which gives its game time to get
 *          ready for the next one, then answers with its own byte or with "nobody listening". Between frames
 *          the console keeps answering, stepping ahead if a byte needs it, so a transfer isn't held up by the
 *          frame rate. Both sides have to call run_frame() and idle() every frame
 */
class NetLink : public LinkPort {
 public:
  /**
   * @brief   Use a session, which must outlive the link
   * @param   link_session Connection to the other player
   */
  explicit NetLink(LinkSession &link_session) : session(link_session) {}

  /** @brief  Unplug the console */
  ~NetLink() override;

  NetLink(const NetLink &) = delete;
  NetLink &operator=(const NetLink &) = delete;

  /**
   * @brief   Choose the console to link, plugged in whenever the session is linked
   * @param   gb Console, nullptr to unplug before it goes away
   */
  void plug(Gameboy *gb);

  /**
   * @brief   Run the console until VBlank, waiting for the other side's byte when a transfer needs it
   * @param   budget_ms Longest the frame may wait on the other side, the rest of the frame runs next time
   * @return  M-cycles run
   */
  u32 run_frame(u32 budget_ms);

  /**
   * @brief   Spend the gap between frames answering the other side
   * @param   ms Time until the next frame, returns at once unless linked
   */
  void idle(u32 ms);

  /** @brief  Keep the session and the plug up to date without running the console, for a paused game */
  void update();

  /** @copydoc LinkPort::start_transfer */
  void start_transfer(u8 data, u8 control) override;

  /** @copydoc LinkPort::take_reply */
  bool take_reply(u8 &reply) override;

 private:
  using Clock = std::chrono::steady_clock;

  static constexpr u32 POLL_CLOCKS = 1024U; /**< T-cycles between network checks inside a frame */
  static constexpr u64 MAX_GAP = 70224U;    /**< Longest wait for the gap between two received bytes, one frame */
  static constexpr u64 GRACE = 35112U;      /**< How long a byte waits for this game to start listening */
  static constexpr u32 WAIT_SLICE_MS = 2U;  /**< Granularity of waits on the network */

  void pump(bool may_step);
  void handle(const LinkPacket &packet);
  void answer_incoming(bool may_step);
  bool step_until(u64 target, bool want_listening);
  void reply_incoming();
  void sync_plug();
  void send_clock();
  u32 timestamp() const;
  bool listening() const;
  u32 step();

  LinkSession &session;       /**< Connection to the other player */
  Gameboy *gameboy = nullptr; /**< Console being linked */
  bool plugged = false;       /**< The console's serial port points here */
  u64 clock = 0U;             /**< T-cycles this console has run */

  bool awaiting = false;    /**< This side sent a byte and waits for the answer */
  bool reply_ready = false; /**< The answer arrived */
  u8 reply_byte = 0xFFU;    /**< The answer */

  bool has_incoming = false;  /**< A byte from the other side waits to be applied */
  LinkPacket incoming;        /**< That byte */
  u64 incoming_due = 0U;      /**< Clock at which to apply it */
  bool have_previous = false; /**< A byte was applied since linking */
  u64 previous_clock = 0U;    /**< Clock when the last byte was applied */
  u32 previous_stamp = 0U;    /**< Sender's timestamp on the last byte */
};

/** @} */
