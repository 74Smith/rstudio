/*
 * LoadBalancerDb.hpp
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

#ifndef SERVER_LOAD_BALANCER_DB_HPP
#define SERVER_LOAD_BALANCER_DB_HPP

#include <string>

#include "Node.hpp"

namespace rstudio {
namespace server {
namespace load_balancer {

std::string insertNodeSQL(const Node& node);

std::string selectClusterSQL();
std::string selectNodeSQL(const std::string& host, const std::string& port);

std::string updateNodeStatusSQL(Node* pNode);

} // namespace load_balancer
} // namespace server
} // namespace rstudio

#endif // SERVER_LOAD_BALANCER_DB_HPP

