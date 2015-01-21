/*
 * RRDExport.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef MONITOR_RRD_EXPORT_HPP
#define MONITOR_RRD_EXPORT_HPP

#include <boost/shared_ptr.hpp>

#include <core/http/AsyncConnection.hpp>

#include <monitor/rrd/RRDGraph.hpp>

namespace rstudio {
namespace monitor {
namespace rrd {

void handleRrdFlotRequest(
                 RRDGraph* pRRDGraph,
                 boost::shared_ptr<core::http::AsyncConnection> pConnection);

void handleRrdRickshawRequest(
                 RRDGraph* pRRDGraph,
                 boost::shared_ptr<core::http::AsyncConnection> pConnection);

void handleRrdGraphRequest(
                RRDGraph* pRRDGraph,
                boost::shared_ptr<core::http::AsyncConnection> pConnection);

} // namespace rrd
} // namespace monitor
} // namespace rstudio


#endif // MONITOR_RRD_EXPORT_HPP
