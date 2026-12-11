#pragma once

#include "../../ir/opcode.hpp"
#include <cstdint>

namespace plabi {

using value_t = uint32_t;
using command_t = value_t;
using offset_t = int64_t;
using address_t = uint64_t;
using ip_t = value_t;

struct Command {
  pl::OpCode op;
  union {
    value_t dst;
    ip_t imm;
  };
  value_t a, b;
};

// ! compiler makes a padding length of 16 bytes for decoder conveyor (see
// ! decoder.hpp) ! 13 bytes of OpCode End to forcfully interrupt a programm
inline constexpr std::size_t command_non_required_slots_size =
    3 * sizeof(value_t);

// ! [opcode] [dest | imm] [a] [b]
// ! ^^^ abi format offsets vvv
inline constexpr std::size_t opcode_offset = 0;
inline constexpr std::size_t dest_offset = sizeof(pl::OpCode) + opcode_offset;
inline constexpr std::size_t imm_offset = dest_offset;
inline constexpr std::size_t a_offset = sizeof(value_t) + dest_offset;
inline constexpr std::size_t b_offset = sizeof(value_t) + a_offset;
inline constexpr std::size_t command_size = b_offset + sizeof(value_t);

} // namespace plabi
