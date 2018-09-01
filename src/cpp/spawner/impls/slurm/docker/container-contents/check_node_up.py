from subprocess import Popen
from subprocess import PIPE
from re import search

hostname = Popen("hostname", shell=True, stdout=PIPE).stdout.read().strip()
nodeList = Popen("sinfo -o \"%N\" -h -p test", shell=True, stdout=PIPE).stdout.read().strip().split("\n")

if (nodeList == ""):
    exit(1)

nodeRegex = "^(?:"
for node in nodeList:
    nextRegex = ""
    if ("[" in node):
        nextRegex += node.split("[")[0] + "(?:"
        rangeStrs = search("\[([^\]]*)\]", node).group(1).split(",")
        for rangeStr in rangeStrs:
            if ("-" in rangeStr):
                numbers = rangeStr.split("-")
                for i in range(int(numbers[0]), int(numbers[1])):
                    nextRegex += str(i) + "|"
            else:
                nextRegex += rangeStr + "|"
        nextRegex = nextRegex[:len(nextRegex) - 1] + ")"
    else:
        nextRegex = node
    nodeRegex += nextRegex + "|"

nodeRegex = nodeRegex[:len(nodeRegex) - 1] + ")$"

if (search(nodeRegex, hostname) != None):
    exit(0)
else:
    exit(1)

