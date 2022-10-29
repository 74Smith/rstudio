#!/usr/bin/env python3

import os
import resource
import sys

print("ruid=%d, suid=%d" % (os.getuid(), os.geteuid()))
print("rgid=%d, sgid=%d" % (os.getgid(), os.getegid()))

print("USER=%s" % os.environ.get("USER"))
print("USERNAME=%s" % os.environ.get("USERNAME"))
print("LOGNAME=%s" % os.environ.get("LOGNAME"))
print("FRUIT=%s" % os.environ.get("FRUIT"))

print("argv=%s" % repr(sys.argv))

stdin = sys.stdin.read()
print("stdin=%s" % repr(stdin))

source = os.listdir("/data/source")
print("source=%s" % repr(source))
target = os.listdir("/data/target")
print("target=%s" % repr(target))

print("memlimit=%s" % repr(resource.getrlimit(resource.RLIMIT_AS)))
