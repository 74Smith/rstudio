#
# CMakeLists.txt
#
# Copyright (C) 2009-12 by RStudio, Inc.
#
#

project (RSERVER_METRICS)

install(PROGRAMS rserver-metrics
        DESTINATION ${RSTUDIO_INSTALL_SUPPORTING}/metrics)

install(PROGRAMS active-sessions
        DESTINATION ${RSTUDIO_INSTALL_SUPPORTING}/metrics)

install(PROGRAMS rserver-utilization
        DESTINATION ${RSTUDIO_INSTALL_SUPPORTING}/metrics)

install(DIRECTORY conf
        DESTINATION ${RSTUDIO_INSTALL_SUPPORTING}/metrics)

install(DIRECTORY lib
        DESTINATION ${RSTUDIO_INSTALL_SUPPORTING}/metrics)

install(DIRECTORY plugins
        DESTINATION ${RSTUDIO_INSTALL_SUPPORTING}/metrics)

install(DIRECTORY external
        DESTINATION ${RSTUDIO_INSTALL_SUPPORTING}/metrics)





