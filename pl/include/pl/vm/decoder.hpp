#pragma once

#include "../compiler/assembler/abi.hpp"
#include "../ir/opcode.hpp"
#include "arithmetic.hpp"
#include "executor.hpp"
#include "mmu.hpp"
#include "workspace.hpp"
#include <cstring>

namespace pl {

struct Decoder {

  static constexpr bool is_jump(OpCode op) noexcept {
    return op == OpCode::JumpLiteral || op == OpCode::JumpVar ||
           op == OpCode::JumpIf || op == OpCode::SwitchLiteral ||
           op == OpCode::SwitchVar;
  }

  static Command next(const Session &session) {
    const auto *bytes = session.module.data.bytes;

    Command cmd;
    ip_t ip = session.context.ip;

    if(ip + 13 > session.module.data.header.length)
      throw PlSegmentFault("module ended without a terminator");

    const auto *base = bytes + ip;
    memcpy(&cmd.op, base + opcode_offset, sizeof(OpCode));

    if (Decoder::is_jump(cmd.op))
      memcpy(&cmd.imm, base + imm_offset, sizeof(ip_t));
    else
      memcpy(&cmd.dst, base + dest_offset, sizeof(value_t));

    memcpy(&cmd.a, base + a_offset, sizeof(value_t));
    memcpy(&cmd.b, base + b_offset, sizeof(value_t));

    return cmd;
  }
};

} // namespace pl
