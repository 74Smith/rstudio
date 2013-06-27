import httplib
import socket

class UnixHTTPConnection(httplib.HTTPConnection):
    """Subclass of httplib.HTTPConnection that uses a unix-domain socket """

    def __init__(self, path):
        httplib.HTTPConnection.__init__(self, 'localhost')
        self.path = path

    def connect(self):
        sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        sock.connect(self.path)
        self.sock = sock

