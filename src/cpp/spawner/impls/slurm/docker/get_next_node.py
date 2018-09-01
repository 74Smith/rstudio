from subprocess import Popen
from subprocess import PIPE
from re import search
nodeList = Popen("sinfo -o \"%N\" -h -p test", shell=True, stdout=PIPE).stdout.read().strip().split("\n")

if (nodeList == ""):
    print "0:"
else:
    nodeNumbers = []
    for node in nodeList:
        if ("[" in node):
            rangeStrs = search("\[([^\]]*)\]", node).group(1).split(",")
            for rangeStr in rangeStrs:
                if ("-" in rangeStr):
                    numbers = rangeStr.split("-")
                    nodeNumbers.append(range(int(numbers[0]), int(numbers[1])))
                else:
                    nodeNumbers.append(int(rangeStr))
        else:
            nodeNumbers.append(int(rangeStr))

    lastNum = max(nodeNumbers)
    skipped = []
    for (i in range(1, lastNum)):
        if (i not in nodeNumbers):
            skipped.append(i)

    print str(lastNum) + ":" + ",".join(map(str, skipped))
