/************************************************************************************************
 * @file   cartridge.cpp
 *
 * @brief  Cartridge header parsing, MBC banking and battery RAM
 *
 * @date   2024-11-24
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <algorithm>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <utility>

/* Inter-component Headers */
#include "files.hpp"
#include "gameboy.hpp"
#include "log.hpp"

/* Intra-component Headers */
#include "cartridge.hpp"

static std::string s_getTitle(std::vector<u8> &rom_data) {
  char name[CARTRIDGE_TITLE_LENGTH + 1U] = { 0U };
  for (u8 i = 0U; i < CARTRIDGE_TITLE_LENGTH; i++) {
    name[i] = static_cast<char>(rom_data[CartridgeHeader::title + i]);
  }
  return name;
}

static CartridgeType s_getType(std::vector<u8> &rom_data) {
  CartridgeType type = CartridgeType::UNKNOWN;

  switch (rom_data[CartridgeHeader::cartridge_type]) {
    case 0x00U:
      type = CartridgeType::ROM_ONLY;
      break;
    case 0x01U:
      type = CartridgeType::MBC1;
      break;
    case 0x02U:
      type = CartridgeType::MBC1__RAM;
      break;
    case 0x03U:
      type = CartridgeType::MCB1__RAM__BATT;
      break;
    case 0x05U:
      type = CartridgeType::MBC2;
      break;
    case 0x06U:
      type = CartridgeType::MCB2__BATTERY;
      break;
    case 0x08U:
      type = CartridgeType::ROM__RAM;
      break;
    case 0x09U:
      type = CartridgeType::ROM__RAM__BATT;
      break;
    case 0x0BU:
      type = CartridgeType::MMM01;
      break;
    case 0x0CU:
      type = CartridgeType::MMM01__RAM;
      break;
    case 0x0DU:
      type = CartridgeType::MMM01__RAM__BATT;
      break;
    case 0x0FU:
      type = CartridgeType::MCB3__TIMER__BATT;
      break;
    case 0x10U:
      type = CartridgeType::MCB3__TIMER__RAM__BATT;
      break;
    case 0x11U:
      type = CartridgeType::MBC3;
      break;
    case 0x12U:
      type = CartridgeType::MCB3__RAM;
      break;
    case 0x13U:
      type = CartridgeType::MCB3__RAM__BATT;
      break;
    case 0x19U:
      type = CartridgeType::MBC5;
      break;
    case 0x1AU:
      type = CartridgeType::MCB5__RAM;
      break;
    case 0x1BU:
      type = CartridgeType::MCB5__RAM__BATT;
      break;
    case 0x1CU:
      type = CartridgeType::MCB5__RUMBLE;
      break;
    case 0x1DU:
      type = CartridgeType::MCB5__RUMBLE__RAM;
      break;
    case 0x1EU:
      type = CartridgeType::MCB5__RUMBLE__RAM__BATT;
      break;
    case 0x20U:
      type = CartridgeType::MCB6;
      break;
    case 0x22U:
      type = CartridgeType::MCB7__SENSOR__RUMBLE__RAM__BATT;
      break;
    default:
      type = CartridgeType::UNKNOWN;
      break;
  }

  return type;
}

static Destination s_getDestination(std::vector<u8> &rom_data) {
  Destination dest = Destination::UNKNOWN;

  switch (rom_data[CartridgeHeader::destination_code]) {
    case 0x00U:
      dest = Destination::JAPANESE;
      break;
    case 0x01U:
      dest = Destination::NON_JAPANESE;
      break;
    default:
      dest = Destination::UNKNOWN;
      break;
  }

  return dest;
}

static ROMSize s_getROMSize(std::vector<u8> &rom_data) {
  ROMSize rom_size = ROMSize::UNKNOWN;

  switch (rom_data[CartridgeHeader::rom_size]) {
    case 0x00U:
      rom_size = ROMSize::SIZE_32KB;
      break;
    case 0x01U:
      rom_size = ROMSize::SIZE_64KB;
      break;
    case 0x02U:
      rom_size = ROMSize::SIZE_128KB;
      break;
    case 0x03U:
      rom_size = ROMSize::SIZE_256KB;
      break;
    case 0x04U:
      rom_size = ROMSize::SIZE_512KB;
      break;
    case 0x05U:
      rom_size = ROMSize::SIZE_1MB;
      break;
    case 0x06U:
      rom_size = ROMSize::SIZE_2MB;
      break;
    case 0x07U:
      rom_size = ROMSize::SIZE_4MB;
      break;
    case 0x08U:
      rom_size = ROMSize::SIZE_8MB;
      break;
    case 0x52U:
      rom_size = ROMSize::SIZE_1p1MB;
      break;
    case 0x53U:
      rom_size = ROMSize::SIZE_1p2MB;
      break;
    case 0x54U:
      rom_size = ROMSize::SIZE_1p5MB;
      break;
    default:
      rom_size = ROMSize::UNKNOWN;
      break;
  }

  return rom_size;
}

static RAMSize s_getRAMSize(std::vector<u8> &rom_data) {
  RAMSize ram_size = RAMSize::UNKNOWN;

  switch (rom_data[CartridgeHeader::ram_size]) {
    case 0x00U:
      ram_size = RAMSize::NONE;
      break;
    case 0x02U:
      ram_size = RAMSize::SIZE_8KB;
      break;
    case 0x03U:
      ram_size = RAMSize::SIZE_32KB;
      break;
    case 0x04U:
      ram_size = RAMSize::SIZE_128KB;
      break;
    case 0x05U:
      ram_size = RAMSize::SIZE_64KB;
      break;
  }

  return ram_size;
}

static bool s_checkHeaderChecksum(std::vector<u8> &rom_data) {
  uint8_t header_checksum = rom_data[CartridgeHeader::header_checksum];
  uint8_t calculated_checksum = 0U;
  for (uint16_t address = 0x0134U; address <= 0x014CU; address++) {
    calculated_checksum = calculated_checksum - rom_data[address] - 1;
  }

  if (header_checksum != calculated_checksum) {
    return false;
  }

  return true;
}

static Mapper s_getMapper(CartridgeType type) {
  switch (type) {
    case CartridgeType::MBC1:
    case CartridgeType::MBC1__RAM:
    case CartridgeType::MCB1__RAM__BATT:
      return Mapper::MBC1;
    case CartridgeType::MBC3:
    case CartridgeType::MCB3__RAM:
    case CartridgeType::MCB3__RAM__BATT:
    case CartridgeType::MCB3__TIMER__BATT:
    case CartridgeType::MCB3__TIMER__RAM__BATT:
      return Mapper::MBC3;
    case CartridgeType::MBC5:
    case CartridgeType::MCB5__RAM:
    case CartridgeType::MCB5__RAM__BATT:
    case CartridgeType::MCB5__RUMBLE:
    case CartridgeType::MCB5__RUMBLE__RAM:
    case CartridgeType::MCB5__RUMBLE__RAM__BATT:
      return Mapper::MBC5;
    default:
      return Mapper::NONE;
  }
}

u32 Cartridge::getRAMByteSize() const {
  switch (ram_size) {
    case RAMSize::SIZE_2KB:
      return 2U * 1024U;
    case RAMSize::SIZE_8KB:
      return 8U * 1024U;
    case RAMSize::SIZE_32KB:
      return 32U * 1024U;
    case RAMSize::SIZE_64KB:
      return 64U * 1024U;
    case RAMSize::SIZE_128KB:
      return 128U * 1024U;
    default:
      return 0U;
  }
}

Cartridge::Cartridge() {
  title = "";
  type = CartridgeType::UNKNOWN;
  destination = Destination::UNKNOWN;
  rom_size = ROMSize::UNKNOWN;
  ram_size = RAMSize::UNKNOWN;
  header_checksum = 0U;
  supports_cgb = false;
  supports_sgb = false;
  mapper = Mapper::NONE;
  rom_bank = 1U;
  ram_bank = 0U;
  mbc1_bank2 = 0U;
  mbc1_mode = false;
  ram_enabled = false;
};

bool Cartridge::readInfo(const std::string &filename) {
  std::vector<u8> rom;
  try {
    File::read_file(filename, rom);
  } catch (const std::exception &e) {
    log_error("%s\n", e.what());
    return false;
  }

  return load(std::move(rom));
}

static u32 s_fnv1a(const std::vector<u8> &data) {
  u32 hash = 0x811C9DC5U;
  for (u8 byte : data) {
    hash = (hash ^ byte) * 0x01000193U;
  }
  return hash;
}

bool Cartridge::load(std::vector<u8> rom) {
  /* Anything shorter than the header can't be a cartridge */
  if (rom.size() <= CartridgeHeader::global_checksum + 1U) {
    log_error("ROM too small (%u bytes)\n", static_cast<u32>(rom.size()));
    return false;
  }

  rom_data = std::move(rom);
  if (!s_checkHeaderChecksum(rom_data)) {
    log_error("Invalid header checksum.\n");
  }

  title = s_getTitle(rom_data);
  type = s_getType(rom_data);
  destination = s_getDestination(rom_data);
  rom_size = s_getROMSize(rom_data);
  ram_size = s_getRAMSize(rom_data);

  supports_cgb = rom_data[CartridgeHeader::cgb_flag] == 0x80U || rom_data[CartridgeHeader::cgb_flag] == 0xC0U ? true : false;
  supports_sgb = rom_data[CartridgeHeader::sgb_flag] == 0x03U ? true : false;

  mapper = s_getMapper(type);
  ram_banks.assign(getRAMByteSize(), 0U);
  rom_hash = s_fnv1a(rom_data);

  log_debug("Name: %s\n\r", title.c_str());
  log_debug("Type: %d\n", (int)type);
  log_debug("Rom size: %d\n", (int)rom_size);
  log_debug("Ram size: %d\n", (int)ram_size);

  return true;
}

static u64 s_unix_time() {
  return static_cast<u64>(std::time(nullptr));
}

bool Cartridge::has_rtc() const {
  return type == CartridgeType::MCB3__TIMER__BATT || type == CartridgeType::MCB3__TIMER__RAM__BATT;
}

void Cartridge::tick(u32 clocks) {
  if (has_rtc()) {
    rtc.tick(clocks);
  }
}

std::vector<u8> Cartridge::export_save() {
  if (!has_battery()) {
    return {};
  }

  std::vector<u8> data = ram_banks;
  if (has_rtc()) {
    rtc.serialize(data, s_unix_time());
  }
  return data;
}

void Cartridge::import_save(const u8 *data, std::size_t size) {
  std::size_t ram_bytes = std::min(size, ram_banks.size());
  std::copy(data, data + ram_bytes, ram_banks.begin());
  if (has_rtc() && size > ram_banks.size()) {
    rtc.deserialize(data + ram_banks.size(), size - ram_banks.size(), s_unix_time());
  }
}

bool Cartridge::has_battery() const {
  switch (type) {
    case CartridgeType::ROM__RAM__BATT:
    case CartridgeType::MCB1__RAM__BATT:
    case CartridgeType::MCB3__RAM__BATT:
    case CartridgeType::MCB3__TIMER__BATT:
    case CartridgeType::MCB3__TIMER__RAM__BATT:
    case CartridgeType::MCB5__RAM__BATT:
    case CartridgeType::MCB5__RUMBLE__RAM__BATT:
      return true;
    default:
      return false;
  }
}

const std::string &Cartridge::get_title() const {
  return title;
}

std::vector<u8> &Cartridge::get_ram() {
  return ram_banks;
}

void Cartridge::load_save(const std::string &path) {
  std::ifstream file(path, std::ios::binary);
  if (!has_battery() || !file) {
    return;
  }

  std::vector<u8> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  import_save(data.data(), data.size());
  log_info("Loaded save %s\n", path.c_str());
}

void Cartridge::write_save(const std::string &path) {
  std::vector<u8> data = export_save();
  if (data.empty()) {
    return;
  }

  /* Write a temp file then swap it in, so a crash mid-write never leaves a torn save */
  std::string temp_path = path + ".tmp";
  {
    std::ofstream file(temp_path, std::ios::binary);
    file.write(reinterpret_cast<const char *>(data.data()), data.size());
    if (!file) {
      log_error("Failed to write save %s\n", temp_path.c_str());
      return;
    }
  }

  std::error_code error;
  std::filesystem::rename(temp_path, path, error);
  if (error) {
    log_error("Failed to replace save %s: %s\n", path.c_str(), error.message().c_str());
    return;
  }
  log_debug("Wrote save %s\n", path.c_str());
}

u8 Cartridge::read_rom_bank(u32 bank, Address address) {
  u32 bank_count = rom_data.size() / 0x4000U;
  if (bank_count == 0U) {
    return 0xFFU;
  }

  /* Bank numbers wrap to the ROM size, unused high bits are not wired */
  u32 offset = ((bank % bank_count) * 0x4000U) + (address & 0x3FFFU);
  return rom_data[offset];
}

u32 Cartridge::low_rom_bank() const {
  return (mapper == Mapper::MBC1 && mbc1_mode) ? (mbc1_bank2 << 5U) : 0U;
}

u32 Cartridge::high_rom_bank() const {
  return (mapper == Mapper::MBC1) ? ((mbc1_bank2 << 5U) | rom_bank) : rom_bank;
}

u8 Cartridge::readROM(const Address address) {
  if (MEMORY_IN_RANGE(address, 0x0000U, 0x3FFFU)) {
    return read_rom_bank(low_rom_bank(), address);
  }

  return read_rom_bank(high_rom_bank(), address);
}

void Cartridge::writeROM(const Address address, u8 byte) {
  switch (mapper) {
    case Mapper::MBC1:
      write_mbc1(address, byte);
      break;
    case Mapper::MBC3:
      write_mbc3(address, byte);
      break;
    case Mapper::MBC5:
      write_mbc5(address, byte);
      break;
    default:
      break;
  }
}

void Cartridge::write_mbc1(const Address address, u8 byte) {
  /* Registers by range, RAM enable / ROM bank low 5 bits / bank2 (2 bits) / banking mode */
  if (MEMORY_IN_RANGE(address, 0x0000U, 0x1FFFU)) {
    ram_enabled = (byte & 0x0FU) == 0x0AU;
  } else if (MEMORY_IN_RANGE(address, 0x2000U, 0x3FFFU)) {
    rom_bank = byte & 0x1FU;
    if (rom_bank == 0U) {
      rom_bank = 1U;
    }
  } else if (MEMORY_IN_RANGE(address, 0x4000U, 0x5FFFU)) {
    mbc1_bank2 = byte & 0x03U;
  } else {
    mbc1_mode = byte & 0x01U;
  }
}

void Cartridge::write_mbc3(const Address address, u8 byte) {
  /* Registers by range, RAM and RTC enable / ROM bank (7 bits) / RAM bank or RTC select */
  if (MEMORY_IN_RANGE(address, 0x0000U, 0x1FFFU)) {
    ram_enabled = (byte & 0x0FU) == 0x0AU;
  } else if (MEMORY_IN_RANGE(address, 0x2000U, 0x3FFFU)) {
    rom_bank = byte & 0x7FU;
    if (rom_bank == 0U) {
      rom_bank = 1U;
    }
  } else if (MEMORY_IN_RANGE(address, 0x4000U, 0x5FFFU)) {
    ram_bank = byte;  // 0x00 - 0x03 RAM bank, 0x08 - 0x0C RTC register
  } else {
    rtc.latch(byte);
  }
}

void Cartridge::write_mbc5(const Address address, u8 byte) {
  /* Registers by range, RAM enable / ROM bank low 8 bits / ROM bank bit 8 / RAM bank (4 bits) */
  if (MEMORY_IN_RANGE(address, 0x0000U, 0x1FFFU)) {
    ram_enabled = (byte & 0x0FU) == 0x0AU;
  } else if (MEMORY_IN_RANGE(address, 0x2000U, 0x2FFFU)) {
    rom_bank = (rom_bank & 0x100U) | byte;
  } else if (MEMORY_IN_RANGE(address, 0x3000U, 0x3FFFU)) {
    rom_bank = (rom_bank & 0xFFU) | ((byte & 0x01U) << 8U);
  } else if (MEMORY_IN_RANGE(address, 0x4000U, 0x5FFFU)) {
    ram_bank = byte & 0x0FU;
  }
}

bool Cartridge::rtc_selected() const {
  return mapper == Mapper::MBC3 && ram_bank >= 0x08U;
}

u8 *Cartridge::ram_byte(const Address address) {
  if (!ram_enabled || !MEMORY_IN_RANGE(address, 0xA000U, 0xBFFFU)) {
    return nullptr;
  }

  /* MBC1 only banks RAM through bank2 in mode 1 */
  u32 bank = ram_bank;
  if (mapper == Mapper::MBC1) {
    bank = mbc1_mode ? mbc1_bank2 : 0U;
  }

  u32 ram_address = (bank * 0x2000U) + (address - 0xA000U);
  return ram_address < ram_banks.size() ? &ram_banks[ram_address] : nullptr;
}

u8 Cartridge::readRAM(const Address address) {
  if (ram_enabled && rtc_selected()) {
    return rtc.read(ram_bank - 0x08U);
  }

  u8 *byte = ram_byte(address);
  return byte != nullptr ? *byte : 0xFFU;
}

void Cartridge::writeRAM(const Address address, u8 byte) {
  if (ram_enabled && rtc_selected()) {
    rtc.write(ram_bank - 0x08U, byte);
    return;
  }

  u8 *target = ram_byte(address);
  if (target != nullptr) {
    *target = byte;
  }
}

void Cartridge::set_gameboy(Gameboy *gb) {
  this->gameboy = gb;
}

void Cartridge::serialize(StateIo &io) {
  io.fields(rom_bank, ram_bank, mbc1_bank2, mbc1_mode, ram_enabled, ram_banks);
  rtc.serialize(io, s_unix_time());
}
