#ifndef RHEAVERSION_HPP
#define RHEAVERSION_HPP

#include <string>

//Rhea's name and version: the one place to change the version for a release (together with the git tag)
//everything that shows the version reads it from here: the window titles, saved games (PGN player tags),
//the Flight School dialog and its reports
namespace rhea {

inline constexpr const char* NAME = "Rhea";
inline constexpr const char* VERSION = "0.3.0";

//"Rhea 0.3.0"
inline std::string getFullName() {
	return std::string(NAME) + " " + VERSION;
}

} // !namespace rhea

#endif
