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

from lib.metrics import Metric, MultiMetric

PLUGIN_SCOPE="system"

def _collect_cpu_times():
    metric_scope = '.'.join([PLUGIN_SCOPE, 'cpu'])
    metric = MultiMetric(metric_scope, unit='percent')

    cpu_times = psutil.cpu_times_percent()._asdict()
    for name, value in cpu_times.iteritems():
        metric.data.append({'name': name, 'value': value})

    yield metric

def init():
    pass

def collect():
    metrics = []
    metrics.extend(list(_collect_cpu_times()))
    for metric in metrics:
        yield metric
