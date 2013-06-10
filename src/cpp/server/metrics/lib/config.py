# Copyright (C) 2009-12 by RStudio, Inc.
#
# Unless you have received this program directly from RStudio pursuant
# to the terms of a commercial license agreement with RStudio, then
# this program is licensed to you under the terms of version 3 of the
# GNU Affero General Public License. This program is distributed WITHOUT
# ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
# MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
# AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
import os
import ConfigParser

# Globals
_config = None

ENV_MONITOR_SECRET = 'RS_MONITOR_SHARED_SECRET'

def get_config():
    global _config
    if _config is None:
        _config = ConfigParser.RawConfigParser()
    return _config


def initialize_config(cfg, configfile, options):
    """Return parsed g from configfile"""
    # parse cfg
    cfg.read(configfile)

    # merge command line arguments to cfg
    if options.log_level is not None:
        cfg.set('logging', 'log-level', options.log_level)
    if options.log_file is not None:
        cfg.set('logging', 'log-file', options.log_file)
    if options.log_stderr is not None: 
        cfg.set('logging', 'log-stderr', str(options.log_stderr))
    if options.log_syslog is not None:
        cfg.set('logging', 'log-syslog', str(options.log_syslog))
    if options.monitor_socket is not None: 
        cfg.set('monitor', 'socket', options.monitor_socket)
    if options.monitor_interval is not None:
        cfg.set('monitor', 'interval', options.monitor_interval)
    if options.monitor_secret is not None:
        cfg.set('monitor', 'secret', options.monitor_secret)

    # read monitor secret from env
    try:
        secret = os.environ[ENV_MONITOR_SECRET]
        del os.environ[ENV_MONITOR_SECRET]
    except KeyError:
        secret = None

    if secret is not None:
        cfg.set('monitor', 'secret', secret)
