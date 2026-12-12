#pragma once

#include "../assembler/abi.hpp"
#include "../diagnostics/diagnostic.hpp"
#include "../diagnostics/errors.hpp"
#include "../diagnostics/warnings.hpp"
#include <string>
#include <format>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <cctype>

namespace plp {

enum class OverwritePolicy { Error, Overwrite };

using symbol_t = std::string;
using value_t = plabi::address_t;

struct SymbolTableConfig {
  std::unordered_map<symbol_t, value_t> predefined;
  OverwritePolicy overwrite_policy = OverwritePolicy::Overwrite;
  bool case_sensitive = true;
  std::uint8_t max_identifier_length = 0xFF;
};

struct NameResolver {
  static void resolve(bool ci, symbol_t& symbol) {
    if(ci) {
      std::transform(symbol.begin(), symbol.end(), symbol.begin(),
      [](unsigned char c){ return std::tolower(c); });
    }
  }
};

class SymbolTable {

  std::unordered_map<symbol_t, value_t> defined_symbols;
  std::unordered_set<symbol_t> forward_declarations;
  SymbolTableConfig config;

  bool check_symbol(const symbol_t &symbol,
                    plc::Diagnostic &what,
                    bool forward=false) {
    if(symbol.size() > this->config.max_identifier_length) {
      what = plc::Diagnostic{
        .severity = plc::Severity::Warning,
        .code = plc::too_long_identifier,
        .message = std::format("symbol is too long ({})", std::to_string(symbol.size())),
        .fix = "try to rename the symbol"
      };
      return false;
    }
    if(!forward &&
      this->config.overwrite_policy != OverwritePolicy::Overwrite && 
      this->defined_symbols.contains(symbol)) {
      what = plc::Diagnostic{
        .severity = plc::Severity::Error,
        .code = plc::redefinition,
        .message = std::format("symbol {} already defined", symbol),
        .fix = "try to rename the symbol"
      };
      return false;
    }
    return true;
  }

  void resolve_symbol(symbol_t& symbol) {
    NameResolver::resolve(!this->config.case_sensitive, symbol);
  }

public:
  SymbolTable(SymbolTableConfig cfg) : defined_symbols(), config(cfg) {
    this->defined_symbols.emplace(cfg.predefined);
  }

  bool define_symbol(symbol_t &symbol, value_t value,
                     plc::Diagnostic &what) {
    this->resolve_symbol(symbol);
    bool ok = this->check_symbol(symbol, what);
    if (!ok)
      return false;

    this->defined_symbols[symbol] = value;
    if(this->forward_declarations.contains(symbol))
      this->forward_declarations.erase(symbol);
    return true;
  }

  bool define_forward(symbol_t &symbol, plc::Diagnostic& what) {
    this->resolve_symbol(symbol);
    bool ok = this->check_symbol(symbol, what);
    if (!ok)
      return false;
    this->forward_declarations.insert(symbol);
    return true;
  }

  bool has_forward_declared_symbols() const noexcept {
    return !this->forward_declarations.empty();
  }

  const std::unordered_set<symbol_t>& get_forward_declared_symbols() const noexcept {
    return this->forward_declarations;
  }

  bool is_defined(const symbol_t& symbol) const noexcept {
    return this->defined_symbols.contains(symbol);
  }

  const std::unordered_map<symbol_t, value_t>& get_defined_symbols() const noexcept {
    return this->defined_symbols;
  }
};

} // namespace plp
