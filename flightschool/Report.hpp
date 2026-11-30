#ifndef INCLUDED__FLIGHT_SCHOOL__REPORT_HPP
#define INCLUDED__FLIGHT_SCHOOL__REPORT_HPP

#include <string>

#include "FlightSchool.hpp"

namespace flightschool {

//writes <root>/<stamp>/report.html + report.md, <root>/latest.html + latest.md (copies) and
//<root>/history/<stamp>.tsv (the metrics, read back by the next run for its "was ..." ticks)
//fills output.reportFolder, htmlPath, markdownPath and info.previousRun
void writeReport(const std::string& root, RunOutput& output);

} // !namespace flightschool

#endif
