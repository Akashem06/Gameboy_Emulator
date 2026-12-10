/************************************************************************************************
 * @file   memory_controller.cpp
 *
 * @brief  Address decode, IO register dispatch and OAM DMA
 *
 * @date   2025-06-01
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "gameboy.hpp"
#include "log.hpp"

/* Intra-component Headers */
#include "boot_rom.h"
#include "memory_controller.hpp"

MemoryController::MemoryController() : vram_dma(*this) {
  work_ram = std::vector<u8>(0x8000U);
  oam_ram = std::vector<u8>(0x00A0U);
  high_ram = std::vector<u8>(0x80U);
  vram = std::vector<u8>(0x4000U);
}

u32 MemoryController::wram_offset(Address address) const {
  /* 0xC000 and its 0xE000 echo share the low 13 bits, the upper 4 KB is the switchable bank */
  u32 offset = address & 0x1FFFU;
  return offset < 0x1000U ? offset : (wram_bank * 0x1000U) + (offset - 0x1000U);
}

u8 MemoryController::read(const Address address) {
  u8 value = 0U;

  /* Cartridge ROM memory */
  if (MEMORY_IN_RANGE(address, 0x0000U, 0x7FFFU)) {
    if (MEMORY_IN_RANGE(address, 0x0000U, 0x00FFU) && boot_rom_active()) {
      return boot_rom[address];
    }

    value = gameboy->get_cartridge().readROM(address);
  }
  /* VRAM */
  else if (MEMORY_IN_RANGE(address, 0x8000U, 0x9FFFU)) {
    value = read_vram(vram_bank, address);
  }

  /* Cartridge RAM */
  else if (MEMORY_IN_RANGE(address, 0xA000U, 0xBFFFU)) {
    value = gameboy->get_cartridge().readRAM(address);
  }

  /* WRAM */
  else if (MEMORY_IN_RANGE(address, 0xC000U, 0xDFFFU)) {
    value = work_ram.at(wram_offset(address));
  }

  /* Echo RAM */
  else if (MEMORY_IN_RANGE(address, 0xE000U, 0xFDFFU)) {
    value = work_ram.at(wram_offset(address));
  }

  /* OAM */
  else if (MEMORY_IN_RANGE(address, 0xFE00U, 0xFE9FU)) {
    value = oam_ram.at(address - 0xFE00U);
  }

  /* Reserved */
  else if (MEMORY_IN_RANGE(address, 0xFEA0U, 0xFEFFU)) {
  }

  /* I/O Registers */
  else if (MEMORY_IN_RANGE(address, 0xFF00U, 0xFF7FU)) {
    value = read_io(address);
  }

  /* High RAM */
  else if (MEMORY_IN_RANGE(address, 0xFF80U, 0xFFFEU)) {
    value = high_ram.at(address - 0xFF80U);
  }

  /* Interrupt enable register */
  else if (address == 0xFFFFU) {
    value = gameboy->get_cpu().interrupt_enabled_reg.get();
  }

  /* Invalid address */
  else {
  }

  return value;
}

u8 MemoryController::read_io(const Address address) {
  u8 value = 0x00U;
  if (gameboy->is_cgb() && read_cgb_io(address, value)) {
    return value;
  }

  if (MEMORY_IN_RANGE(address, APU_FIRST_REGISTER, APU_LAST_REGISTER)) {
    return gameboy->get_apu().read(address);
  }

  switch (address) {
    case 0xFF00U:
      value = gameboy->get_input().get_input();
      log_debug("Polling input/joystick %u\r\n", value);
      break;

    case 0xFF01U:
      value = gameboy->get_serial().read();
      log_debug("Polling serial data %u\r\n", value);
      break;

    case 0xFF02U:
      value = gameboy->get_serial().read_control();
      log_debug("Polling serial control %u\r\n", value);
      break;

    case 0xFF03U:
      log_warn("Unimplemented warning, attempting to read from unused IO address 0x%x\r\n", address);
      value = 0xFFU;
      break;

    case 0xFF04U:
      value = gameboy->get_timer().get_divider();
      log_debug("Polling timer divider %u\r\n", value);
      break;

    case 0xFF05U:
      value = gameboy->get_timer().get_timer_counter();
      log_debug("Polling timer counter %u\r\n", value);
      break;

    case 0xFF06U:
      value = gameboy->get_timer().get_timer_modulo();
      log_debug("Polling timer modulo %u\r\n", value);
      break;

    case 0xFF07U:
      value = gameboy->get_timer().get_timer_control();
      log_debug("Polling timer control %u\r\n", value);
      break;

    case 0xFF08U:
    case 0xFF09U:
    case 0xFF0AU:
    case 0xFF0BU:
    case 0xFF0CU:
    case 0xFF0DU:
    case 0xFF0EU:
      log_warn("Unimplemented warning, attempting to read from unused IO address 0x%x\r\n", address);
      value = 0xFFU;
      break;

    case 0xFF0FU:
      /* Upper 3 bits of IF are unused and read as 1 */
      value = gameboy->get_cpu().interrupt_flag.get() | 0xE0U;
      break;

    case 0xFF40U:
      value = gameboy->get_ppu().get_lcd_lcdc().get();
      break;

    case 0xFF41U:
      value = gameboy->get_ppu().get_lcd_stat().get();
      break;

    case 0xFF42U:
      value = gameboy->get_ppu().get_tile_scy().get();
      break;

    case 0xFF43U:
      value = gameboy->get_ppu().get_tile_scx().get();
      break;

    case 0xFF44U:
      value = gameboy->get_ppu().get_lcd_ly().get();
      break;

    case 0xFF45U:
      value = gameboy->get_ppu().get_lcd_lyc().get();
      break;

    case 0xFF46U:
      log_warn("Unimplemented warning, attempted to read from write-only DMA Transfer/Start Address (0xFF46)\r\n");
      value = 0xFFU;
      break;

    case 0xFF47U:
      value = gameboy->get_ppu().get_tile_bgp().get();
      break;

    case 0xFF48U:
      value = gameboy->get_ppu().get_sprite_obp0().get();
      break;

    case 0xFF49U:
      value = gameboy->get_ppu().get_sprite_obp1().get();
      break;

    case 0xFF4AU:
      value = gameboy->get_ppu().get_tile_wy().get();
      break;

    case 0xFF4BU:
      value = gameboy->get_ppu().get_tile_wx().get();
      break;

    /* TODO: CGB mode behaviour */
    case 0xFF4CU:
      value = 0xFFU;
      break;

    case 0xFF4DU:
    case 0xFF4EU:
    case 0xFF4FU:
      log_warn("Unimplemented warning, attempting to read from unused IO address 0x%x\r\n", address);
      value = 0xFFU;
      break;

    case 0xFF50U:
      value = disable_boot_rom_switch.get();
      break;

    /* CGB only registers read 0xFF on DMG, read_cgb_io handles them in CGB mode */
    case 0xFF51U:
    case 0xFF52U:
    case 0xFF53U:
    case 0xFF54U:
    case 0xFF55U:
    case 0xFF68U:
    case 0xFF69U:
    case 0xFF6AU:
    case 0xFF6BU:
    case 0xFF70U:
      value = 0xFFU;
      break;

    case 0xFF56U:
      log_warn("Unimplemented warning, attempted to read from infrared port\r\n");
      value = 0xFFU;
      break;

    case 0xFF57U:
    case 0xFF58U:
    case 0xFF59U:
    case 0xFF5AU:
    case 0xFF5BU:
    case 0xFF5CU:
    case 0xFF5DU:
    case 0xFF5EU:
    case 0xFF5FU:
    case 0xFF60U:
    case 0xFF61U:
    case 0xFF62U:
    case 0xFF63U:
    case 0xFF64U:
    case 0xFF65U:
    case 0xFF66U:
    case 0xFF67U:
      log_warn("Unimplemented warning, attempting to read from unused IO address 0x%x\r\n", address);
      value = 0xFFU;
      break;

    /* TODO: Object priority mode */
    case 0xFF6CU:
      log_warn("Unimplemented warning, attempted to read from CGB object priority mode\r\n");
      value = 0xFFU;
      break;

    case 0xFF6DU:
    case 0xFF6EU:
    case 0xFF6FU:
      log_warn("Unimplemented warning, attempting to read from unused IO address 0x%x\r\n", address);
      value = 0xFFU;
      break;

    /* TODO: Some undocumented registers in this range */
    case 0xFF71U:
    case 0xFF72U:
    case 0xFF73U:
    case 0xFF74U:
    case 0xFF75U:
    case 0xFF76U:
    case 0xFF77U:
    case 0xFF78U:
    case 0xFF79U:
    case 0xFF7AU:
    case 0xFF7BU:
    case 0xFF7CU:
    case 0xFF7DU:
    case 0xFF7EU:
    case 0xFF7FU:
      log_warn("Unimplemented warning, attempting to read from unused IO address 0x%x\r\n", address);
      value = 0xFFU;
      break;

    default:
      log_error("Unmapped IO address: 0x%x\r\n", address);
      value = 0xFFU;
      break;
  }

  return value;
}

void MemoryController::write(const Address address, u8 byte) {
  /* Cartridge ROM memory */
  if (MEMORY_IN_RANGE(address, 0x0000U, 0x7FFFU)) {
    gameboy->get_cartridge().writeROM(address, byte);
  }

  /* VRAM */
  else if (MEMORY_IN_RANGE(address, 0x8000U, 0x9FFFU)) {
    vram.at((vram_bank * 0x2000U) + (address - 0x8000U)) = byte;
  }

  /* Cartridge RAM */
  else if (MEMORY_IN_RANGE(address, 0xA000U, 0xBFFFU)) {
    gameboy->get_cartridge().writeRAM(address, byte);
  }

  /* WRAM */
  else if (MEMORY_IN_RANGE(address, 0xC000U, 0xDFFFU)) {
    work_ram.at(wram_offset(address)) = byte;
  }

  /* Echo RAM */
  else if (MEMORY_IN_RANGE(address, 0xE000U, 0xFDFFU)) {
    write(address - 0x2000U, byte);
  }

  /* OAM */
  else if (MEMORY_IN_RANGE(address, 0xFE00U, 0xFE9FU)) {
    oam_ram.at(address - 0xFE00U) = byte;
  }

  /* Reserved */
  else if (MEMORY_IN_RANGE(address, 0xFEA0U, 0xFEFFU)) {
  }

  /* I/O Registers */
  else if (MEMORY_IN_RANGE(address, 0xFF00U, 0xFF7FU)) {
    write_io(address, byte);
  }

  /* High RAM */
  else if (MEMORY_IN_RANGE(address, 0xFF80U, 0xFFFEU)) {
    high_ram.at(address - 0xFF80U) = byte;
  }

  /* Interrupt enable register */
  else if (address == 0xFFFF) {
    gameboy->get_cpu().interrupt_enabled_reg.set(byte);
  }

  else {
  }
}

void MemoryController::write_io(const Address address, u8 byte) {
  if (gameboy->is_cgb() && write_cgb_io(address, byte)) {
    return;
  }
  if (MEMORY_IN_RANGE(address, APU_FIRST_REGISTER, APU_LAST_REGISTER)) {
    gameboy->get_apu().write(address, byte);
    return;
  }

  switch (address) {
    case 0xFF00U:
      gameboy->get_input().write(byte);
      break;

    case 0xFF01U:
      /* Serial data transfer (SB) */
      gameboy->get_serial().write(byte);
      break;

    case 0xFF02U:
      /* Serial transfer control (SC) */
      gameboy->get_serial().write_control(byte);
      break;

    case 0xFF03U:
      log_warn("Unimplemented warning, attempting to write to unused IO address 0x%x - 0x%x\r\n", address, byte);
      break;

    case 0xFF04U:
      gameboy->get_timer().reset_divider();
      break;

    case 0xFF05U:
      gameboy->get_timer().set_timer_counter(byte);
      break;

    case 0xFF06U:
      gameboy->get_timer().set_timer_counter_modulo(byte);
      break;

    case 0xFF07U:
      gameboy->get_timer().set_timer_counter_control(byte);
      break;

    case 0xFF08U:
    case 0xFF09U:
    case 0xFF0AU:
    case 0xFF0BU:
    case 0xFF0CU:
    case 0xFF0DU:
    case 0xFF0EU:
      log_warn("Unimplemented warning, attempting to write to unused IO address 0x%x - 0x%x\r\n", address, byte);
      break;

    case 0xFF0FU:
      gameboy->get_cpu().interrupt_flag.set(byte);
      break;

    /* LCD control (LCDC) */
    case 0xFF40U:
      log_debug("Writing to lcd control register: %u\r\n", byte);
      gameboy->get_ppu().get_lcd_lcdc().set(byte);
      break;

    case 0xFF41U:
      gameboy->get_ppu().get_lcd().write(address, byte);
      break;

    /* Vertical scroll (SCY) */
    case 0xFF42U:
      gameboy->get_ppu().get_tile_scy().set(byte);
      break;

    /* Horizontal scroll (SCX) */
    case 0xFF43U:
      gameboy->get_ppu().get_tile_scx().set(byte);
      break;

    /* Current scanline (LY) */
    case 0xFF44U:
      /* LY is read only on hardware, writes reset it */
      gameboy->get_ppu().get_lcd_ly().set(0x0);
      break;

    case 0xFF45U:
      gameboy->get_ppu().get_lcd_lyc().set(byte);
      break;

    case 0xFF46U:
      dma_transfer(byte);
      break;

    case 0xFF47U:
      gameboy->get_ppu().get_tile_bgp().set(byte);
      log_trace("Set video palette 0x%x\r\n", byte);
      break;

    case 0xFF48U:
      gameboy->get_ppu().get_sprite_obp0().set(byte);
      log_trace("Set sprite palette 0 0x%x\r\n", byte);
      break;

    case 0xFF49U:
      gameboy->get_ppu().get_sprite_obp1().set(byte);
      log_trace("Set sprite palette 1 0x%x\r\n", byte);
      break;

    case 0xFF4AU:
      gameboy->get_ppu().get_tile_wy().set(byte);
      break;

    case 0xFF4BU:
      gameboy->get_ppu().get_tile_wx().set(byte);
      break;

    /* TODO: CGB mode behaviour */
    case 0xFF4CU:
      break;

    case 0xFF4DU:
    case 0xFF4EU:
    case 0xFF4FU:
      log_warn("Unimplemented warning, attempting to write to unused IO address 0x%x - 0x%x\r\n", address, byte);
      break;

    /* Boot ROM disable (BANK) */
    case 0xFF50U:
      disable_boot_rom_switch.set(byte);
      log_debug("Boot rom was disabled\r\n");
      break;

    /* CGB only registers are ignored on DMG, write_cgb_io handles them in CGB mode */
    case 0xFF51U:
    case 0xFF52U:
    case 0xFF53U:
    case 0xFF54U:
    case 0xFF55U:
    case 0xFF68U:
    case 0xFF69U:
    case 0xFF6AU:
    case 0xFF6BU:
    case 0xFF70U:
      break;

    case 0xFF56U:
      log_warn("Unimplemented warning, attempted to write to infrared port\r\n");
      break;

    case 0xFF57U:
    case 0xFF58U:
    case 0xFF59U:
    case 0xFF5AU:
    case 0xFF5BU:
    case 0xFF5CU:
    case 0xFF5DU:
    case 0xFF5EU:
    case 0xFF5FU:
    case 0xFF60U:
    case 0xFF61U:
    case 0xFF62U:
    case 0xFF63U:
    case 0xFF64U:
    case 0xFF65U:
    case 0xFF66U:
    case 0xFF67U:
      log_warn("Unimplemented warning, attempting to write to unused IO address 0x%x - 0x%x\r\n", address, byte);
      break;

    /* TODO: Object priority mode */
    case 0xFF6CU:
      log_warn("Unimplemented warning, attempted to write to CGB object priority mode\r\n");
      break;

    case 0xFF6DU:
    case 0xFF6EU:
    case 0xFF6FU:
      log_warn("Unimplemented warning, attempting to write to unused IO address 0x%x - 0x%x\r\n", address, byte);
      break;

    /* TODO: Some undocumented registers in this range */
    case 0xFF71U:
    case 0xFF72U:
    case 0xFF73U:
    case 0xFF74U:
    case 0xFF75U:
    case 0xFF76U:
    case 0xFF77U:
    case 0xFF78U:
    case 0xFF79U:
    case 0xFF7AU:
    case 0xFF7BU:
    case 0xFF7CU:
    case 0xFF7DU:
    case 0xFF7EU:
    case 0xFF7FU:
      log_warn("Unimplemented warning, attempting to write to unused IO address 0x%x - 0x%x\r\n", address, byte);
      break;

    default:
      log_error("Unmapped IO address: 0x%x\r\n", address);
      break;
  }
}

bool MemoryController::read_cgb_io(Address address, u8 &value) {
  PPU &ppu = gameboy->get_ppu();
  switch (address) {
    case 0xFF4DU:
      value = gameboy->get_cpu().read_key1();
      return true;
    case 0xFF4FU:
      value = 0xFEU | vram_bank;
      return true;
    case 0xFF51U:
    case 0xFF52U:
    case 0xFF53U:
    case 0xFF54U:
    case 0xFF55U:
      value = vram_dma.read(address);
      return true;
    case 0xFF68U:
      value = ppu.get_bg_palette().read_index();
      return true;
    case 0xFF69U:
      value = ppu.get_bg_palette().read_data();
      return true;
    case 0xFF6AU:
      value = ppu.get_obj_palette().read_index();
      return true;
    case 0xFF6BU:
      value = ppu.get_obj_palette().read_data();
      return true;
    case 0xFF70U:
      value = 0xF8U | wram_bank;
      return true;
    default:
      return false;
  }
}

bool MemoryController::write_cgb_io(Address address, u8 byte) {
  PPU &ppu = gameboy->get_ppu();
  switch (address) {
    case 0xFF4DU:
      gameboy->get_cpu().write_key1(byte);
      return true;
    case 0xFF4FU:
      vram_bank = byte & 0x01U;
      return true;
    case 0xFF51U:
    case 0xFF52U:
    case 0xFF53U:
    case 0xFF54U:
    case 0xFF55U:
      vram_dma.write(address, byte);
      return true;
    case 0xFF68U:
      ppu.get_bg_palette().write_index(byte);
      return true;
    case 0xFF69U:
      ppu.get_bg_palette().write_data(byte);
      return true;
    case 0xFF6AU:
      ppu.get_obj_palette().write_index(byte);
      return true;
    case 0xFF6BU:
      ppu.get_obj_palette().write_data(byte);
      return true;
    case 0xFF70U:
      wram_bank = (byte & 0x07U) == 0U ? 1U : (byte & 0x07U);
      return true;
    default:
      return false;
  }
}

bool MemoryController::boot_rom_active() {
  /* Any non-zero write to 0xFF50 unmaps the boot ROM */
  return disable_boot_rom_switch.get() == 0U;
}

void MemoryController::disable_boot_rom() {
  disable_boot_rom_switch.set(0x01U);
}

void MemoryController::dma_transfer(u8 byte) {
  Address start_address = byte * 0x100U;

  for (u8 i = 0x0; i <= 0x9FU; i++) {
    Address from_address = start_address + i;
    Address to_address = 0xFE00U + i;

    u8 value_at_address = read(from_address);
    write(to_address, value_at_address);
  }

  log_debug("Dma transfer\r\n");
}

void MemoryController::set_gameboy(Gameboy *gb) {
  this->gameboy = gb;
}

void MemoryController::serialize(StateIo &io) {
  io.fields(disable_boot_rom_switch, work_ram, oam_ram, high_ram, vram, vram_bank, wram_bank);
  vram_dma.serialize(io);
}
