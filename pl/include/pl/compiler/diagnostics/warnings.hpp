#pragma once

#define WARNING_CODE inline constexpr const char *

namespace plc {

// arithmetic W0* vvv
WARNING_CODE literal_out_of_range = "W01";

// symbols W1* vvv
WARNING_CODE too_long_identifier = "W11";

} // namespace plc
