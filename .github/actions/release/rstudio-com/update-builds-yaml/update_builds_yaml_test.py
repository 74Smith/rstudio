#!/usr/bin/env python3
"""Tests for update_builds_yaml.py."""
import tempfile
import shutil
from pathlib import Path
from ruamel.yaml import YAML
import pytest
from update_builds_yaml import update_builds_yaml, REPO_PATH, FILE_PATH

yaml = YAML()

@pytest.fixture
def temp_repo():
    """Create a temporary repository structure."""
    temp_dir = tempfile.mkdtemp()
    repo_dir = Path(temp_dir) / REPO_PATH
    data_dir = repo_dir / 'data'
    data_dir.mkdir(parents=True)

    # Create sample builds.yaml
    sample_data = {
        'rstudio': {
            'open_source': {
                'stable': {
                    'desktop': {'ver': '2024.04.0+735'},
                    'server': {'ver': '2024.04.0+735'}
                },
                'preview': {'ver': '2024.04.0+735'}
            },
            'pro': {
                'stable': {
                    'desktop': {'ver': '2024.04.0+735.pro1'},
                    'server': {'ver': '2024.04.0+735.pro1'},
                    'session': {'ver': '2024.04.0+735.pro1'}
                }
            }
        }
    }

    with open(data_dir / 'builds.yaml', 'w') as f:
        yaml.dump(sample_data, f)

    # Change to temp directory so relative paths work
    original_dir = Path.cwd()
    import os
    os.chdir(temp_dir)

    yield temp_dir

    # Cleanup
    os.chdir(original_dir)
    shutil.rmtree(temp_dir)

def test_update_builds_yaml(temp_repo):
    """Test updating builds.yaml with new versions."""
    os_version = '2026.01.0+392'
    pro_version = '2026.01.0+392.pro5'

    success = update_builds_yaml(os_version, pro_version)
    assert success

    # Read the updated file
    path = Path(REPO_PATH) / FILE_PATH
    with open(path, 'r') as f:
        data = yaml.load(f)

    # Verify all 6 fields are updated
    # Note: open_source versions also use the full pro version string
    assert data['rstudio']['open_source']['stable']['desktop']['ver'] == pro_version
    assert data['rstudio']['open_source']['stable']['server']['ver'] == pro_version
    assert data['rstudio']['open_source']['preview']['ver'] == pro_version
    assert data['rstudio']['pro']['stable']['desktop']['ver'] == pro_version
    assert data['rstudio']['pro']['stable']['server']['ver'] == pro_version
    assert data['rstudio']['pro']['stable']['session']['ver'] == pro_version

def test_file_not_found():
    """Test handling of missing file."""
    # Use a non-existent directory
    success = update_builds_yaml('1.0.0', '1.0.0.pro1')
    assert not success
