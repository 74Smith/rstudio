/*
 * JupyterOptions.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#ifndef SERVER_JUPYTER_OPTIONS_HPP
#define SERVER_JUPYTER_OPTIONS_HPP

#include <boost/utility.hpp>

#include <core/ProgramOptions.hpp>

namespace rstudio {
namespace server {
namespace jupyter {

// singleton
class Options;
Options& options();

class Options : boost::noncopyable
{
private:
   Options()
   {
   }
   friend Options& options();

   // COPYING: boost::noncopyable

public:
   // read options
   core::ProgramStatus read();
   virtual ~Options() {}

   bool labsEnabled() const { return labsEnabled_; }
   bool notebooksEnabled() const { return notebooksEnabled_; }

   const std::string& jupyterExe() const { return jupyterExe_; }
   const std::string& labCommand() const { return labCommand_; }
   const std::string& labVersion() const { return labVersion_; }
   const std::string& labArgs() const { return labArgs_; }
   const std::string& notebookCommand() const { return notebookCommand_; }
   const std::string& notebookVersion() const { return notebookVersion_; }
   const std::string& notebookArgs() const { return notebookArgs_; }
   const std::string& jupyterSessionPath() const { return jupyterSessionPath_; }


   bool sessionNoProfile() const { return sessionNoProfile_; }
   int sessionCullMinutes() const { return sessionCullMinutes_; }
   int sessionShutdownMinutes() const { return sessionShutdownMinutes_; }
   bool sessionCullConnected() const { return sessionCullConnected_; }

   const std::string& defaultSessionCluster() const { return defaultSessionCluster_; }
   const std::string& sessionClusters() const { return sessionClusters_; }
   const std::string& adhocClusters() const { return adhocClusters_; }
   const std::string& defaultSessionContainerImage() const { return defaultSessionContainerImage_; }
   const std::string& sessionContainerImages() const { return sessionContainerImages_; }
   const std::string& adhocContainerImages() const { return adhocContainerImages_; }

private:
   bool labsEnabled_;
   bool notebooksEnabled_;

   std::string jupyterExe_;
   std::string labCommand_;
   std::string labVersion_;
   std::string labArgs_;
   std::string notebookCommand_;
   std::string notebookVersion_;
   std::string notebookArgs_;
   std::string jupyterSessionPath_;

   bool sessionNoProfile_;
   int sessionCullMinutes_;
   int sessionShutdownMinutes_;
   bool sessionCullConnected_;

   std::string defaultSessionCluster_;
   std::string sessionClusters_;
   std::string adhocClusters_;
   std::string defaultSessionContainerImage_;
   std::string sessionContainerImages_;
   std::string adhocContainerImages_;
};

} // namespace jupyter
} // namespace server
} // namespace rstudio

#endif // SERVER_JUPYTER_OPTIONS_HPP

