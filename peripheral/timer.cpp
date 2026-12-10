/************************************************************************************************
 * @file   timer.cpp
 *
 * @brief  DIV and TIMA timers
 *
 * @date   2025-07-05
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "gameboy.hpp"
#include "log.hpp"

/* Intra-component Headers */
#include "timer.hpp"

u64 Timer::clocks_needed_to_increment() {
  /* TAC bits 1 - 0 pick the TIMA rate, T-cycles per increment = CLOCK_RATE / rate in Hz */
  switch (get_timer_control()) {
    case 0:
      return CLOCK_RATE / 4096;
    case 1:
      return CLOCK_RATE / 262144;
    case 2:
      return CLOCK_RATE / 65536;
    case 3:
      return CLOCK_RATE / 16384;
    default:
      log_error("Invalid calculation in timer");
  }

  return 0;
}

Timer::Timer() {}

void Timer::tick(u64 cycles) {
  u64 elapsed_clocks = cycles * CLOCKS_PER_CYCLE;

  tick_divider(elapsed_clocks);

  if (!timer_control.check_bit(2U)) {
    return;
  }

  clocks += elapsed_clocks;
  u64 clock_limit = clocks_needed_to_increment();

  while (clocks >= clock_limit) {
    clocks -= clock_limit;
    increment_timer_counter();
  }
}

void Timer::tick_divider(u64 elapsed_clocks) {
  /* DIV increments at 16384Hz, every 256 T-cycles */
  divider_clocks += elapsed_clocks;

  while (divider_clocks >= CLOCKS_PER_DIVIDER_TICK) {
    divider_clocks -= CLOCKS_PER_DIVIDER_TICK;
    divider.increment();
  }
}

void Timer::increment_timer_counter() {
  timer_counter.increment();

  /* Overflow reloads TMA and raises the timer interrupt */
  if (timer_counter.get() == 0U) {
    timer_counter.set(timer_modulo.get());
    gameboy->get_cpu().request_interrupt(interrupts::flags::timer);
  }
}

u8 Timer::get_divider() {
  return divider.get();
}

u8 Timer::get_timer_counter() {
  return timer_counter.get();
}

u8 Timer::get_timer_modulo() {
  return timer_modulo.get();
}

u8 Timer::get_timer_control() {
  return timer_control.get() & 0x3U;
}

void Timer::reset_divider() {
  divider.set(0U);
  divider_clocks = 0U;
}

void Timer::set_timer_counter(u8 value) {
  timer_counter.set(value);
}

void Timer::set_timer_counter_modulo(u8 value) {
  timer_modulo.set(value);
}

void Timer::set_timer_counter_control(u8 value) {
  timer_control.set(value);
}

void Timer::set_gameboy(Gameboy *gb) {
  this->gameboy = gb;
}

void Timer::serialize(StateIo &io) {
  io.fields(clocks, divider_clocks, divider, timer_counter, timer_modulo, timer_control);
}
