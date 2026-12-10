/************************************************************************************************
 * @file   vram_dma.cpp
 *
 * @brief  CGB VRAM DMA (HDMA)
 *
 * @date   2026-12-08
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */

/* Intra-component Headers */
#include "vram_dma.hpp"

#include "memory_controller.hpp"

static constexpr u16 BLOCK_BYTES = 16U; /**< Bytes per block */

VramDma::VramDma(MemoryController &memory) : memory(memory) {}

u8 VramDma::read(Address address) const {
  if (address != 0xFF55U) {
    return 0xFFU;
  }

  /* Bit 7 reads 0 while an HBlank copy runs, a finished copy reads 0xFF */
  u8 remaining = (blocks_left - 1U) & 0x7FU;
  return hblank_active ? remaining : (blocks_left == 0U ? 0xFFU : (remaining | 0x80U));
}

void VramDma::write(Address address, u8 value) {
  switch (address) {
    case 0xFF51U:
      source = (source & 0x00F0U) | (value << 8U);
      break;
    case 0xFF52U:
      source = (source & 0xFF00U) | (value & 0xF0U);
      break;
    case 0xFF53U:
      destination = (destination & 0x00F0U) | ((value & 0x1FU) << 8U);
      break;
    case 0xFF54U:
      destination = (destination & 0x1F00U) | (value & 0xF0U);
      break;
    case 0xFF55U:
      if (hblank_active && !(value & 0x80U)) {
        hblank_active = false;
        break;
      }

      blocks_left = (value & 0x7FU) + 1U;
      hblank_active = value & 0x80U;
      while (!hblank_active && blocks_left > 0U) {
        copy_block();
      }
      break;
    default:
      break;
  }
}

void VramDma::hblank() {
  if (hblank_active) {
    copy_block();
  }
}

void VramDma::copy_block() {
  for (u16 i = 0U; i < BLOCK_BYTES; i++) {
    memory.write(0x8000U | ((destination + i) & 0x1FFFU), memory.read(source + i));
  }

  source += BLOCK_BYTES;
  destination = (destination + BLOCK_BYTES) & 0x1FF0U;
  blocks_left--;
  if (blocks_left == 0U) {
    hblank_active = false;
  }
}

void VramDma::serialize(StateIo &io) {
  io.fields(source, destination, blocks_left, hblank_active);
}
