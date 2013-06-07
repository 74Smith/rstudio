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

from lib.log import *

class Metric(object):
    """A Metric"""
    def __init__(self, scope, name, value, unit="", type="gauge", ts=None):
        self.scope = scope
        self.name = name
        self.value = value
        self.unit = unit
        self.type = type
        self.ts = None
        self.interval = None

    def __repr__(self):
        return str(self.__dict__)


class MultiMetric(object):
    """A MultiMetric"""

    def __init__(self, scope, data=None, unit="", type="gauge", ts=None):
        if data is None:
            data = []
        self.scope = scope
        self.data = data
        self.unit = unit
        self.type = type
        self.ts = None
        self.interval = None

    def __repr__(self):
        return str(self.__dict__)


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

    def _prepare_payload(self, metric):
        """Return a payload for the request"""
        # metrics may not have an interval, so add it
        return json.dumps([metric.__dict__])

    def _raise_for_status(self, response):
        """Raise an error if response status is not 200"""
        if response.status != httplib.OK:
            raise MetricServiceError("Server Response: {0} {1} : Body {2}".format(
                response.status, response.reason, response.read()))

    def _do_request(self, endpoint, payload, headers, retries=3):
        while retries > 0:
            try:
                if not self._connected:
                    self._connect()

                self._http.request('POST', endpoint, payload, headers)
                self._raise_for_status(self._http.getresponse())
                break
            except socket.error, e:
                LOG.warning(e)

                # close 
                self._close()

                # retry
                retries = retries - 1
                if retries < 1:
                    raise MetricServiceError("Failed to send metric:", e)

                time.sleep(1)


    def submit_many(self, metrics):
        pass

    def submit(self, metric):
        """Send a metric"""

        # prepare metric
        headers = self._prepare_headers()
        payload = self._prepare_payload(metric)

        if isinstance(metric, Metric):
            endpoint = self.ENDPOINT_METRICS
        elif isinstance(metric, MultiMetric):
            endpoint = self.ENDPOINT_MULTI_METRICS
        else:
            raise ValueError("Unknown metric type: %s",
                metric.__class__.__name__)

        LOG.debug("sending metric: %s: %s", endpoint, payload)

        # do request
        self._do_request(endpoint, payload, headers)
