#!/usr/bin/env python3

import argparse
import os
import shutil
import subprocess
import requests
from itertools import combinations
import filecmp

def download_file(url, dest):
  response = requests.get(url, stream=True)
  with open(dest, 'wb') as f:
    for chunk in response.iter_content(chunk_size=8192):
      f.write(chunk)

def main():
  parser = argparse.ArgumentParser(description='Create session omniponents.')
  parser.add_argument('--flower', '-f', type=str, help='Flower name')
  parser.add_argument('--version', '-v', type=str, help='Version')
  parser.add_argument('--arch', '-a', type=str, help='Architecture')
  args = parser.parse_args()
  flower_name = args.flower
  version = args.version
  arch = args.arch

  if not flower_name and not version and not arch:
    parser.print_help()
    exit(1)
  
  version = version.replace('+', '-')
  
  build_dir = f"./session-omniponents-build-{arch}"

  if os.path.exists(build_dir):
    shutil.rmtree(build_dir)
  os.makedirs(build_dir, exist_ok=True)
  os.chdir(build_dir)

  response = requests.get(f"https://dailies.rstudio.com/rstudio/{flower_name}/index.json")
  # get the keys of the platforms at ["products"]["session"]["platforms"]
  platforms = response.json()["session"]["platforms"]

  # filter out the platforms that are not the same as the architecture
  platforms = {k: v for k, v in platforms.items() if v["architecture"] == arch and not "multi" in k}

  print(f"Creating session components omni-package for: {platforms.keys()}")

  for platform, platform_info in platforms.items():
    print(f"Getting link for {platform}")
    replace_version = platform_info["version"].replace('+', '-')
    download_version = version
    link = platform_info["link"].replace(replace_version, download_version)
    print(f"Downloading {link}")
    download_file(link, f"rsp-session-{platform}.tar.gz")

  for platform in platforms.keys():
    os.makedirs(f"./{platform}", exist_ok=True)
    print(f"Extracting {platform}")
    result = subprocess.run(['tar', '-xzf', f"rsp-session-{platform}.tar.gz", '-C', f"./{platform}", '--strip-components', '1'])
    if result.returncode != 0:
        raise RuntimeError(f"Failed to extract rsp-session-{platform}.tar.gz for platform {platform}")

  # use filecmp.dircmp to determine platform specific binaries by comparing the files in each platform
  platform_specific_binaries = []
  for platform1, platform2 in combinations(platforms.keys(), 2):
    # for each folder and subfolder, compare the directory
    for dirpath, dirnames, filenames in os.walk(f"{platform1}/bin"):
      platform2_dirpath = dirpath.replace(platform1, platform2)
      if not os.path.exists(platform2_dirpath):
        print(f"Warning: {platform2_dirpath} does not exist in {platform2}.")
        continue
      cmp = filecmp.dircmp(dirpath, platform2_dirpath, shallow=False)
      for file in cmp.diff_files:
        file_path = os.path.join(dirpath, file).replace(f"{platform1}/", '')
        if file_path not in platform_specific_binaries:
          platform_specific_binaries.append(file_path)

  print(f"Platform specific binaries: {platform_specific_binaries}")

  # Copy over all the files from the first platform except for the platform specific binaries
  print("Copying over multi-platform files")
  shutil.copytree(f"./{platform1}", './build', dirs_exist_ok=True)
  for binary in platform_specific_binaries:
    binary_path = os.path.join('./build', binary)
    if os.path.exists(binary_path):
      os.remove(binary_path)

  # Copy over all the platform specific binaries
  print("Copying over platform specific binaries")
  for platform in platforms.keys():
    platform_name = platform.split('-')[0]
    os.makedirs(f"./build/bin/{platform_name}", exist_ok=True)
    for binary in platform_specific_binaries:
      src = os.path.join(f"./{platform}", binary)
      dest = os.path.join(f"./build/bin/{platform_name}", os.path.basename(binary))
      if os.path.exists(src):
        shutil.copy(src, dest)

  # Zip it up
  print("Zipping up the omni-package")
  shutil.make_archive(f"rsp-session-multi-linux-{version}-{arch}", 'gztar', './build')

  # move to out subfolder
  os.makedirs('./out', exist_ok=True)
  shutil.move(f"rsp-session-multi-linux-{version}-{arch}.tar.gz", './out')
  

if __name__ == "__main__":

  main()
