/*
 * SpawnerVersion.hpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef SPAWNER_VERSION_HPP
#define SPAWNER_VERSION_HPP

#include <core/Version.hpp>

namespace {

// current version number of the Job Spawner
// this can be updated by an outside source, such as a build system
const char* VersionNum = "0.1";

} // anonymous namespace

namespace rstudio {
namespace spawner {

class Version : boost::noncopyable
{
private:
   // singleton
   friend Version& version();
   Version() : version_(VersionNum) {}

   core::Version version_;

public:
   int versionMajor() const { return version_.versionMajor(); }
   int versionMinor() const { return version_.versionMinor(); }
};

Version& version() { static Version instance; return instance; }

} // end namespace spawner
} // end namespace rstudio

#endif /* CORE_VERSION_HPP */
