#pragma once

/************************************************************************************************
 * @file   memory_controller.hpp
 *
 * @brief  Header file for the memory controller
 *
 * @date   2025-06-01
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <vector>

/* Inter-component Headers */
#include "cartridge.hpp"
#include "common.hpp"
#include "register.hpp"
#include "state_io.hpp"

/* Intra-component Headers */
#include "mem.h"
#include "vram_dma.hpp"

/**
 * @defgroup MemoryController
 * @brief    DMG memory map and IO register dispatch
 * @{
 */

/*
 * Memory map, see https://gbdev.io/pandocs/Memory_Map.html
 *  - 0x0000 - 0x3FFF  ROM bank 0
 *  - 0x4000 - 0x7FFF  ROM bank 1 - N, switchable
 *  - 0x8000 - 0x97FF  Tile data (CGB, two banks picked by VBK 0xFF4F)
 *  - 0x9800 - 0x9BFF  BG map 1
 *  - 0x9C00 - 0x9FFF  BG map 2
 *  - 0xA000 - 0xBFFF  Cartridge RAM
 *  - 0xC000 - 0xDFFF  WRAM (CGB, 0xD000 - 0xDFFF is bank 1 - 7 picked by SVBK 0xFF70)
 *  - 0xE000 - 0xFDFF  Echo RAM, mirrors 0xC000 - 0xDDFF
 *  - 0xFE00 - 0xFE9F  OAM
 *  - 0xFEA0 - 0xFEFF  Reserved, unusable
 *  - 0xFF00 - 0xFF7F  IO registers
 *  - 0xFF80 - 0xFFFE  High RAM
 *  - 0xFFFF           IE register
 */

class Gameboy;

/**
 * @class   MemoryController
 * @brief   Decode CPU reads and writes to the right component
 * @details Owns WRAM, VRAM, OAM and high RAM. ROM and cartridge RAM go to the Cartridge, IO registers to
 *          the component that owns them. In CGB mode it also banks VRAM and WRAM and runs the VRAM DMA
 */
class MemoryController {
 private:
  Gameboy *gameboy = nullptr;        /**< Owning emulator, set by set_gameboy() */
  Register8 disable_boot_rom_switch; /**< 0xFF50, non-zero once the boot ROM is unmapped */

  std::vector<u8> work_ram; /**< 32 KB WRAM, 8 banks of 4 KB, DMG only uses the first two */
  std::vector<u8> oam_ram;  /**< 160 byte sprite attribute table */
  std::vector<u8> high_ram; /**< 127 byte high RAM */
  std::vector<u8> vram;     /**< 16 KB video RAM, 2 banks of 8 KB, DMG only uses bank 0 */
  u8 vram_bank = 0U;        /**< VBK, bank at 0x8000 - 0x9FFF */
  u8 wram_bank = 1U;        /**< SVBK, bank at 0xD000 - 0xDFFF, never 0 */
  VramDma vram_dma;         /**< HDMA */

  bool boot_rom_active();
  void dma_transfer(u8 byte);
  u32 wram_offset(Address address) const;
  bool read_cgb_io(Address address, u8 &value);
  bool write_cgb_io(Address address, u8 byte);

 public:
  /**
   * @brief   Construct a memory controller with zeroed RAM
   */
  MemoryController();

  /**
   * @brief   Read a byte from the bus
   * @param   address Bus address
   * @return  Byte at that address, 0xFF for unmapped IO
   */
  u8 read(const Address address);

  /**
   * @brief   Write a byte to the bus
   * @param   address Bus address
   * @param   byte Value to write
   */
  void write(const Address address, u8 byte);

  /**
   * @brief   Read an IO register (0xFF00 - 0xFF7F)
   * @param   address Register address
   * @return  Register value
   */
  u8 read_io(const Address address);

  /**
   * @brief   Write an IO register (0xFF00 - 0xFF7F)
   * @param   address Register address
   * @param   byte Value to write
   */
  void write_io(const Address address, u8 byte);

  /**
   * @brief   Unmap the boot ROM so 0x0000 - 0x00FF reads the cartridge
   */
  void disable_boot_rom();

  /**
   * @brief   Point the controller at the emulator that owns it
   * @param   gb Owning emulator
   */
  void set_gameboy(Gameboy *gb);

  /**
   * @brief   Save or load WRAM, VRAM, OAM, high RAM, the CGB banks and the VRAM DMA
   * @param   io Save state pass
   */
  void serialize(StateIo &io);

  /**
   * @brief   Read VRAM from either bank, for the renderers
   * @param   bank VRAM bank 0 or 1
   * @param   address 0x8000 - 0x9FFF
   * @return  Byte at that address
   */
  u8 read_vram(u8 bank, Address address) const {
    return vram[((bank & 0x01U) * 0x2000U) + (address & 0x1FFFU)];
  }

  /** @brief  Copy the next HBlank DMA block, the PPU calls this on entering HBlank */
  void hblank_dma() {
    vram_dma.hblank();
  }

  /**
   * @brief   Get video RAM without going through the bus, for debug views
   * @return  16 KB VRAM, bank 0 at index 0 (0x8000) then bank 1
   */
  const std::vector<u8> &get_vram() const {
    return vram;
  }

  /**
   * @brief   Get the sprite attribute table without going through the bus, for debug views
   * @return  160 bytes, 40 sprites of Y, X, tile, flags
   */
  const std::vector<u8> &get_oam() const {
    return oam_ram;
  }
};

/** @} */
