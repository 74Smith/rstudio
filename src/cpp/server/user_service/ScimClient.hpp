/*
 * ScimClient.hpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

#ifndef SCIM_CLIENT_HPP
#define SCIM_CLIENT_HPP

#include <functional>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <shared_core/Error.hpp>

namespace rstudio {
namespace server {
namespace user_service {

using SendRequestFunction = std::function<core::Error(const core::http::Request&, core::http::Response*)>;

static constexpr const char* kUserExtSchema =
    "urn:rstudio:params:scim:schemas:extension:"
    "workbench:1.0:User";

class ScimClient
{
public:
  ScimClient(SendRequestFunction sendRequest);
  ~ScimClient() = default;

  core::Error lockUser(const std::string& username) const;
  core::Error unlockUser(const std::string& username) const;
  core::Error updateLastSignIn(const std::string& username, const boost::posix_time::ptime& signInTime ) const;

private:
  void encodeFilter(std::string& filterString) const;
  core::Error getUserId(const std::string& username, std::string& userId) const;
  core::Error patchUser(const std::string& userId, const std::string& patch) const;
  SendRequestFunction sendRequest_;

};

} // namespace user_service
} // namespace server
} // namespace rstudio

#endif
