# Copyright (C) 2009-12 by RStudio, Inc.
#
# Unless you have received this program directly from RStudio pursuant
# to the terms of a commercial license agreement with RStudio, then
# this program is licensed to you under the terms of version 3 of the
# GNU Affero General Public License. This program is distributed WITHOUT
# ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
# MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
# AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.

import sys
import logging
from logging import FileHandler, StreamHandler
from logging.handlers import SysLogHandler

# global logger
_log = logging.getLogger('rserver-metrics')

def get_log():
    global _log
    return _log

def initialize_log(log, options):
    # clear existing log handlers
    log.handlers = []

    # configure log formatting
    formatter = logging.Formatter(options['log-format'])

    # configure logging level
    try:
        log_level = getattr(logging, options['log-level'].upper())
    except AttributeError:
        log_level = logging.INFO
        log.warn("Unknown logging level: %s" % (options['log-level']))

    log.setLevel(log_level)

    # add filehandler for log file
    if options['log-file']:
        _configure_file(log, options)

    # add sysloghandler
    if options['log-syslog'] == 'True':
        _configure_syslog(log, options)

    # add streamhandler for stderr
    if options['log-stderr'] == 'True':
        _configure_stream(log, options)

    for handler in log.handlers:
        handler.setFormatter(formatter)
        handler.setLevel(log_level)

def _configure_stream(log, options):
    streamhandler = StreamHandler(sys.stderr)
    log.addHandler(streamhandler)


def _configure_file(log, options):
    filehandler = FileHandler(options['log-file'])
    log.addHandler(filehandler)


def _configure_syslog(log, options):
    sysloghandler = SysLogHandler(facility=SysLogHandler.LOG_USER)
    log.addHandler(sysloghandler)

