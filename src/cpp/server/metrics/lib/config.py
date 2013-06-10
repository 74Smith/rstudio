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

ENV_MONITOR_SECRET = 'RS_MONITOR_SHARED_SECRET'

def initialize_config(configfile, options):
    """Return parsed config from configfile"""
    # parse config
    config = _parse_config(configfile)

    print(options)
    # merge command line arguments to config
    if options.log_level is not None:
        config.set('logging', 'log-level', options.log_level)
    if options.log_file is not None:
        config.set('logging', 'log-file', options.log_file)
    if options.log_stderr is not None: 
        config.set('logging', 'log-stderr', str(options.log_stderr))
    if options.log_syslog is not None:
        config.set('logging', 'log-syslog', str(options.log_syslog))
    if options.monitor_socket is not None: 
        config.set('monitor', 'socket', options.monitor_socket)
    if options.monitor_interval is not None:
        config.set('monitor', 'interval', options.monitor_interval)
    if options.monitor_secret is not None:
        config.set('monitor', 'secret', options.monitor_secret)

    # read monitor secret from env
    try:
        secret = os.environ[ENV_MONITOR_SECRET]
        del os.environ[ENV_MONITOR_SECRET]
    except KeyError:
        secret = None

    if secret is not None:
        config.set('monitor', 'secret', secret)

    return config

def _parse_config(filename):

    if not os.path.exists(filename):
        raise OSError("No such file or directory: {0}".format(filename))

    config = ConfigParser.RawConfigParser()
    config.read(filename)
    return config
