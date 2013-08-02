/*
 * ServerLicense.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef SERVER_LICENSE_HPP
#define SERVER_LICENSE_HPP

namespace core {
   class Error;
}

namespace server {
namespace license {

bool isProfessionalEdition();

core::Error initialize();

} // namespace license
} // namespace server

#endif // SERVER_LICENSE_HPP

