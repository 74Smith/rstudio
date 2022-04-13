'''
    process.ts
 
    Copyright (C) 2022 by RStudio, PBC

'''

import os
from typing import List, Dict
import re
import subprocess
import threading

from constants import PROC_DIR, COMMANDS_TO_SKIP, ARGS_TO_SKIP

exit_watchers = Dict[int, subprocess.Popen]

class Process:
    def __init__(self, pid, name, args, inodes, wd):
        self.pid = pid
        self.name = name
        self.args = args
        self.inodes = inodes
        self.wd = wd

def cleanup_watchers():
    for value in exit_watchers.values:
        value.kill(9)

def popen_and_call(on_exit, popen_args):
    def run_in_thread(on_exit, popen_args):
        proc = subprocess.Popen(*popen_args)
        proc.wait()
        on_exit()
        return
    thread = threading.Thread(target = run_in_thread, args=(on_exit, popen_args))
    thread.start()
    # returns immediately after the thread starts
    return thread
    
def watch_for_exit(pid, on_exit):
  if pid not in exit_watchers:
      def exit_callback():
          on_exit()
          exit_watchers.pop(pid)
      exit_watcher = popen_and_call(exit_callback, ['/bin/bash', '-c', f'while ps hp {pid}; (( "$?" == "0" )); do sleep 3; done'])
      exit_watchers[pid] = exit_watcher

def kill_process(pid):
    subprocess.Popen(['/bin/bash', '-c', f'kill {pid}'])

async def get_processes() -> List[Process]:
  observed_inodes: Dict[int, List[int]]
  for path, dirs, files in os.walk(PROC_DIR):
      for dir in dirs:
          proc = await get_process(dir)
          if proc is not None:
              for inode in proc.inodes:
                  if inode in observed_inodes:
                      observed_inodes[inode].append(proc.pid)
                  else:
                      observed_inodes[inode] = proc.pid

def get_inodes(proc_path: str) -> List[int]:
    inodes = List[int]
    path = f"{proc_path}fd/"
    
    for entry in os.scandir(path):
        if entry.is_symlink():
            link = os.readlink(entry.path)
            reg_match = re.compile('socket:\\[([^\\]]*)\\]').match(link)
            if len(reg_match) == 2:
                inode = reg_match[1]
                # Don't allow duplicates
                if inode not in inodes:
                    inodes.append(inode)
    return inodes
            

async def get_parent_pid(pid: int) -> int:
    ppid_field: int = 3
    stat_path: str = f"{PROC_DIR}{pid}/stat"

    with open(stat_path) as f:
        data = f.read()
    
    stat_fields: List[str] = data.split()
    if len(stat_fields) <= ppid_field:
        print(f'Unable to get parent ID of process because {stat_path} could not be parsed - too few fields.')
        return

    if not stat_fields[ppid_field]:
        print(f'Unable to get parent ID of process because {stat_path} could not be parsed - ppid was not a number.')
        return

    return stat_fields[ppid_field]

async def get_parent_pid_tree(pid: int, ppids: List[int] = []) -> List[int]:
    ppid = await get_parent_pid(pid)
    if ppid != 0:
        ppids.append(ppid)
        return get_parent_pid_tree(ppid, ppids)
    else:
        return ppids

async def get_process(pid: int) -> Process: 
    proc_path = PROC_DIR + pid + '/'
    stat_info = os.stat(proc_path)

    if stat_info.st_uid == os.geteuid():
        # Get the command and args from the command line file
        with open(f'{proc_path}cmdline') as f:
            args = filter(lambda value: value != '', f.read().split('\0'))
        cmd = args.pop(0)
        with open(f'{proc_path}cwd') as f:
            wd = f.read()

        if not should_skip_process(cmd, args):
            # Get the inode values and return the Process.
            # We're only looking for processes that have at least one open socket.
            inodes = get_inodes(proc_path)
            if inodes and len(inodes) > 0:
                result = Process(pid, cmd, args, inodes, wd)
                return result

async def filter_inodes(processes: Dict[int, Process], observed_inodes: Dict[int, List[int]]):
    for inode, pids in observed_inodes:
      # Only worry about duplicates.
      if len(pids) > 1:
          for pid in pids:
              ppids = await get_parent_pid_tree(pid)
              if len(list(filter(lambda v: v in ppids, pids))) > 0:
                  proc = processes.get(pid)
                  proc.inodes.splice(proc.inodes.indexOf(inode), 1)
    return processes

def should_skip_process(name: str, args: List[str]) -> bool:
    def format_match(values: List[str]) -> re.match:
        return re.commpile('(' + values.join('|') + ')')
    
    if name in COMMANDS_TO_SKIP:
        return True
    
    for value in args:
        if value.match(format_match(ARGS_TO_SKIP)):
            return True

    return False
