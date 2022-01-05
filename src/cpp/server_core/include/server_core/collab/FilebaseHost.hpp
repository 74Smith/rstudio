/*
 * FilebaseHost.hpp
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

#ifndef SESSION_FILEBASE_HOST_HPP
#define SESSION_FILEBASE_HOST_HPP

#include <boost/function.hpp>
#include <boost/noncopyable.hpp>
#include <boost/enable_shared_from_this.hpp>

namespace rstudio {
namespace core {
   class Error;
   namespace system {
      class ProcessOptions;
      class ProcessCallbacks;
   }
}
}
 
namespace rstudio {
namespace server_core {
namespace collab { 

typedef boost::function<core::Error (
  const std::string& executable,
  const std::vector<std::string>& args,
  const core::system::ProcessOptions& options,
  const core::system::ProcessCallbacks& cb)> SupervisedRunner;

class FilebaseHost : boost::noncopyable,
                     public boost::enable_shared_from_this<FilebaseHost>
{
public:
   FilebaseHost();
   core::Error start(const std::string& basePath,
                     const std::string& initialDataPath,
                     SupervisedRunner& supervisor,
                     boost::function<void(int)> onStarted,
                     boost::function<void(core::Error)> onError,
                     boost::function<void()> onCompleted);
private:
   bool onContinue();
   void onStdout(const std::string& output);
   void onStderr(const std::string& output);
   void onCompleted(int exitStatus);

   bool initialized_;
   std::string output_;
   boost::function<void(int)> onStarted_;
   boost::function<void(core::Error)> onError_;
   boost::function<void()> onCompleted_;
};

} // namespace collab
} // namespace server_core
} // namespace rstudio

#endif

