# Copyright (C) 2009-12 by RStudio, Inc.
#
# Unless you have received this program directly from RStudio pursuant
# to the terms of a commercial license agreement with RStudio, then
# this program is licensed to you under the terms of version 3 of the
# GNU Affero General Public License. This program is distributed WITHOUT
# ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
# MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
# AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
import json
import socket
import httplib
import time

from lib.log import get_log
from lib.config import get_config

log = get_log()

class Metric(object):
    """A Metric"""

    def __init__(self, scope, name, value, unit, type, interval, ts=None):
        self.scope = scope
        self.name = name
        self.value = value
        self.unit = unit
        self.type = type
        self.interval = interval
        if ts is None:
            ts = time.time()
        self.ts = ts

    def __repr__(self):
        return str(self.__dict__)


class MultiMetric(object):
    """A MultiMetric"""

    def __init__(self, scope, unit, type, interval, ts=None):
        self.scope = scope
        self.data = []
        self.unit = unit
        self.type = type
        self.interval = interval
        if ts is None:
            ts = time.time()
        self.ts = ts

    def add_data_point(self, name, value):
        self.data.append({'name': name, 'value': value})

    def remove_data_point(self, name):
        self.data = [item for item in self.data if item['name'] == name]

    def __repr__(self):
        return str(self.__dict__)


def make_metric(scope, name, value, unit="", type="gauge", interval=None):
    if interval is None:
        interval = get_config().getint('monitor', 'interval')
    metric = Metric(scope, name, value, unit, type, interval)
    return metric


def make_multi_metric(scope, unit="", type="gauge", interval=None):
    if interval is None:
        interval = get_config().getint('monitor', 'interval')
    metric = MultiMetric(scope, unit, type, interval)
    return metric


class MetricServiceError(Exception):
    pass


class MetricService(object):

    class UnixHTTPConnection(httplib.HTTPConnection):
        """Subclass of httplib.HTTPConnection that uses a unix-domain socket """

        def __init__(self, path):
            httplib.HTTPConnection.__init__(self, 'localhost')
            self.path = path

        def connect(self):
            sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            sock.connect(self.path)
            self.sock = sock

    ### Constants
    AUTH_HEADER_NAME = 'X-RS-Monitor-Shared-Secret'
    ENDPOINT_METRICS = '/log_metrics'
    ENDPOINT_MULTI_METRICS = '/log_multi_metrics'

    def __init__(self, socket, secret):
        self._socket = socket
        self._secret = secret
        self._connected = False

    def _connect(self):
        self._http = self.UnixHTTPConnection(self._socket)
        self._connected = True

    def _close(self):
        self._http.close()
        self._connected = False

    def _prepare_headers(self):
        """Return a dict of headers for the request"""
        return { self.AUTH_HEADER_NAME: self._secret }

    def _prepare_payload(self, data):
        """Return a payload for the request"""
        if isinstance(data, list):
            return json.dumps([m.__dict__ for m in data])
        else:
            return json.dumps([data.__dict__])

    def _get_metric_endpoint(self, metric):
        if isinstance(metric, Metric):
            return self.ENDPOINT_METRICS
        elif isinstance(metric, MultiMetric):
            return self.ENDPOINT_MULTI_METRICS
        else:
            raise ValueError("Unknown metric type: %s" % (type(metric)))

    def _raise_for_status(self, response):
        """Raise an error if response status is not 200"""
        if response.status != httplib.OK:
            # close
            self._close()
            raise MetricServiceError("Server Response: {0} {1} : Body {2}".format(
                response.status, response.reason, response.read()))

    def _do_request(self, endpoint, payload, headers, retries=3):
        while retries > 0:
            try:
                if not self._connected:
                    self._connect()

                self._http.request('POST', endpoint, payload, headers)
                response = self._http.getresponse()
                log.debug("server response: %d (%s)",
                          response.status,
                          response.reason)
                self._raise_for_status(response)
                break
            except socket.error, e:
                log.warning(e)

                # close 
                self._close()

                # retry
                retries = retries - 1
                if retries < 1:
                    raise MetricServiceError("Failed to send metric", e)

                time.sleep(1)

    def submit_many(self, metrics):
        """Send a list of metrics"""
        # prepare metric
        headers = self._prepare_headers()

        # sort metrics
        send_metrics = dict()
        send_metrics[self.ENDPOINT_METRICS] = list()
        send_metrics[self.ENDPOINT_MULTI_METRICS] = list()
        for metric in metrics:
            endpoint = self._get_metric_endpoint(metric)
            send_metrics[endpoint].append(metric)

        # send metrics
        for endpoint in send_metrics:
            if len(send_metrics[endpoint]) > 0:
                payload = self._prepare_payload(send_metrics[endpoint])
                log.debug("sending %s %s", endpoint, send_metrics[endpoint])
                # do request
                self._do_request(endpoint, payload, headers)

    def submit(self, metric):
        """Send a metric"""

        # prepare metric
        headers = self._prepare_headers()
        payload = self._prepare_payload(metric)
        endpoint = self._get_metric_endpoint(metric)

        log.debug("sending metric: %s: %s", endpoint, payload)

        # do request
        self._do_request(endpoint, payload, headers)
