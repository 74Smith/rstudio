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
import os
import time

from lib.metrics import make_multi_metric, make_metric
from lib.util import BinaryUnitConverter

def _collect_load_average():
    """Collect Load Average"""
    metric = make_multi_metric('system.load')
    loadavg = os.getloadavg()
    metric.add_data_point('1min', loadavg[0])
    metric.add_data_point('5min', loadavg[1])
    metric.add_data_point('15min', loadavg[2])
    yield metric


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

    # create multimetric for cpu usage
    metric = make_multi_metric('system.cpu', unit='percent')
    for name, value in _calculate_cpu_usage():
        metric.add_data_point(name, value)
    yield metric


def _collect_memory_usage():
    """Collect memory usage metrics"""

    # get memory usage
    memory_usage = psutil.virtual_memory()
    memory_used = memory_usage.total - memory_usage.available

    # create multimetric for memory
    metric = make_multi_metric('system.memory', unit='Bytes')
    metric.add_data_point('total', memory_usage.total)
    metric.add_data_point('available', memory_usage.available)
    metric.add_data_point('used', memory_used)
    yield metric

    # get swap usage
    swap_usage = psutil.swap_memory()

    # create multimetric for swap
    metric = make_multi_metric('system.swap', unit='Bytes')
    metric.add_data_point('total', swap_usage.total)
    metric.add_data_point('available', swap_usage.free)
    metric.add_data_point('used', swap_usage.used)
    yield metric


def _collect_disk_usage():
    """Collect disk usage metrics"""

    def metric_name_for_disk(m):
        name = m.replace('/', '.')
        if name == '.':
            name = '.ROOT'
        return name.lstrip('.')

    for part in psutil.disk_partitions(False):
        disk = part.mountpoint

        # get disk usage
        usage = psutil.disk_usage(disk)

        # create multimetric for disk usage
        metric = make_multi_metric("system.disk.%s" % metric_name_for_disk(disk),
                                   unit = 'Bytes')
        metric.add_data_point('total', usage.total)
        metric.add_data_point('used', usage.used)
        metric.add_data_point('free', usage.free)
        metric.add_data_point('percent', usage.percent)
        yield metric


def init(**kwargs):
    pass


def collect():
    metrics = []
    for metric in _collect_load_average():
        if metric is not None:
            metrics.append(metric)
    for metric in _collect_cpu_usage():
        if metric is not None:
            metrics.append(metric)
    for metric in _collect_memory_usage():
        if metric is not None:
            metrics.append(metric)
    for metric in _collect_disk_usage():
        if metric is not None:
            metrics.append(metric)
    yield metrics
