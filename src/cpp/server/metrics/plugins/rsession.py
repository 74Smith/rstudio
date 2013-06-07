from lib.metrics import Metric, MultiMetric

def init():
    pass

def collect():
    yield Metric("rsession", "some.metric", 42)

