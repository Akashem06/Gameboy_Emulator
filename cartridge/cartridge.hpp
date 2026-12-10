#pragma once

/************************************************************************************************
 * @file   cartridge.hpp
 *
 * @brief  Header file for the cartridge and its memory bank controllers
 *
 * @date   2024-11-24
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <string>
#include <vector>

/* Inter-component Headers */
#include "common.hpp"
#include "mem.h"

/* Intra-component Headers */
#include "rtc.hpp"

/**
 * @defgroup Cartridge
 * @brief    Cartridge header, memory bank controllers and battery RAM
 * @{
 */

#ifndef CARTRIDGE_TITLE_LENGTH
#define CARTRIDGE_TITLE_LENGTH 15U /**< Header title bytes read, 0x134 - 0x142 */
#endif

class Gameboy;

/** @brief  Cartridge header field offsets, see https://gbdev.io/pandocs/The_Cartridge_Header.html */
namespace CartridgeHeader {
const int entry_point = 0x100U;       /**< Entry point, usually NOP + JP */
const int logo = 0x104U;              /**< Nintendo logo bitmap */
const int title = 0x134U;             /**< Title in upper case ASCII */
const int manufacturer_code = 0x13FU; /**< Manufacturer code, newer carts only */
const int cgb_flag = 0x143U;          /**< CGB support flag */
const int new_license_code = 0x144U;  /**< Two character licensee code */
const int sgb_flag = 0x146U;          /**< SGB support flag */
const int cartridge_type = 0x147U;    /**< MBC and extra hardware */
const int rom_size = 0x148U;          /**< ROM size code */
const int ram_size = 0x149U;          /**< RAM size code */
const int destination_code = 0x14AU;  /**< Japan or overseas */
const int old_license_code = 0x14BU;  /**< One byte licensee code */
const int version_number = 0x14CU;    /**< ROM version */
const int header_checksum = 0x14DU;   /**< Checksum of 0x134 - 0x14C */
const int global_checksum = 0x14EU;   /**< Checksum of the whole ROM */
}  // namespace CartridgeHeader

/** @brief  Cartridge type byte (0x147), naming follows pandocs */
enum class CartridgeType {
  ROM_ONLY,                        /**< 0x00 */
  ROM__RAM,                        /**< 0x08 */
  ROM__RAM__BATT,                  /**< 0x09 */
  MMM01,                           /**< 0x0B */
  MMM01__RAM,                      /**< 0x0C */
  MMM01__RAM__BATT,                /**< 0x0D */
  MBC1,                            /**< 0x01 */
  MBC1__RAM,                       /**< 0x02 */
  MCB1__RAM__BATT,                 /**< 0x03 */
  MBC2,                            /**< 0x05 */
  MCB2__BATTERY,                   /**< 0x06 */
  MBC3,                            /**< 0x11 */
  MCB3__RAM,                       /**< 0x12 */
  MCB3__RAM__BATT,                 /**< 0x13 */
  MCB3__TIMER__BATT,               /**< 0x0F */
  MCB3__TIMER__RAM__BATT,          /**< 0x10 */
  MBC5,                            /**< 0x19 */
  MCB5__RAM,                       /**< 0x1A */
  MCB5__RAM__BATT,                 /**< 0x1B */
  MCB5__RUMBLE,                    /**< 0x1C */
  MCB5__RUMBLE__RAM,               /**< 0x1D */
  MCB5__RUMBLE__RAM__BATT,         /**< 0x1E */
  MCB6,                            /**< 0x20 */
  MCB7__SENSOR__RUMBLE__RAM__BATT, /**< 0x22 */
  UNKNOWN                          /**< Anything else */
};

/** @brief  Banking controller family, several CartridgeTypes share one */
enum class Mapper {
  NONE, /**< No banking, 32 KB ROM */
  MBC1, /**< MBC1 */
  MBC3, /**< MBC3, with the real time clock on timer carts */
  MBC5, /**< MBC5 */
};

/** @brief  Destination code (0x14A) */
enum class Destination {
  JAPANESE,     /**< 0x00 */
  NON_JAPANESE, /**< 0x01 */
  UNKNOWN,      /**< Anything else */
};

/** @brief  ROM size code (0x148) */
enum class ROMSize {
  SIZE_32KB,  /**< 0x00, 2 banks */
  SIZE_64KB,  /**< 0x01, 4 banks */
  SIZE_128KB, /**< 0x02, 8 banks */
  SIZE_256KB, /**< 0x03, 16 banks */
  SIZE_512KB, /**< 0x04, 32 banks */
  SIZE_1MB,   /**< 0x05, 64 banks */
  SIZE_2MB,   /**< 0x06, 128 banks */
  SIZE_4MB,   /**< 0x07, 256 banks */
  SIZE_8MB,   /**< 0x08, 512 banks */
  SIZE_1p1MB, /**< 0x52, 72 banks */
  SIZE_1p2MB, /**< 0x53, 80 banks */
  SIZE_1p5MB, /**< 0x54, 96 banks */
  UNKNOWN     /**< Anything else */
};

/** @brief  RAM size code (0x149) */
enum class RAMSize {
  NONE,       /**< 0x00 */
  SIZE_2KB,   /**< 0x01 */
  SIZE_8KB,   /**< 0x02, 1 bank */
  SIZE_32KB,  /**< 0x03, 4 banks */
  SIZE_64KB,  /**< 0x05, 8 banks */
  SIZE_128KB, /**< 0x04, 16 banks */
  UNKNOWN,    /**< Anything else */
};

/**
 * @class   Cartridge
 * @brief   ROM, external RAM and the memory bank controller in front of them
 * @details Parses the header on load, then maps 0x0000 - 0x7FFF and 0xA000 - 0xBFFF through MBC1, MBC3 or
 *          MBC5 banking. Battery RAM, plus the MBC3 clock on timer carts, is saved to and loaded from a .sav file
 */
class Cartridge {
 private:
  Gameboy *gameboy = nullptr; /**< Owning emulator, set by set_gameboy() */
  std::vector<u8> rom_data;   /**< Whole ROM image */
  std::vector<u8> ram_banks;  /**< External RAM, every bank back to back */

  std::string title;       /**< Header title */
  CartridgeType type;      /**< Header cartridge type */
  Destination destination; /**< Header destination */
  ROMSize rom_size;        /**< Header ROM size */
  RAMSize ram_size;        /**< Header RAM size */

  uint16_t header_checksum; /**< Header checksum byte */

  bool supports_cgb; /**< CGB flag set */
  bool supports_sgb; /**< SGB flag set */

  Mapper mapper;     /**< Banking controller */
  u16 rom_bank;      /**< Selected bank for 0x4000 - 0x7FFF */
  u8 ram_bank;       /**< Selected RAM bank or RTC register */
  u8 mbc1_bank2;     /**< MBC1 2-bit upper bank register */
  bool mbc1_mode;    /**< MBC1 banking mode select */
  bool ram_enabled;  /**< RAM enable (0x0A written to 0x0000 - 0x1FFF) */
  Rtc rtc;           /**< MBC3 clock, only used on timer carts */
  u32 rom_hash = 0U; /**< FNV-1a of rom_data */

  u32 getRAMByteSize() const;

  u8 read_rom_bank(u32 bank, Address address);
  u32 low_rom_bank() const;
  u32 high_rom_bank() const;

  void write_mbc1(const Address address, u8 byte);
  void write_mbc3(const Address address, u8 byte);
  void write_mbc5(const Address address, u8 byte);

  bool rtc_selected() const;
  u8 *ram_byte(const Address address);

 public:
  /** @brief  Construct an empty cartridge with no ROM */
  Cartridge();

  /**
   * @brief   Read a ROM file from disk and load it
   * @param   filename ROM file path
   * @return  False if the file can't be read or isn't a valid cartridge
   */
  bool readInfo(const std::string &filename);

  /**
   * @brief   Load a ROM image already in memory and parse its header
   * @param   rom Full ROM contents, taken by value and moved in
   * @return  False if the image is too small to hold a header
   */
  bool load(std::vector<u8> rom);

  /**
   * @brief   Get the cartridge title from the header
   * @return  Title, empty before a ROM is loaded
   */
  const std::string &get_title() const;

  /**
   * @brief   Get the cartridge RAM, the bytes a battery save holds
   * @details Empty for cartridges without RAM. Pair with has_battery() to decide whether to persist it
   * @return  RAM, every bank back to back
   */
  std::vector<u8> &get_ram();

  /**
   * @brief   Read ROM through the current banking
   * @param   address 0x0000 - 0x7FFF
   * @return  ROM byte, bank numbers wrap to the ROM size
   */
  u8 readROM(const Address address);

  /**
   * @brief   Write an MBC control register, ROM itself is read only
   * @param   address 0x0000 - 0x7FFF
   * @param   byte Value written
   */
  void writeROM(const Address address, u8 byte);

  /**
   * @brief   Read external RAM or an MBC3 RTC register
   * @param   address 0xA000 - 0xBFFF
   * @return  RAM byte, 0xFF while RAM is disabled or missing
   */
  u8 readRAM(const Address address);

  /**
   * @brief   Write external RAM or an MBC3 RTC register, ignored while RAM is disabled
   * @param   address 0xA000 - 0xBFFF
   * @param   byte Value written
   */
  void writeRAM(const Address address, u8 byte);

  /**
   * @brief   Check whether cartridge RAM is battery backed and should persist
   * @return  True for battery backed cartridge types
   */
  bool has_battery() const;

  /**
   * @brief   Check whether the cartridge has the MBC3 real time clock
   * @return  True for MBC3 timer cartridge types
   */
  bool has_rtc() const;

  /**
   * @brief   Check whether the header asks for Game Boy Color mode
   * @return  True when the CGB flag is 0x80 (works on both) or 0xC0 (color only)
   */
  bool is_cgb() const {
    return supports_cgb;
  }

  /**
   * @brief   Advance the real time clock, no-op without one
   * @param   clocks Base clock T-cycles elapsed
   */
  void tick(u32 clocks);

  /**
   * @brief   Build the bytes a .sav holds, battery RAM then the clock footer on timer carts
   * @return  Save bytes, empty without a battery
   */
  std::vector<u8> export_save();

  /**
   * @brief   Restore battery RAM and the clock from .sav bytes, a save without the clock footer is fine
   * @param   data Save bytes
   * @param   size Byte count
   */
  void import_save(const u8 *data, std::size_t size);

  /**
   * @brief   Get the banking controller family
   * @return  Mapper parsed from the header
   */
  Mapper get_mapper() const {
    return mapper;
  }

  /**
   * @brief   Get the ROM bank mapped at 0x4000 - 0x7FFF
   * @return  Bank number before wrapping to the ROM size
   */
  u32 get_rom_bank() const {
    return high_rom_bank();
  }

  /**
   * @brief   Get the selected RAM bank or MBC3 RTC register
   * @return  Bank register value
   */
  u8 get_ram_bank() const {
    return ram_bank;
  }

  /**
   * @brief   Get the ROM size in 16 KB banks
   * @return  Bank count, 0 before a ROM is loaded
   */
  u32 get_rom_bank_count() const {
    return rom_data.size() / 0x4000U;
  }

  /**
   * @brief   Load battery RAM from a .sav file, missing files are ignored
   * @param   path Save file path
   */
  void load_save(const std::string &path);

  /**
   * @brief   Write battery RAM to a .sav file, no-op without a battery
   * @details Writes path.tmp first and renames it over path, so the old save survives a failed write
   * @param   path Save file path
   */
  void write_save(const std::string &path);

  /**
   * @brief   Point the cartridge at the emulator that owns it
   * @param   gb Owning emulator
   */
  void set_gameboy(Gameboy *gb);

  /**
   * @brief   Save or load the bank registers, cartridge RAM and the clock
   * @param   io Save state pass
   */
  void serialize(StateIo &io);

  /** @brief  FNV-1a hash of the ROM, ties a save state to the game it came from */
  u32 get_rom_hash() const {
    return rom_hash;
  }
};

/** @} */
