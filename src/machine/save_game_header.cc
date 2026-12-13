#include "machine/save_game_header.h"
#include <boost/date_time/posix_time/conversion.hpp>
#include <string>
#include <ctime>

SaveGameHeader::SaveGameHeader()
    : title(),
      save_time(boost::posix_time::from_time_t(std::time(nullptr))) {
}

SaveGameHeader::SaveGameHeader(const std::string& in_title)
    : title(in_title),
      save_time(boost::posix_time::from_time_t(std::time(nullptr))) {
}

SaveGameHeader::~SaveGameHeader() {}
