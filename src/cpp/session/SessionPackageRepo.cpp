/*
 * SessionPackageRepo.cpp
 *
 * Copyright (C) 2024 by Posit Software, PBC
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

#include <fstream>
#include <sstream>
#include <tuple>
#include <vector>

#include <boost/algorithm/string.hpp>

#include "SessionPackageRepo.hpp"

namespace rstudio {
namespace session {

std::string getP3MLinuxCodename(const std::string& id,
                                const std::string& version,
                                const std::string& versionCodename)
{
   // For Debian and Ubuntu, we can just use the codename
   if (id == "debian" || id == "ubuntu")
   {
      return versionCodename;
   }
   else if (id == "rhel")
   {
      // For RHEL, we use the id and major version number
      std::vector<std::string> parts;
      boost::split(parts, version, boost::is_any_of("."));
      if (parts.size() > 1)
      {
         return id + parts[0];
      }
      else
      {
         return id + version;
      } 
   }
   else if (id == "sles" || boost::algorithm::starts_with(id, "opensuse"))
   {
      std::string distroId = id == "sles" ? id : "opensuse";
      // For sles and opensuse we use the id and major and minor version number
      // stripped of any dot serparator
      std::vector<std::string> parts;
      boost::split(parts, version, boost::is_any_of("."));
      if (parts.size() > 1)
      {
         return distroId + parts[0] + parts[1];
      }
      else
      {
         return distroId + version;
      }
   }
   else
   {
      return "";
   }
}

std::string getP3MLinuxRepo(const std::string& linuxName)
{
   // The following Linux names have 1:1 mappings to a P3M repository URL
   auto repoNames = {
      "bookworm", 
      "bullseye", 
      "focal", 
      "jammy", 
      "noble", 
      "opensuse155", 
      "opensuse156", 
      "rhel9"
   };
   
   // First check for an empty name, and default to the genreic P3M repo in that case.
   // Then handle Linux names with a 1:1 mapping to a P3M repo.
   // Then handle the special cases which map to different P3M reposs.
   // Otherwise, default to the generic P3M repo.
   if (linuxName.empty())
   {
      return kGenericP3MRepo;
   }
   else if (std::find(repoNames.begin(), repoNames.end(), linuxName) != repoNames.end())
   {
      return "https://packagemanager.posit.co/cran/__linux__/" + linuxName + "/latest";
   }
   else if (linuxName == "rhel8")
   {
      return "https://packagemanager.posit.co/cran/__linux__/centos8/latest";
   }
   else if (linuxName == "sles155")
   {
      return "https://packagemanager.posit.co/cran/__linux__/opensuse155/latest";
   }
   else if (linuxName == "sles156")
   {
      return "https://packagemanager.posit.co/cran/__linux__/opensuse156/latest";
   }
   else
   {
      return kGenericP3MRepo;
   }
}

std::tuple<std::string, std::string, std::string> parseOsReleaseContent(const std::string& content)
{
   std::string id = "";
   std::string version = "";
   std::string versionCodename = "";
   std::istringstream osReleaseStream(content);
   std::string line;
   while (std::getline(osReleaseStream, line))
   {
      if (versionCodename.empty() && boost::starts_with(line, "VERSION_CODENAME="))
      {
         versionCodename = line.substr(strlen("VERSION_CODENAME="));
         boost::trim_if(versionCodename, boost::is_any_of("\""));
      }
      else if (id.empty() && boost::starts_with(line, "ID="))
      {
         id = line.substr(strlen("ID="));
         boost::trim_if(id, boost::is_any_of("\""));
      }
      else if (version.empty() && boost::starts_with(line, "VERSION_ID="))
      {
         version = line.substr(strlen("VERSION_ID="));
         boost::trim_if(version, boost::is_any_of("\""));
      }
   }
   return std::make_tuple(id, version, versionCodename);
}

std::string getP3MBinaryPackageRepo()
{
#ifdef __linux__
   // For Linux, we want a distro-specific URL if possible
   std::ifstream osReleaseFile("/etc/os-release");
   std::string content((std::istreambuf_iterator<char>(osReleaseFile)), std::istreambuf_iterator<char>());
   std::string id, version, versionCodename;
   std::tie(id, version, versionCodename) = parseOsReleaseContent(content);
   return getP3MLinuxRepo(getP3MLinuxCodename(id, version, versionCodename));
#else
   // For non-Linux, we can use the generic P3M URL
   return kGenericP3MRepo;
#endif
}

} // namespace session
} // namespace rstudio
