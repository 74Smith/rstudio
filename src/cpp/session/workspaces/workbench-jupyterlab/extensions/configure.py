import json
import os

EXT_VERSION = os.getenv('EXT_VERSION', '9.9.9')

if os.getenv('EXT_VERSION') is not None:
   print(f'using version "{EXT_VERSION}"')
else:
  print(f'no version specified, resetting to default "{EXT_VERSION}"')

with open('./package.json', 'r+') as package_file:
    package_json = json.load(package_file)
    package_json['version'] = EXT_VERSION

    package_file.seek(0)
    json.dump(package_json, package_file, indent=2)
    package_file.truncate()

    package_file.close()
