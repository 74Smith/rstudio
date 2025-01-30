#!/usr/bin/env python
import os.path
import re
import sys

if len(sys.argv) != 2:
    print("Usage: %s <policyroot>")
    sys.exit(1)

policyroot = sys.argv[1]
if not os.path.isdir(policyroot):
    print("policyroot must be an existing directory")
    sys.exit(1)

in_file = os.path.realpath(os.path.join(__file__, '..', 'workbench.te.in'))
te_file = in_file.replace('.te.in', '.te')
if not os.path.exists(in_file):
    print("unable to find workbench.te.in")

define_re = re.compile(r"has_interface\s*\(\s*`([^']*)',\s*`([^']*)'\s*\)")
interface_re = re.compile(r"interface\s*\(\s*`([^']*)'")

known_interfaces = set()

def collect_interfaces(path):
    global known_interfaces
    for line in open(path, 'r'):
        match = interface_re.search(line)
        if match:
            known_interfaces.add(match.group(1))

def scan_interfaces(path):
    for entry in os.scandir(path):
        if entry.name[0] != '.' and entry.is_dir():
            scan_interfaces(os.path.join(path, entry.name))
        elif entry.name.endswith('.if'):
            collect_interfaces(os.path.join(path, entry.name))

scan_interfaces(os.path.join(policyroot, 'policy', 'modules'))

version_tuple = (
    os.getenv("RSTUDIO_VERSION_MAJOR") or '0',
    os.getenv("RSTUDIO_VERSION_MINOR") or '0',
    os.getenv("RSTUDIO_VERSION_PATCH") or '999',
)

with open(te_file, 'w') as te:
    for line in open(in_file, 'r'):
        if line.startswith('policy_module('):
            te.write("policy_module(workbench, %s.%s.%s)\n" % version_tuple)
            continue
        match = define_re.search(line)
        if not match:
            te.write(line)
            continue
        [define_name, interface_name] = match.groups()
        if interface_name in known_interfaces:
            te.write(line.replace(match.group(0), r"define(`%s')" % define_name))
        else:
            te.write(line.replace(match.group(0), r"# define(`%s')" % define_name))
