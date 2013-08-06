# Copyright (C) 2009-12 by RStudio, Inc.
#


import sys
import logging
try:
    import json
except ImportError:
    import simplejson as json
from logging import FileHandler, StreamHandler
from logging.handlers import SysLogHandler

from lib.http import UnixHTTPConnection


# global logger
_log = logging.getLogger('rserver-metrics')


class RStudioHandler(logging.Handler):
    """Custom logging.Handler to log to RStudio Monitor"""

    AUTH_HEADER_NAME = 'X-RS-Monitor-Shared-Secret'
    ENDPOINT = '/log_message'

    def __init__(self, socket, secret):
        logging.Handler.__init__(self)
        self._socket = socket
        self._secret = secret

    def _transform_record(self, record):
        return {'program-identity': record.name,
                'log-level': self._transform_level(record.levelno),
                'message': record.getMessage()}

    def _transform_level(self, level):
        if level == logging.ERROR or level == logging.CRITICAL:
            return 0
        elif level == logging.WARN:
            return 1
        elif level == logging.INFO:
            return 2
        elif level == logging.DEBUG:
            return 3
        else:
            # unknown level = warning
            return 1

    def _prepare_headers(self):
        """Return a dict of headers for the request"""
        return {self.AUTH_HEADER_NAME: self._secret}

    def _prepare_payload(self, record):
        """Return payload"""
        return json.dumps(self._transform_record(record))

    def emit(self, record):
        """Emit log record to rstudio via HTTP"""
        try:
            # prepare request
            payload = self._prepare_payload(record)
            headers = self._prepare_headers()

            # make request
            http = UnixHTTPConnection(self._socket)
            http.request('POST', self.ENDPOINT, payload, headers)
            http.getresponse()
        except (KeyboardInterrupt, SystemExit):
            raise
        except:
            self.handleError(record)


def get_log():
    global _log
    return _log


def initialize_log(log, options):
    # clear existing log handlers
    log.handlers = []

    # configure log formatting
    formatter = logging.Formatter(options['log-format'])

    # configure logging level
    try:
        log_level = getattr(logging, options['log-level'].upper())
    except AttributeError:
        log_level = logging.INFO
        log.warn("Unknown logging level: %s" % (options['log-level']))

    log.setLevel(log_level)

    # add filehandler for log file
    if options['log-file']:
        _configure_file(log, options)

    # add sysloghandler
    if options['log-syslog'] == 'True':
        _configure_syslog(log, options)

    # add streamhandler for stderr
    if options['log-stderr'] == 'True':
        _configure_stream(log, options)

    # add rstudiohandler
    if options['log-rstudio'] == 'True':
        _configure_rstudio(log, options)

    for handler in log.handlers:
        handler.setFormatter(formatter)
        handler.setLevel(log_level)


def _configure_stream(log, options):
    streamhandler = StreamHandler(sys.stderr)
    log.addHandler(streamhandler)


def _configure_file(log, options):
    filehandler = FileHandler(options['log-file'])
    log.addHandler(filehandler)


def _configure_rstudio(log, options):
    rstudiohandler = RStudioHandler(options['log-rstudio-socket'],
                                    options['log-rstudio-secret'])
    log.addHandler(rstudiohandler)


def _configure_syslog(log, options):
    sysloghandler = SysLogHandler(facility=SysLogHandler.LOG_USER)
    log.addHandler(sysloghandler)
