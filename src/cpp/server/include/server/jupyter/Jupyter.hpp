/*
 * Jupyter.hpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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

#ifndef SERVER_JUPYTER_HPP
#define SERVER_JUPYTER_HPP

#include <core/system/Types.hpp>

#include <server/jupyter/JupyterOptions.hpp>

namespace rstudio {
namespace core {

class Error;

} // namespace core
} // namespace rstudio

namespace rstudio {
namespace server {
namespace jupyter {

enum class JupyterSessionType
{
   LAB,
   NOTEBOOK
};

struct JupyterVersionInfo
{
   std::string version;
   std::string defaultVersion;
   std::string versionCommand;
   std::string jupyterExe;
   std::string jupyterCommand;
   std::string friendlyName;
};

class JupyterVersion
{
public:
   JupyterVersion(JupyterSessionType sessionType);

   // test constructor
   JupyterVersion(const JupyterVersionInfo& info);

   std::string toStr() const;

   static const std::string DEFAULT_LAB_VERSION;
   static const std::string DEFAULT_NOTEBOOK_VERSION;

   int majorVersion;
   int minorVersion;
   int patchVersion;

private:
   void initialize(const JupyterVersionInfo& info);
   void parseVersion(const std::string& versionStr,
                     const std::string& defaultVersion = std::string());
};

core::system::Options labOptions();
core::system::Options notebookOptions();

std::vector<std::string> sessionClusters();
std::vector<std::string> adhocClusters();

std::set<std::string> sessionContainerImages();
std::set<std::string> adhocJobContainerImages();

JupyterVersion labVersion();
JupyterVersion notebookVersion();

core::Error initialize();

} // namespace jupyter
} // namespace server
} // namespace rstudio

#endif // SERVER_JUPYTER_OPTIONS_HPP

