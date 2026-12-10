#pragma once

/************************************************************************************************
 * @file   vram_dma.hpp
 *
 * @brief  Header file for the CGB VRAM DMA (HDMA)
 *
 * @date   2026-12-08
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "common.hpp"
#include "mem.h"
#include "state_io.hpp"

/* Intra-component Headers */

/**
 * @defgroup VramDma
 * @brief    Copies into VRAM, all at once or 16 bytes per HBlank
 * @{
 */

class MemoryController;

/**
 * @class   VramDma
 * @brief   HDMA1 - HDMA5 (0xFF51 - 0xFF55)
 * @details Writing HDMA5 with bit 7 clear copies everything at once (general DMA). With bit 7 set it copies
 *          one 16 byte block each time the PPU enters HBlank, until done or HDMA5 is written with bit 7
 *          clear. The CPU stall while a block copies is not modelled
 */
class VramDma {
 public:
  /**
   * @brief   Construct an idle DMA
   * @param   memory Bus the copies read from and write to
   */
  explicit VramDma(MemoryController &memory);

  /**
   * @brief   Read HDMA1 - HDMA5, only HDMA5 is readable
   * @param   address 0xFF51 - 0xFF55
   * @return  HDMA5 blocks left minus one with bit 7 set when idle, 0xFF otherwise
   */
  u8 read(Address address) const;

  /**
   * @brief   Write HDMA1 - HDMA5, HDMA5 starts or stops a copy
   * @param   address 0xFF51 - 0xFF55
   * @param   value Byte written
   */
  void write(Address address, u8 value);

  /** @brief  Copy the next block of an HBlank DMA, called when the PPU enters HBlank on a visible line */
  void hblank();

  /**
   * @brief   Save or load the copy in progress
   * @param   io Save state pass
   */
  void serialize(StateIo &io);

 private:
  void copy_block();

  MemoryController &memory;   /**< Bus */
  u16 source = 0U;            /**< Next byte to read, low 4 bits always 0 */
  u16 destination = 0U;       /**< Next VRAM offset (0x0000 - 0x1FF0) */
  u8 blocks_left = 0U;        /**< 16 byte blocks still to copy */
  bool hblank_active = false; /**< HBlank DMA running */
};

/** @} */
