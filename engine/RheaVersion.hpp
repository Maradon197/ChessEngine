#ifndef RHEAVERSION_HPP
#define RHEAVERSION_HPP

#include <string>

namespace rhea {
	inline constexpr const char* NAME = "Rhea";
	inline constexpr const char* VERSION = "0.8 TTCE";

	inline std::string getFullName() {
		return std::string(NAME) + " " + VERSION;
	}

} // !namespace rhea

#endif
