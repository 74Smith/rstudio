/*
 * PyVersionsPosix.cpp
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <core/py_util/PyVersionsPosix.hpp>

#include <core/FileSerializer.hpp>

namespace rstudio {
namespace core {
namespace py_util {

json::Object pyVersionToJson(const py_util::PyVersion& version)
{
   json::Object versionJson;
   versionJson["version"] = version.version();
   versionJson["path"] = version.path().getAbsolutePath();

   return versionJson;
}

json::Array versionsToJson(const std::vector<PyVersion> &versions)
{
   json::Array versionsJson;
   std::transform(versions.begin(),
                  versions.end(),
                  std::back_inserter(versionsJson),
                  pyVersionToJson);
   return versionsJson;
}

Error writePyVersionsToFile(const FilePath &filePath, const std::vector<PyVersion> &versions)
{
   return core::writeStringToFile(filePath, versionsToJson(versions).writeFormatted());
}

bool PyVersionNumber::parse(const std::string &number)
{
   boost::regex re("(\\d+)\\.(\\d+)(?:.(\\d+))?");
   boost::smatch match;
   boost::match_flag_type flags = boost::match_default;

   LOG_DEBUG_MESSAGE("PyVersionsNumber scanning: " + number);
   PyVersionNumber ver;
   if (regex_utils::search(number, match, re, flags))
   {
      versionMajor_ = safe_convert::stringTo<int>(match[1], 0);
      versionMinor_ = safe_convert::stringTo<int>(match[2], 0);
      std::string match3 = match[3];
      if (!match3.empty())
         versionPatch_ = safe_convert::stringTo<int>(match3, 0);
      LOG_DEBUG_MESSAGE("Found nums: " + std::to_string(versionMajor_));
   }

   return !empty();
}

bool PyVersionNumber::operator<(const PyVersionNumber &other) const
{
   if (versionMajor() == other.versionMajor() && versionMinor() == other.versionMinor())
      return versionPatch() < other.versionPatch();
   else if (versionMajor() == other.versionMajor())
      return versionMinor() < other.versionMinor();
   else
      return versionMajor() < other.versionMajor();
}

bool PyVersionNumber::operator==(const PyVersionNumber &other) const
{
   return versionMajor() == other.versionMajor() &&
         versionMinor() == other.versionMinor() &&
         versionPatch() == other.versionPatch();
}

bool PyVersionNumber::operator!=(const PyVersionNumber &other) const
{
   return !(*this == other);
}

PyVersionNumber::operator std::string() const
{
   return safe_convert::numberToString(versionMajor_) + "." +
         safe_convert::numberToString(versionMinor_) + "." +
         safe_convert::numberToString(versionPatch_);
}

} // namespace py_util
} // namespace core
} // namespace rstudio
