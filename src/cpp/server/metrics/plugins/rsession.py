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

if __name__ == "__main__":
    import os
    import sys
    sys.path.append(os.path.join(os.path.dirname(os.path.realpath(__file__)), os.pardir))

from lib.metrics import make_multi_metric, make_metric
from lib.util import BinaryUnitConverter

def init():
    pass


def _collect_rsession_cpu_usage(proc):
    pass


def _collect_rsession_memory_usage(proc):
    print(proc.get_memory_info())


def _collect_resssion_file_handles(proc):
    pass


def _collect_rsession_io_usage(proc):
    pass


def _rsession_process_iter():
    for proc in filter(lambda p: p.name == 'rsession', psutil.process_iter()):
        yield proc


def _collect_rsession_metrics():
    for proc in _rsession_process_iter():
        yield _collect_rsession_memory_usage() 


def collect():
    metrics = list()
    metrics.extend(list(_collect_rsession_metrics()))
    yield metrics


if __name__ == "__main__":
    for result in collect():
        print(result)

