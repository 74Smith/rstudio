# Copyright (C) 2009-12 by RStudio, Inc.
#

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
    metric = make_multi_metric(metric_scope, unit='Bytes')
    metric.add_data_point('rss', proc_memory_usage.rss)
    metric.add_data_point('vms', proc_memory_usage.vms)
    return metric


def _collect_resssion_file_handles(proc):
    pass


def _collect_rsession_io_usage(proc):
    pass


def _rsession_process_iter():
    for proc in psutil.process_iter():
        try:
            if proc.name == 'rsession':
                yield proc
        except psutil.NoSuchProcess:
            continue


def _collect_rsession_metrics():
    for proc in _rsession_process_iter():
        try:
            yield _collect_rsession_memory_usage(proc)
            yield _collect_rsession_cpu_usage(proc)
        except psutil.NoSuchProcess, e:
            # processes may go away while we are running. log and continue.
            log.info(e)
            continue

def _collect_rsessions_count():
    """Collect active R sessions"""
    rsessions = sum(1 for _ in _rsession_process_iter())
    return make_metric('rsessions', 'count', rsessions)


def collect():
    """Collect plugin metrics"""
    metrics = list()
    metrics.extend(list(_collect_rsession_metrics()))
    metrics.append(_collect_rsessions_count())
    yield metrics
