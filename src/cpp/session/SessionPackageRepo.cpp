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
#include <unordered_map>
#include <unordered_set>

#include <boost/algorithm/string.hpp>
#include <boost/algorithm/string/join.hpp>

#include <session/SessionOptionsOverlay.hpp>

#include "SessionPackageRepo.hpp"

namespace rstudio {
namespace session {

namespace {
   // Helper function to build URL paths using boost
   std::string buildUrlPath(const std::string& base, const std::vector<std::string>& segments)
   {
      std::vector<std::string> allParts;
      allParts.push_back(base);
      allParts.insert(allParts.end(), segments.begin(), segments.end());
      return boost::algorithm::join(allParts, "/");
   }
}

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

std::string getP3MLinuxRepo(const std::string& linuxName, const std::string& defaultPPMRepo)
{
   // Default suffix for most repo URLs
   const std::string defaultSuffix = "latest";
   
   static const std::unordered_map<std::string, std::string> specialCases = {
      {"rhel8", "centos8"},
      {"sles155", "opensuse155"},
      {"sles156", "opensuse156"}
   };
   
   // Set of standard distros with 1:1 mapping
   static const std::unordered_set<std::string> standardDistros = {
      "bookworm", "bullseye", "focal", "jammy", "noble", 
      "opensuse155", "opensuse156", "rhel9"
   };
   
   // If Linux name is empty, return default repo
   if (linuxName.empty())
   {
      return buildUrlPath(defaultPPMRepo, {defaultSuffix});
   }
   
   // Check for special cases first
   auto specialIt = specialCases.find(linuxName);
   if (specialIt != specialCases.end())
   {
      return buildUrlPath(defaultPPMRepo, {"__linux__", specialIt->second, defaultSuffix});
   }
   
   // Check if it's a standard distro with 1:1 mapping
   if (standardDistros.find(linuxName) != standardDistros.end())
   {
      return buildUrlPath(defaultPPMRepo, {"__linux__", linuxName, defaultSuffix});
   }
   
   // Default case - just use the generic repo
   return buildUrlPath(defaultPPMRepo, {defaultSuffix});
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
   std::string defaultPackageManagerRepoUrl = options().getOverlayOption(kRDefaultPackageManagerRepoUrl);
#ifdef __linux__
   // For Linux, we want a distro-specific URL if possible
   std::ifstream osReleaseFile("/etc/os-release");
   std::string content((std::istreambuf_iterator<char>(osReleaseFile)), std::istreambuf_iterator<char>());
   std::string id, version, versionCodename;
   std::tie(id, version, versionCodename) = parseOsReleaseContent(content);
   return getP3MLinuxRepo(getP3MLinuxCodename(id, version, versionCodename), defaultPackageManagerRepoUrl);
#else
   // For non-Linux, we can use the generic P3M URL
   return defaultPackageManagerRepoUrl + "/latest";
#endif
}

} // namespace session
} // namespace rstudio
