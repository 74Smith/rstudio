# Copyright (C) 2009-12 by RStudio, Inc.
#
# Unless you have received this program directly from RStudio pursuant
# to the terms of a commercial license agreement with RStudio, then
# this program is licensed to you under the terms of version 3 of the
# GNU Affero General Public License. This program is distributed WITHOUT
# ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
# MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
# AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.

from __future__ import print_function
import psutil
import time
from lib.metrics import Metric, MultiMetric

PLUGIN_SCOPE="system"


def _collect_cpu_usage():
    """Collect CPU usage metrics"""
    def _sample_cpu_usage(interval):
        t1 = psutil.cpu_times()
        time.sleep(interval)
        t2 = psutil.cpu_times()
        return (t1, t2)

    def _calculate_cpu_usage(interval=0.1):
        t1, t2 = _sample_cpu_usage(interval)
        all_delta = sum(t2) - sum(t1)
        for field in t1._fields:
            field_delta = getattr(t2, field) - getattr(t1, field)
            try:
                field_perc = (100 * field_delta) / all_delta
            except ZeroDivisionError:
                field_perc = 0.0
            yield (field, round(field_perc, 1))

    # create multimetric
    metric_scope = '.'.join([PLUGIN_SCOPE, 'cpu'])
    metric = MultiMetric(metric_scope, unit='percent')
    # add metric data for cpu usage
    for name, value in _calculate_cpu_usage():
        metric.data.append({'name': name, 'value': value})
    yield metric

def init():
    pass

def collect():
    metrics = []
    metrics.extend(list(_collect_cpu_usage()))
    for metric in metrics:
        yield metric
