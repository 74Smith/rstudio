/*
 * ServerNginx.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#include <vector>


#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/FilePath.hpp>

#include <core/system/PosixSystem.hpp>

#include <server/ServerProcessMonitor.hpp>

#include <server/ServerOptionsOverlay.hpp>

using namespace core;

namespace server {
namespace addins {
namespace nginx {
      
namespace {



} // anonymous namespace

Error initialize()
{
   // read the option
   std::string nginxPathOption = server::options().getOverlayOption(
                                                kServerNginxPathOption);

   // calculate the real path
   FilePath nginxPath;
   Error error = core::system::realPath(nginxPathOption, &nginxPath);
   if (error)
      return error;

   // register with the process monitor
   std::vector<std::string> args;
   processMonitor().registerProcess(nginxPath, args, true);
   
   return Success();
}

} // namespace nginx
} // namespace addins
} // namespace server

