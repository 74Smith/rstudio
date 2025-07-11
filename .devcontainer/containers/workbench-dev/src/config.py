from configupdater import ConfigUpdater
from configparser import MissingSectionHeaderError

class IniConfig():
  def __init__(self, path):
    self.has_global_section = False
    self.path = path
    self.config = ConfigUpdater()
    try:
      self.config.read(path)
    except MissingSectionHeaderError:
      with open(path, "r") as f:
        self.config.read_string("[*]\n" + f.read())
      self.has_global_section = True


  def merge(self, other):
    for section in other.config.sections():
      if not self.config.has_section(section):
        self.config.add_section(section)
      for key in other.config[section]:
        if not self.config[section].has_option(key):
          self.config[section][key] = other.config[section][key].value
        else:
          self.config[section][key].value = other.config[section][key].value

  def write(self):
    if self.has_global_section:
      with open(self.path, "w") as f:
        f.write(self.config.__str__().split("\n", 1)[1])
    else:
      self.config.update_file()

def merge_ini(src_config: ConfigUpdater, dst_config: ConfigUpdater):
  for section in src_config.sections():
    if not dst_config.has_section(section):
      dst_config.add_section(section)
    for key in src_config[section]:
      if not dst_config[section].has_option(key):
        dst_config[section][key] = src_config[section][key]
