# Copyright (C) 2009-13 by RStudio, Inc.
#
# Unless you have received this program directly from RStudio pursuant
# to the terms of a commercial license agreement with RStudio, then
# this program is licensed to you under the terms of version 3 of the
# GNU Affero General Public License. This program is distributed WITHOUT
# ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
# MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
# AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
from __future__ import print_function
import httplib
import re

from lib.log import get_log
from lib.config import get_config
from lib.http import UnixHTTPConnection
from lib.metrics import make_multi_metric, make_metric

log = get_log()

RE_CONN_ACTIVE = re.compile(r'Active connections: (?P<active>\d+)')
RE_CONN_TOTAL = re.compile('^\s+(?P<accepted>\d+)\s+(?P<handled>\d+)\s+(?P<req>\d+)')
RE_CONN_STATUS = re.compile('Reading: (?P<reading>\d+) ' +
                            'Writing: (?P<writing>\d+) ' +
                            'Waiting: (?P<waiting>\d+)')

def _collect_nginx_stats():
    """Collect nginx stats"""
    config = get_config()
    socket = config.get('nginx', 'socket')
    endpoint = config.get('nginx', 'endpoint')
    try:
        # make request to nginx socket
        http = UnixHTTPConnection(socket)
        http.request('GET', endpoint)
        response = http.getresponse()
        if response.status != httplib.OK:
            log.error("nginx: server reponse was %i %s", response.status,
                                                         response.reason)
            return

        # parse nginx response for metrics
        connections_active = 0
        connections_accepted = 0
        connections_handled = 0
        requests_handled = 0
        connections_reading = 0
        connections_writing = 0
        connections_waiting = 0
        for line in response.read().split('\n'):
            line = line.rstrip('\r\n')
            if RE_CONN_ACTIVE.match(line):
                m = RE_CONN_ACTIVE.match(line)
                connections_active = int(m.group('active'))
            elif RE_CONN_TOTAL.match(line):
                m = RE_CONN_TOTAL.match(line)
                connections_accepted = int(m.group('accepted'))
                connections_handled = int(m.group('handled'))
                requests_handled = int(m.group('req'))
            elif RE_CONN_STATUS.match(line):
                m = RE_CONN_STATUS.match(line)
                connections_reading = int(m.group('reading'))
                connections_writing = int(m.group('writing'))
                connections_waiting = int(m.group('waiting'))

        # create nginx.connections metric
        metric = make_multi_metric('nginx.connections')
        metric.add_data_point('active', connections_active)
        metric.add_data_point('reading', connections_reading)
        metric.add_data_point('writing', connections_writing)
        metric.add_data_point('waiting', connections_waiting)
        yield metric

        # create nginx.counters metric
        metric = make_multi_metric('nginx.connection.counters', type="counter")
        metric.add_data_point('accepted', connections_accepted)
        metric.add_data_point('handled', connections_handled)
        yield metric

        # create nginx.counters metric
        metric = make_multi_metric('nginx.request.counters', type="counter")
        metric.add_data_point('handled', requests_handled)
        yield metric

    except (IOError, httplib.HTTPException):
        log.exception("nginx: Error reading socket unix:%s", socket)
        return

def init(**kwargs):
    pass


def collect():
    for metric in _collect_nginx_stats():
        if metric is not None:
            yield metric
