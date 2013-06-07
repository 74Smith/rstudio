from lib.metrics import Metric, MultiMetric

def init():
    pass

def collect():
    yield Metric("system", "some.metric", 42)

