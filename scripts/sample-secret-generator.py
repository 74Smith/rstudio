#!/usr/bin/env python3

from argparse import ArgumentParser, RawDescriptionHelpFormatter
import random

class RSG:
   __CHAR_SETS__ = [
      "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ",
      "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789",
      "0123456789",
      "0123456789ABCDEF",
      "0123456789abcdef",
      "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-",
      "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-",
      "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!@#$%^&*()_+=-",
   ]
   
   @staticmethod
   def Generate(numChars, charSet):
      return "".join(random.choice(RSG.__CHAR_SETS__[charSet]) for i in range(numChars))
   
   @staticmethod
   def GenerateGuid(lowerCase = False):
      charSet = 4 if lowerCase else 3
      return "%s-%s-%s-%s-%s" % (RSG.Generate(8, charSet), RSG.Generate(4, charSet), RSG.Generate(4, charSet), RSG.Generate(4, charSet), RSG.Generate(12, charSet))

   @staticmethod
   def GenerateSessionId():
      return (RSG.Generate(13, 4), RSG.Generate(8, 4))

   @staticmethod
   def GenerateKubernetesAPIKey():
      return "%s.%s.%s" % (RSG.Generate(32, 1), RSG.Generate(486, 1), RSG.Generate(342, 6))
   
   @staticmethod
   def GenereatePemContent():
      length = random.randint(1000, 2000)
      padding = random.randint(1, 3)
      return "%s%s" % (RSG.Generate(length, 1), "=" * padding)

   @staticmethod
   def CharacterSetCount():
      return len(RSG.__CHAR_SETS__)

def __main__():
   charSetCount = RSG.CharacterSetCount()

   # Get the arguments: number of characters, character set
   advancedHelp = """Character sets:
  1: Alphabetic characters [a-zA-Z]
  2: Alphanumeric characters [a-zA-Z0-9]
  3: Decimal characters [0-9]
  4: Hexadecimal characters [0-9A-F]
  5: Lowercase hexadecimal characters [0-9a-f]
  6: Alphanumeric characters with hyphen [a-zA-Z0-9\-]
  7: Alphanumeric characters with hyphen and underscore [a-zA-Z0-9\-_]
  8: Alphanumeric characters with special characters [a-zA-Z0-9!@#$%^&*()_+=-]"""

   parser = ArgumentParser(description="Generate a random string", epilog=advancedHelp, formatter_class=RawDescriptionHelpFormatter)
   parser.add_argument("num_chars", type=int, help="Number of characters in the string. Must be greater than 0.")
   parser.add_argument("-v", "--verbose", action='store_true', help="Increase output verbosity.")
   parser.add_argument(
      "-c",
      "--char_set",
      type=int,
      default=1,
      choices=range(1, charSetCount + 1),
      help="Character set to use. Must be between 1 and %d." % (charSetCount))
   parser.add_argument("-g", "--guid", action='store_true', help="Generate an uppercase GUID. Other options are ignored when this is present.")
   parser.add_argument('-gl', "--guidlower", action='store_true', help="Generate a lowercase GUID. Other options are ignored when this is present.")
   parser.add_argument('-s', "--sessionid", action='store_true', help="Generate a session ID. Other options are ignored when this is present.")
   parser.add_argument('-k', "--kubernetesapikey", action='store_true', help="Generate a Kubernetes API key. Other options are ignored when this is present.")
   parser.add_argument('-p', "--pemcontent", action='store_true', help="Generate a PEM content. Other options are ignored when this is present.")

   args = parser.parse_args()
   numChars = args.num_chars

   verbose = False
   if (args.verbose):
      verbose = True

   if args.guid:
      print(RSG.GenerateGuid())
      return
   
   if (args.guidlower):
      print(RSG.GenerateGuid(True))
      return

   if (args.sessionid):
      (userId, projId) = RSG.GenerateSessionId()
      print("%s %s %s%s" % (userId, projId, userId, projId))
      return

   if (args.kubernetesapikey):
      print(RSG.GenerateKubernetesAPIKey())
      return
   
   if (args.pemcontent):
      print(RSG.GenereatePemContent())
      return

   if (numChars < 1):
      print("Number of characters must be greater than 0.")
      print(parser.print_help())
      return
   
   charSet = 1
   if args.char_set:
      charSet = args.char_set

   if (charSet < 1 or charSet > 8):
      print("Character set must be between 1 and %d." % (charSetCount))
      print(parser.print_help())
      return


   if verbose:
      print("Generating a random string with the following parameters: " + str(numChars) + " characters, character set " + str(charSet))
      
   print(RSG.Generate(numChars, charSet - 1))

if __name__ == "__main__":
   __main__()
