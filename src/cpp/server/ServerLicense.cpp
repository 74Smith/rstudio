/*
 * ServerLicense.cpp
 *
 * Copyright (C) 2021 by RStudio, PBC
 *
 */

#include <server/ServerLicense.hpp>

#include <shared_core/Error.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace license {

bool isProfessionalEdition()
{
   return true;
}

Error initialize()
{
   return Success();
}

} // namespace license
} // namespace server
} // namespace rstudio
