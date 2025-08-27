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

def is_executable_binary(filepath):
  """Check if a file is a unix executable binary."""
  try:
    # Must be executable
    if not os.access(filepath, os.X_OK):
      return False
    
    # Check if it's a binary file by reading first chunk
    with open(filepath, 'rb') as f:
      chunk = f.read(512)
      # ELF magic number indicates Linux executable
      if chunk.startswith(b'\x7fELF'):
        return True
      # Null bytes indicate binary content
      return b'\x00' in chunk
  except (IOError, OSError):
    return False

def main():
  parser = argparse.ArgumentParser(description='Create session omniponents.')
  parser.add_argument('--flower', '-f', type=str, help='Flower name')
  parser.add_argument('--version', '-v', type=str, help='Version')
  parser.add_argument('--arch', '-a', type=str, help='Architecture')
  parser.add_argument('--clean', '-c', action='store_true', help='Clean build directory before building')
  args = parser.parse_args()
  flower_name = args.flower
  version = args.version
  arch = args.arch

  if not flower_name or not arch:
    parser.print_help()
    exit(1)
  
  if version:
    version = version.replace('+', '-')
  
  # get current os arch
  curr_arch = os.uname().machine
  if (curr_arch == "aarch64" and arch != "aarch64" and arch != "arm64") or (
      curr_arch == "x86_64" and arch != "x86_64" and arch != "amd64"
  ):
      print(
          f"Error: Specified architecture {arch} does not match current system architecture {curr_arch}."
      )
      exit(1)
  
  build_dir = f"./session-omniponents-build-{arch}"

  if args.clean and os.path.exists(build_dir):
    print(f"Cleaning build directory: {build_dir}")
    shutil.rmtree(build_dir)
  os.makedirs(build_dir, exist_ok=True)
  os.chdir(build_dir)

  response = requests.get(f"https://dailies.rstudio.com/rstudio/{flower_name}/index.json")
  # get the keys of the platforms at ["products"]["session"]["platforms"]
  platforms = response.json()["session"]["platforms"]

  # filter out the platforms that are not the same as the architecture
  platforms = {k: v for k, v in platforms.items() if v["architecture"] == arch and not "multi" in k}

  print(f"Creating session components omni-package for: {platforms.keys()}")

  if not version:
    version = platforms[list(platforms.keys())[0]]["version"].replace('+', '-')

  for platform, platform_info in platforms.items():
    print(f"Getting link for {platform}")
    replace_version = platform_info["version"].replace('+', '-')
    download_version = version
    link = platform_info["link"].replace(replace_version, download_version)
    print(f"Downloading {link}")
    expected_file = f"rsp-session-{platform}.tar.gz"
    expected_folder = f"{platform}"
    if not os.path.exists(f"./{expected_file}"):
      print(f"File {expected_file} does not exist, downloading...")
      download_file(link, expected_file)
      if os.path.exists(f"./{expected_folder}"):
        print(f"Removing old folder {expected_folder}")
        shutil.rmtree(f"./{expected_folder}")
    else:
      print(f"{expected_file} already exists, skipping download.")
    if not os.path.exists(f"./{expected_folder}"):
      os.makedirs(f"./{platform}", exist_ok=True)
      print(f"Extracting {platform}")
      result = subprocess.run(['tar', '-xzf', expected_file, '-C', f"./{expected_folder}", '--strip-components', '1'])
      if result.returncode != 0:
          raise RuntimeError(f"Failed to extract rsp-session-{platform}.tar.gz for platform {platform}")
    else:
      print(f"{expected_folder} already exists, skipping extraction.")

  # We know quarto, vscode-server, and positron-server should be the same across platforms
  ignore_dirs = [ 'quarto', 'pwb-code-server', 'positron-server' ]
  platform_specific_binaries = []
  # use filecmp.dircmp to determine platform specific binaries by comparing the files in each platform
  for platform1, platform2 in combinations(platforms.keys(), 2):
    # for each folder and subfolder, compare the directory
    for dirpath, dirnames, filenames in os.walk(f"{platform1}/bin"):
      # Filter out ignored directories
      dirnames[:] = [d for d in dirnames if d not in ignore_dirs]
      
      platform2_dirpath = dirpath.replace(platform1, platform2)
      if not os.path.exists(platform2_dirpath):
        print(f"Warning: {platform2_dirpath} does not exist in {platform2}.")
        continue

      cmp = filecmp.dircmp(dirpath, platform2_dirpath, shallow=False)
      for file in cmp.diff_files:
        file_path1 = os.path.join(dirpath, file)
        file_path2 = os.path.join(platform2_dirpath, file)
        
        # Only consider executable binaries
        if is_executable_binary(file_path1) or is_executable_binary(file_path2):
          relative_file_path = os.path.join(dirpath, file).replace(f"{platform1}/", '')
          if relative_file_path not in platform_specific_binaries:
            platform_specific_binaries.append(relative_file_path)

  # We use jammy as the base platform for all the multi-platform files
  # because it's the base image we use for our docker images
  jammy_platform = None
  for platform in platforms.keys():
    if 'jammy' in platform:
      jammy_platform = platform
      break
  
  if not jammy_platform:
    print("Error: No jammy platform found. Cannot create omni-package without jammy base.")
    exit(1)
  
  print(f"Using {jammy_platform} as base platform for multi-platform files")
  print(f"Initial platform specific binaries: {platform_specific_binaries}")
  # For each of the platform specific binaries, check ldd. If it is either `not a dynamic executable` or `statically linked`, then we can exclude it
  filtered_binaries = []
  for binary in platform_specific_binaries:
    binary_path = os.path.join(f"./{jammy_platform}", binary)
    if os.path.exists(binary_path):
      try:
        ldd_output = subprocess.check_output(['ldd', binary_path], stderr=subprocess.STDOUT, text=True)
        if 'not a dynamic executable' in ldd_output or 'statically linked' in ldd_output:
          print(f"Excluding {binary} from platform specific binaries (statically linked or not dynamic)")
        else:
          print(f"Including {binary} as platform specific (dynamically linked) with ldd output: {ldd_output.strip()}")
          filtered_binaries.append(binary)
      except subprocess.CalledProcessError as e:
        print(f"Warning: ldd failed for {binary_path} with error: {e.output}. Including it as platform specific.")
    else:
      print(f"Warning: {binary_path} does not exist. Including it as platform specific.")
  platform_specific_binaries = filtered_binaries

  print(f"Platform specific binaries: {platform_specific_binaries}")

  # Build session-init
  print("Building session-init")
  session_init_path = f"../../session-init/src"
  if not os.path.exists(session_init_path):
    print(f"Session init source path {session_init_path} does not exist.")
    exit(1)

  os.makedirs('./build/bin', exist_ok=True)

  # Run go build for session-init
  wd = os.getcwd()
  os.chdir(session_init_path)
  env = os.environ.copy()
  env['GOOS'] = 'linux'
  goarch = arch
  if goarch == 'x86_64':
    goarch = 'amd64'
  env['GOARCH'] = goarch
  env["CGO_ENABLED"] = "0"
  print(f"Using GOPATH: {os.environ.get('GOPATH', 'not set')}")
  print(f"Using GOOS: {env['GOOS']}")
  print(f"Using GOARCH: {env['GOARCH']}")
  print(f"Current working directory: {os.getcwd()}")
  try:
    print("Running go build for session-init...")
    process = subprocess.run(
        ["go", "build", "-ldflags", "-s -w", "-o", f"{wd}/build/bin/"],
        env=env,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        check=True
    )
    print("Build output:")
    print(process.stdout)
  except subprocess.CalledProcessError as e:
    print(f"Failed to build session-init. Build exited with code {e.returncode}.")
    print("Error output:")
    print(e.stderr)
    exit(1)
  os.chdir(wd)

  # Copy over all the files from the jammy platform except for the platform specific binaries
  print("Copying over multi-platform files")
  shutil.copytree(f"./{jammy_platform}", './build', dirs_exist_ok=True)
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
  if os.path.exists('./out'):
    shutil.rmtree('./out')
  os.makedirs('./out', exist_ok=True)
  shutil.move(f"rsp-session-multi-linux-{version}-{arch}.tar.gz", './out')
  

if __name__ == "__main__":

  main()
