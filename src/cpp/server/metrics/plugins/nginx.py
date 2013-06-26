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
import psutil
import httplib

from lib.metrics import make_multi_metric, make_metric

def _collect_nginx_stats():
    pass


def init(**kwargs):
    pass


def collect():
    metrics = []
    metrics.extend(list(_collect_cpu_usage()))
    metrics.extend(list(_collect_memory_usage()))
    metrics.extend(list(_collect_disk_usage()))
    yield metrics
