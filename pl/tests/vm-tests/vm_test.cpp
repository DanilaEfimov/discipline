#include "../../include/pl/vm/vm.hpp"
#include "../../include/pl/compiler/assembler/abi.hpp"

#include <cstdint>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

using pl::ExCode;
using pl::OpCode;
using plabi::value_t;

int failures = 0;
const char *current_test = "";

void report(const char *file, int line, const std::string &message) {
  ++failures;
  std::cerr << "FAIL [" << current_test << "] " << file << ":" << line
            << "\n" << message << "\n";
}

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition))                                                          \
      report(__FILE__, __LINE__, std::string("check failed: ") + #condition);  \
  } while (false)

#define CHECK_EQ(actual, expected)                                             \
  do {                                                                         \
    const auto actual_value = (actual);                                        \
    const auto expected_value = (expected);                                    \
    if (!(actual_value == expected_value))                                     \
      report(__FILE__, __LINE__,                                               \
             std::string("expected: ") + std::to_string(expected_value) +      \
                 "\nactual: " + std::to_string(actual_value));                \
  } while (false)

#define RUN(test)                                                              \
  do {                                                                         \
    current_test = #test;                                                      \
    test();                                                                    \
  } while (false)

struct Instruction {
  OpCode op;
  value_t dst = 0;
  value_t a = 0;
  value_t b = 0;
};

constexpr std::size_t data_size = 512;
constexpr std::size_t variable_base = 256;

std::vector<std::uint8_t> make_module_bytes(
    const std::vector<Instruction> &instructions,
    std::size_t total_size = data_size) {
  std::vector<std::uint8_t> bytes(total_size, 0);
  std::size_t offset = 0;

  for (const auto &instruction : instructions) {
    bytes.at(offset) = static_cast<std::uint8_t>(instruction.op);
    std::memcpy(bytes.data() + offset + sizeof(OpCode), &instruction.dst,
                sizeof(value_t));
    std::memcpy(bytes.data() + offset + sizeof(OpCode) + sizeof(value_t),
                &instruction.a, sizeof(value_t));
    std::memcpy(bytes.data() + offset + sizeof(OpCode) + 2 * sizeof(value_t),
                &instruction.b, sizeof(value_t));
    offset += plabi::command_size;
  }

  return bytes;
}

struct ModuleStorage {
  std::vector<std::uint8_t> bytes;
  pl::Module module;

  explicit ModuleStorage(std::vector<Instruction> instructions,
                         std::size_t total_size = data_size)
      : bytes(make_module_bytes(instructions, total_size)) {
    module.data.header.length = bytes.size();
    module.data.bytes = bytes.data();
  }

  ModuleStorage(const ModuleStorage &) = delete;
  ModuleStorage &operator=(const ModuleStorage &) = delete;
  ModuleStorage(ModuleStorage &&) = delete;
  ModuleStorage &operator=(ModuleStorage &&) = delete;
};

Instruction ins(OpCode op, value_t dst = 0, value_t a = 0,
                value_t b = 0) {
  return {op, dst, a, b};
}

pl::RunResult run_one(ModuleStorage &storage, std::string &output,
                      std::string input = {}) {
  std::ostringstream out;
  std::istringstream in(input);
  pl::VM vm({storage.module}, out, in);
  auto result = vm.run();
  output = out.str();
  return result;
}

void test_end_instruction_returns_success() {
  ModuleStorage module({ins(OpCode::End)});
  std::string output;
  const auto result = run_one(module, output);
  CHECK(result.code == ExCode::Success);
  CHECK(result.error.empty());
  CHECK(output.empty());
}

void test_write_literal_and_print() {
  ModuleStorage module({
      ins(OpCode::WriteLiteral, variable_base, static_cast<value_t>('A')),
      ins(OpCode::Print, variable_base),
      ins(OpCode::End),
  });
  std::string output;
  const auto result = run_one(module, output);
  CHECK(result.code == ExCode::Success);
  CHECK(output == std::string("A"));
}

void test_add_multiply_and_divide_literals() {
  ModuleStorage module({
      ins(OpCode::WriteLiteral, variable_base, 20),
      ins(OpCode::AddLiteral, variable_base, 10),
      ins(OpCode::MulLiteral, variable_base, 3),
      ins(OpCode::DivLiteral, variable_base, 2),
      ins(OpCode::WriteLiteral, variable_base + 4, '0'),
      ins(OpCode::AddVar, variable_base + 4, variable_base),
      ins(OpCode::Print, variable_base + 4),
      ins(OpCode::End),
  });
  std::string output;
  const auto result = run_one(module, output);
  CHECK(result.code == ExCode::Success);
  CHECK(output == std::string("]"));
}

void test_variable_arithmetic() {
  ModuleStorage module({
      ins(OpCode::WriteLiteral, variable_base, 18),
      ins(OpCode::WriteLiteral, variable_base + 4, 6),
      ins(OpCode::DivVar, variable_base, variable_base + 4),
      ins(OpCode::MulVar, variable_base, variable_base + 4),
      ins(OpCode::AddVar, variable_base, variable_base + 4),
      ins(OpCode::WriteLiteral, variable_base + 8, '0'),
      ins(OpCode::AddVar, variable_base + 8, variable_base),
      ins(OpCode::Print, variable_base + 8),
      ins(OpCode::End),
  });
  std::string output;
  const auto result = run_one(module, output);
  CHECK(result.code == ExCode::Success);
  CHECK(output == std::string("H"));
}

void test_comparisons_produce_boolean_values() {
  ModuleStorage module({
      ins(OpCode::WriteLiteral, variable_base, 7),
      ins(OpCode::EqualLiteral, variable_base, 7),
      ins(OpCode::WriteLiteral, variable_base + 4, '0'),
      ins(OpCode::AddVar, variable_base + 4, variable_base),
      ins(OpCode::Print, variable_base + 4),
      ins(OpCode::WriteLiteral, variable_base, 3),
      ins(OpCode::LessLiteral, variable_base, 4),
      ins(OpCode::WriteLiteral, variable_base + 8, '0'),
      ins(OpCode::AddVar, variable_base + 8, variable_base),
      ins(OpCode::Print, variable_base + 8),
      ins(OpCode::End),
  });
  std::string output;
  const auto result = run_one(module, output);
  CHECK(result.code == ExCode::Success);
  CHECK(output == std::string("11"));
}

void test_read_reads_a_line_and_prints_it() {
  ModuleStorage module({
      ins(OpCode::Read, variable_base),
      ins(OpCode::Print, variable_base),
      ins(OpCode::Print, variable_base + 1),
      ins(OpCode::Print, variable_base + 2),
      ins(OpCode::End),
  });
  std::string output;
  const auto result = run_one(module, output, "hey\nignored\n");
  CHECK(result.code == ExCode::Success);
  CHECK(output == std::string("hey"));
}

void test_jump_literal_skips_instruction() {
  ModuleStorage module({
      ins(OpCode::JumpLiteral, 26), // skip the next instruction
      ins(OpCode::WriteLiteral, variable_base, 'X'),
      ins(OpCode::WriteLiteral, variable_base, 'Y'),
      ins(OpCode::Print, variable_base),
      ins(OpCode::End),
  });
  std::string output;
  const auto result = run_one(module, output);
  CHECK(result.code == ExCode::Success);
  CHECK(output == std::string("Y"));
}

void test_jump_if_false_continues_with_next_instruction() {
  ModuleStorage module({
      ins(OpCode::WriteLiteral, variable_base, 0),
      ins(OpCode::WriteLiteral, variable_base + 4, 52),
      ins(OpCode::JumpIf, variable_base + 4, variable_base, 0),
      ins(OpCode::WriteLiteral, variable_base + 8, 'F'),
      ins(OpCode::Print, variable_base + 8),
      ins(OpCode::End),
  });
  std::string output;
  const auto result = run_one(module, output);
  CHECK(result.code == ExCode::Success);
  CHECK(output == std::string("F"));
}

void test_jump_if_true_uses_address_stored_in_memory() {
  ModuleStorage module({
      ins(OpCode::WriteLiteral, variable_base, 1),
      ins(OpCode::WriteLiteral, variable_base + 4, 52),
      ins(OpCode::WriteLiteral, variable_base + 8, 78),
      ins(OpCode::JumpIf, variable_base + 4, variable_base, 0),
      ins(OpCode::WriteLiteral, variable_base + 12, 'X'),
      ins(OpCode::WriteLiteral, variable_base + 12, 'T'),
      ins(OpCode::Print, variable_base + 12),
      ins(OpCode::End),
  });
  std::string output;
  const auto result = run_one(module, output);
  CHECK(result.code == ExCode::Success);
  CHECK(output == std::string("T"));
}

void test_jump_variable() {
  ModuleStorage module({
      ins(OpCode::WriteLiteral, variable_base, 39),
      ins(OpCode::JumpVar, variable_base),
      ins(OpCode::WriteLiteral, variable_base + 4, 'X'),
      ins(OpCode::WriteLiteral, variable_base + 4, 'V'),
      ins(OpCode::Print, variable_base + 4),
      ins(OpCode::End),
  });
  std::string output;
  const auto result = run_one(module, output);
  CHECK(result.code == ExCode::Success);
  CHECK(output == std::string("V"));
}

void test_switch_literal_changes_active_session() {
  ModuleStorage first({
      ins(OpCode::SwitchLiteral, 1, 0, 0),
      ins(OpCode::End),
  });
  ModuleStorage second({
      ins(OpCode::WriteLiteral, variable_base, 'S'),
      ins(OpCode::Print, variable_base),
      ins(OpCode::End),
  });
  // SwitchLiteral stores its session index in the shared dst/imm word.
  first.bytes[1] = 1;
  std::ostringstream out;
  std::istringstream in;
  pl::VM vm({first.module, second.module}, out, in);
  const auto result = vm.run();
  CHECK(result.code == ExCode::Success);
  CHECK(out.str() == std::string("S"));
}


void test_write_variable_uses_indirect_address_and_value() {
  ModuleStorage module({
      ins(OpCode::WriteLiteral, variable_base, variable_base + 8),
      ins(OpCode::WriteLiteral, variable_base + 4, 'W'),
      ins(OpCode::WriteVar, variable_base, variable_base + 4),
      ins(OpCode::Print, variable_base + 8),
      ins(OpCode::End),
  });
  std::string output;
  const auto result = run_one(module, output);
  CHECK(result.code == ExCode::Success);
  CHECK(output == std::string("W"));
}

void test_variable_comparisons() {
  ModuleStorage module({
      ins(OpCode::WriteLiteral, variable_base, 7),
      ins(OpCode::WriteLiteral, variable_base + 4, 7),
      ins(OpCode::EqualVar, variable_base, variable_base + 4),
      ins(OpCode::WriteLiteral, variable_base + 8, '0'),
      ins(OpCode::AddVar, variable_base + 8, variable_base),
      ins(OpCode::Print, variable_base + 8),
      ins(OpCode::WriteLiteral, variable_base + 12, 3),
      ins(OpCode::WriteLiteral, variable_base + 16, 4),
      ins(OpCode::LessVar, variable_base + 12, variable_base + 16),
      ins(OpCode::WriteLiteral, variable_base + 20, '0'),
      ins(OpCode::AddVar, variable_base + 20, variable_base + 12),
      ins(OpCode::Print, variable_base + 20),
      ins(OpCode::End),
  });
  std::string output;
  const auto result = run_one(module, output);
  CHECK(result.code == ExCode::Success);
  CHECK(output == std::string("11"));
}

void test_right_literal_and_right_variable_skip_one_instruction() {
  {
    ModuleStorage module({
        ins(OpCode::RightLiteral, plabi::command_size),
        ins(OpCode::WriteLiteral, variable_base, 'X'),
        ins(OpCode::WriteLiteral, variable_base, 'R'),
        ins(OpCode::Print, variable_base),
        ins(OpCode::End),
    });
    std::string output;
    const auto result = run_one(module, output);
    CHECK(result.code == ExCode::Success);
    CHECK(output == std::string("R"));
  }
  {
    ModuleStorage module({
        ins(OpCode::WriteLiteral, variable_base, plabi::command_size),
        ins(OpCode::RightVar, variable_base),
        ins(OpCode::WriteLiteral, variable_base + 4, 'X'),
        ins(OpCode::WriteLiteral, variable_base + 4, 'V'),
        ins(OpCode::Print, variable_base + 4),
        ins(OpCode::End),
    });
    std::string output;
    const auto result = run_one(module, output);
    CHECK(result.code == ExCode::Success);
    CHECK(output == std::string("V"));
  }
}

void test_left_literal_and_left_variable_adjust_instruction_pointer() {
  {
    ModuleStorage module({
        ins(OpCode::RightLiteral, plabi::command_size),
        ins(OpCode::JumpLiteral, 39),
        ins(OpCode::LeftLiteral, 2 * plabi::command_size),
        ins(OpCode::WriteLiteral, variable_base, 'L'),
        ins(OpCode::Print, variable_base),
        ins(OpCode::End),
    });
    std::string output;
    const auto result = run_one(module, output);
    CHECK(result.code == ExCode::Success);
    CHECK(output == std::string("L"));
  }
  {
    ModuleStorage module({
        ins(OpCode::WriteLiteral, variable_base, 2 * plabi::command_size),
        ins(OpCode::RightLiteral, plabi::command_size),
        ins(OpCode::JumpLiteral, 52),
        ins(OpCode::LeftVar, variable_base),
        ins(OpCode::WriteLiteral, variable_base + 4, 'V'),
        ins(OpCode::Print, variable_base + 4),
        ins(OpCode::End),
    });
    std::string output;
    const auto result = run_one(module, output);
    CHECK(result.code == ExCode::Success);
    CHECK(output == std::string("V"));
  }
}

void test_switch_variable_changes_active_session() {
  ModuleStorage first({
      ins(OpCode::WriteLiteral, variable_base, 1),
      ins(OpCode::SwitchVar, variable_base),
      ins(OpCode::End),
  });
  ModuleStorage second({
      ins(OpCode::WriteLiteral, variable_base, 'V'),
      ins(OpCode::Print, variable_base),
      ins(OpCode::End),
  });
  std::ostringstream out;
  std::istringstream in;
  pl::VM vm({first.module, second.module}, out, in);
  const auto result = vm.run();
  CHECK(result.code == ExCode::Success);
  CHECK(out.str() == std::string("V"));
}

void test_read_rejects_input_that_does_not_fit() {
  ModuleStorage module({
      ins(OpCode::Read, variable_base),
      ins(OpCode::End),
  });
  std::string input(300, 'x');
  std::string output;
  const auto result = run_one(module, output, input + "\n");
  CHECK(result.code == ExCode::RuntimeError);
  CHECK(!result.error.empty());
}

void test_division_by_zero_is_reported_as_runtime_error() {
  ModuleStorage module({
      ins(OpCode::WriteLiteral, variable_base, 10),
      ins(OpCode::DivLiteral, variable_base, 0),
      ins(OpCode::End),
  });
  std::string output;
  const auto result = run_one(module, output);
  CHECK(result.code == ExCode::RuntimeError);
  CHECK(!result.error.empty());
}

void test_invalid_memory_address_is_segment_fault() {
  ModuleStorage module({
      ins(OpCode::WriteLiteral, data_size - sizeof(value_t) + 1, 1),
      ins(OpCode::End),
  });
  std::string output;
  const auto result = run_one(module, output);
  CHECK(result.code == ExCode::SegmentFault);
  CHECK(!result.error.empty());
}

void test_missing_terminator_is_segment_fault() {
  ModuleStorage module({ins(OpCode::RightLiteral, plabi::command_size)},
                       plabi::command_size + 7);
  std::string output;
  const auto result = run_one(module, output);
  CHECK(result.code == ExCode::SegmentFault);
  CHECK(!result.error.empty());
}

void test_unknown_opcode_is_reported() {
  ModuleStorage module({ins(static_cast<OpCode>(0xFF)), ins(OpCode::End)});
  std::string output;
  const auto result = run_one(module, output);
  CHECK(result.code == ExCode::UndefinedCommand);
  CHECK(!result.error.empty());
}

} // namespace

int main() {
  RUN(test_end_instruction_returns_success);
  RUN(test_write_literal_and_print);
  RUN(test_add_multiply_and_divide_literals);
  RUN(test_variable_arithmetic);
  RUN(test_comparisons_produce_boolean_values);
  RUN(test_read_reads_a_line_and_prints_it);
  RUN(test_jump_literal_skips_instruction);
  RUN(test_jump_if_false_continues_with_next_instruction);
  RUN(test_jump_if_true_uses_address_stored_in_memory);
  RUN(test_jump_variable);
  RUN(test_switch_literal_changes_active_session);
  RUN(test_write_variable_uses_indirect_address_and_value);
  RUN(test_variable_comparisons);
  RUN(test_right_literal_and_right_variable_skip_one_instruction);
  RUN(test_left_literal_and_left_variable_adjust_instruction_pointer);
  RUN(test_switch_variable_changes_active_session);
  RUN(test_read_rejects_input_that_does_not_fit);
  RUN(test_division_by_zero_is_reported_as_runtime_error);
  RUN(test_invalid_memory_address_is_segment_fault);
  RUN(test_missing_terminator_is_segment_fault);
  RUN(test_unknown_opcode_is_reported);

  if (failures != 0) {
    std::cerr << "\n" << failures << " check(s) failed\n";
    return 1;
  }

  std::cout << "all VM tests passed\n";
  return 0;
}
