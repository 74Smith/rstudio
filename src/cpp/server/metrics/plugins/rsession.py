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

from lib.log import get_log
from lib.metrics import make_multi_metric, make_metric
from lib.util import BinaryUnitConverter

log = get_log()

def init():
    """Initialize plugin"""
    pass


def _get_process_username(proc):
    return proc.username


def _collect_rsession_cpu_usage(proc):
    proc_cpu_usage = proc.get_cpu_percent()

    # create multimetric for memory
    metric_scope = "rsession.%s.cpu" % (_get_process_username(proc))
    metric = make_metric(metric_scope, 'usage', proc_cpu_usage,
                         unit='percent')
    return metric


def _collect_rsession_memory_usage(proc):
    proc_memory_usage = proc.get_memory_info()

    # create multimetric for memory
    metric_scope = "rsession.%s.memory" % (_get_process_username(proc))
    metric = make_multi_metric(metric_scope, unit='MB')
    metric.add_data_point('rss',
                          BinaryUnitConverter.convert(proc_memory_usage.rss,
                                                      oldUnit='byte',
                                                      newUnit='megabyte'))
    metric.add_data_point('vms',
                          BinaryUnitConverter.convert(proc_memory_usage.vms,
                                                      oldUnit='byte',
                                                      newUnit='megabyte'))

    return metric


def _collect_resssion_file_handles(proc):
    pass


def _collect_rsession_io_usage(proc):
    pass


def _rsession_process_iter():
    for proc in filter(lambda p: p.name == 'rsession', psutil.process_iter()):
        yield proc


def _collect_rsession_metrics():
    for proc in _rsession_process_iter():
        try:
            yield _collect_rsession_memory_usage(proc)
            yield _collect_rsession_cpu_usage(proc)
        except psutil.NoSuchProcess, e:
            # processes may go away while we are running. log and continue.
            log.warning(e)
            continue

def collect():
    """Collect plugin metrics"""
    metrics = list()
    metrics.extend(list(_collect_rsession_metrics()))
    yield metrics
