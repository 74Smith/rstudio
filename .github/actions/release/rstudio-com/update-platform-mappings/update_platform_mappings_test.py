#!/usr/bin/env python3
"""Tests for update_platform_mappings.py."""
import tempfile
import shutil
from pathlib import Path
import json
import pytest
from update_platform_mappings import (
    extract_existing_platforms,
    REPO_PATH,
    DOWNLOADS_HELPER_PATH
)


def test_extract_existing_platforms():
    """Test extracting platforms from Ruby content."""
    ruby_content = '''
    def platforms
      [
        Platform.new(0, 'jammy', 'Ubuntu 22'),
        Platform.new(1, 'noble', 'Ubuntu 24'),
        Platform.new(2, 'rhel9', 'Red Hat 9'),
      ]
    end
    '''

    platforms, display_names, max_index = extract_existing_platforms(ruby_content)

    assert len(platforms) == 3
    assert platforms['jammy'] == 0
    assert platforms['noble'] == 1
    assert platforms['rhel9'] == 2
    assert max_index == 2

    assert display_names['jammy'] == 'Ubuntu 22'
    assert display_names['noble'] == 'Ubuntu 24'


@pytest.fixture
def temp_repo():
    """Create a temporary repository structure."""
    temp_dir = tempfile.mkdtemp()
    repo_dir = Path(temp_dir) / REPO_PATH
    lib_dir = repo_dir / 'lib'
    lib_dir.mkdir(parents=True)

    # Create sample downloads_helper.rb
    sample_content = '''
module DownloadsHelper
  class Platform
    attr_accessor :id, :name, :display_name

    def initialize(id, name, display_name)
      @id = id
      @name = name
      @display_name = display_name
    end
  end

  def platforms
    [
      Platform.new(0, 'jammy', 'Ubuntu 22'),
      Platform.new(1, 'rhel9', 'Red Hat 9'),
    ]
  end

  def server_platforms
    [
      Platform.new(2, 'jammy', 'Ubuntu 22'),
      Platform.new(3, 'rhel9', 'Red Hat 9'),
    ]
  end
end
'''

    with open(lib_dir / 'downloads_helper.rb', 'w') as f:
        f.write(sample_content)

    # Change to temp directory
    original_dir = Path.cwd()
    import os
    os.chdir(temp_dir)

    yield temp_dir

    # Cleanup
    os.chdir(original_dir)
    shutil.rmtree(temp_dir)


def test_extract_from_file(temp_repo):
    """Test extracting platforms from actual file."""
    path = Path(REPO_PATH) / DOWNLOADS_HELPER_PATH

    with open(path, 'r') as f:
        content = f.read()

    platforms, display_names, max_index = extract_existing_platforms(content)

    assert len(platforms) >= 2
    assert 'jammy' in platforms
    assert 'rhel9' in platforms
