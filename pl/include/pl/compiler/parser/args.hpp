#pragma once

#include "../../ir/signatures.hpp"
#include "../tokenizer/tokenizer.hpp"
#include "../tokenizer/literal.hpp"
#include "../diagnostics/errors.hpp"
#include "../diagnostics/warnings.hpp"
#include "symbols.hpp"
#include "ast.hpp"

namespace plp {

using token_t = plc::Token;

class ArgsLine {
  std::span<const token_t> tokens;
  int seen;

public:
  ArgsLine(std::span<const token_t> tokens) : tokens(tokens), seen(0) {}

  /**
   * @brief searchs the next argument token
   * @param t token to write the current value
   * @return true if next exists
   * @return false otherwise
   */
  bool next(token_t &t) {
    for (int i = this->seen; i < this->tokens.size(); ++i) {
      const token_t &current = this->tokens[i];
      if (current.category != plc::TokenCategory::Identifier &&
          current.category != plc::TokenCategory::Literal)
        continue;
      t = current;
      this->seen = i;
      return true;
    }
    return false;
  }

  void reset() {
    this->seen = 0;
  }
};

inline pl::ValueCategory categorize_value(const token_t &token) {
  switch (token.category) {
  case plc::TokenCategory::Identifier:
    return pl::ValueCategory::Variable;
  case plc::TokenCategory::Literal:
    return pl::ValueCategory::Literal;
  default:
    return pl::ValueCategory::None;
  }
}

class ValueResolver {
    const SymbolTable& symbol_table;

public:
    ValueResolver(const SymbolTable& st) : symbol_table(st) {}

    std::optional<plabi::value_t> resolve_literal(const token_t& token, plc::Diagnostic& what) {
      const char prefix_char = token.lexeme[1];
      const plc::LiteralPrefix prefix = plc::resolve_prefix(prefix_char);
      if (prefix == plc::LiteralPrefix::NotAprefix) {
          what = plc::Diagnostic{
              .severity = plc::Severity::Error,
              .code = plc::invalid_value,
              .span = token.position,
              .message = std::format("given a literal value with invalid prefix '{}'", prefix_char)
          };
          return std::nullopt;
      }

      const std::size_t base = [prefix] {
          switch (prefix) {
              case plc::LiteralPrefix::Bin: return 2u;
              case plc::LiteralPrefix::Dec: return 10u;
              case plc::LiteralPrefix::Hex: return 16u;
              default: throw std::runtime_error("plc::ValueResolver::resolve_literal: prefix is not allowed");
          }
      }();

      const auto digit_value = (base == 16)
          ? &plc::TokenRecognizer::hex_digit_value
          : &plc::TokenRecognizer::dec_digit_value;

      std::size_t value = 0;
      for (std::size_t i = 2; i < token.lexeme.size(); ++i)
          value = value * base + digit_value(token.lexeme[i]);   // <-- p больше не нужен

      if (value > std::numeric_limits<plabi::value_t>::max())
          what = plc::Diagnostic{
              .severity = plc::Severity::Warning,
              .code = plc::literal_out_of_range,
              .span = token.position,
              .message = "literal value is overflowed"
          };

      return plabi::value_t(value);
    }

    std::optional<plabi::value_t> resolve_variable(const token_t& token, plc::Diagnostic& what) {
      bool defined = this->symbol_table.is_defined(token.lexeme);
      if(!defined)
        return std::nullopt;
      return this->symbol_table.get_defined_symbols().at(token.lexeme);
    }

    std::optional<plabi::value_t> resolve_value(const token_t& token, 
                    pl::ValueCategory category, plc::Diagnostic& what) {
      switch(category) {
        case pl::ValueCategory::Literal: return this->resolve_literal(token, what);
        case pl::ValueCategory::Variable: return this->resolve_variable(token, what);
        default:
          what = plc::Diagnostic{
            .severity=plc::Severity::Error,
            .code=plc::invalid_value,
            .span=token.position,
            .message=std::format("given invalid value term '{}'", token.lexeme)
          };
          return std::nullopt;
      }
    }
};

} // namespace plp
