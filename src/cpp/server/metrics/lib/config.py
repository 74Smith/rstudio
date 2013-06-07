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

def initialize_config(configfile, args):
    """Return parsed config from configfile"""
    # parse config
    config = _parse_config(configfile)

    # merge command line arguments to config
    if args['--log-level'] is not None:
        config.set('logging', 'log-level', args['--log-level'])
    if args['--log-file'] is not None:
        config.set('logging', 'log-file', args['--log-file'])
    if args['--log-stderr'] and not config.getboolean('logging', 'log-stderr'):
        config.set('logging', 'log-stderr', str(args['--log-stderr']))
    if args['--log-syslog'] and not config.getboolean('logging', 'log-syslog'):
        config.set('logging', 'log-syslog', str(args['--log-syslog']))
    if args['--monitor-socket'] is not None:
        config.set('monitor', 'socket', args['--monitor-socket'])
    if args['--monitor-interval'] is not None:
        config.set('monitor', 'interval', args['--monitor-interval'])
    if args['--monitor-secret'] is not None:
        config.set('monitor', 'secret', args['--monitor-secret'])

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
