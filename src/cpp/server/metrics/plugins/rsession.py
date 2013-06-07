from lib.metrics import Metric, MultiMetric

def init():
    pass

def collect():
    yield Metric("rsession.foo", "bar", 42)

