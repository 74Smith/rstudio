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

from lib.metrics import make_multi_metric, make_metric
from lib.util import BinaryUnitConverter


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
    metric = make_multi_metric('system.memory', unit='MB')
    metric.add_data_point('total',
                          BinaryUnitConverter.convert(memory_usage.total,
                                                      oldUnit='byte',
                                                      newUnit='megabyte'))
    metric.add_data_point('available',
                          BinaryUnitConverter.convert(memory_usage.available,
                                                      oldUnit='byte',
                                                      newUnit='megabyte'))
    metric.add_data_point('used',
                          BinaryUnitConverter.convert(memory_used,
                                                      oldUnit='byte',
                                                      newUnit='megabyte'))
    yield metric

    # get swap usage
    swap_usage = psutil.swap_memory()

    # create multimetric for swap
    metric = make_multi_metric('system.swap', unit='MB')
    metric.add_data_point('total',
                          BinaryUnitConverter.convert(swap_usage.total,
                                                      oldUnit='byte',
                                                      newUnit='megabyte'))
    metric.add_data_point('available',
                          BinaryUnitConverter.convert(swap_usage.free,
                                                      oldUnit='byte',
                                                      newUnit='megabyte'))
    metric.add_data_point('used',
                          BinaryUnitConverter.convert(swap_usage.used,
                                                      oldUnit='byte',
                                                      newUnit='megabyte'))
    yield metric


def _collect_disk_usage():
    """Collect disk usage metrics"""
    yield make_metric('system.disk', 'foo', 42, unit='GB')


def init(**kwargs):
    pass


def collect():
    metrics = []
    metrics.extend(list(_collect_cpu_usage()))
    metrics.extend(list(_collect_memory_usage()))
    metrics.extend(list(_collect_disk_usage()))
    yield metrics
