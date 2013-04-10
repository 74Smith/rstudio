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

using namespace core;

namespace server {
namespace addins {
namespace nginx {
      
namespace {



} // anonymous namespace

Error initialize()
{
   // TODO: does the process monitor need some type of retry queue
   // for processes which can't be started right away?

   // TODO: do we need to ensure that existing processes are dead
   // before we try to start new ones (or have the retry logic
   // described above)


   
   return Success();
}

} // namespace nginx
} // namespace addins
} // namespace server

