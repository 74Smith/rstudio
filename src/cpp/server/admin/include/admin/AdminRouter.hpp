/*
 * AdminRouter.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#ifndef SERVER_ADMIN_ROUTER_HPP
#define SERVER_ADMIN_ROUTER_HPP

#include <iosfwd>

#include <boost/function.hpp>

#include <core/http/UriHandler.hpp>
#include <core/http/AsyncUriHandler.hpp>

namespace core {
   class Error;
}

namespace admin {

// add an async handler for the specified prefix within the admin dir
void addHandler(const std::string& prefix,
                const core::http::AsyncUriHandlerFunction& handler);

// add a blocking handler for the specified prefix within the admin dir
void addBlockingHandler(const std::string& prefix,
                        const core::http::UriHandlerFunction& handler);


// add a high level page handler (will render it's content inside
// the bootstrap scaffolding for the admin)
typedef boost::function<core::Error(const core::http::Request&,
                                    std::ostream&)> PageHandlerFunction;
void addPageHandler(const std::string& page,
                    const PageHandlerFunction& handler);

// schedule some periodic work
void schedulePeriodicWork(const boost::posix_time::time_duration& period,
                          const boost::function<bool()> &execute,
                          bool immediate = false);


} // namespace admin

#endif // SERVER_ADMIN_ROUTER_HPP

