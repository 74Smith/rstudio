# Copyright (C) 2009-12 by RStudio, Inc.
#

import psutil;

def rsession_process_iter():
    for proc in psutil.process_iter():
        try:
            if proc.name == 'rsession':
                yield proc
        except psutil.NoSuchProcess:
            continue

