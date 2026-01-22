#!/usr/bin/env python3
import pytest
import tempfile
import os
import sys
import yaml
from pathlib import Path

# Add parent directory to path for imports when running as a script
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from version_utils import parse_pro_version


class TestIntegration:
    """Integration tests for complete workflows."""

    def test_full_update_workflow(self):
        """Test complete workflow from reading to writing _variables.yml."""
        # Create a temporary _variables.yml file
        initial_data = {
            'email': {'sales': 'sales@posit.co'},
            'rsp': {
                'fileversion': '2025.09.0-387.pro2',
                'version': '2025.09.0+387.pro2',
                'versionNumber': '2025.09.0'
            },
            'python': {'version': '3.12.4'}
        }

        with tempfile.NamedTemporaryFile(mode='w', suffix='.yml', delete=False) as f:
            yaml.dump(initial_data, f, indent=2, default_flow_style=False)
            temp_path = f.name

        try:
            # Parse new version
            new_pro_version = '2026.01.0+392.pro5'
            version_info = parse_pro_version(new_pro_version)

            # Read existing file
            with open(temp_path, 'r') as f:
                data = yaml.safe_load(f)

            # Update rsp section
            data['rsp']['fileversion'] = version_info.file_version
            data['rsp']['version'] = version_info.full_version
            data['rsp']['versionNumber'] = version_info.short_version

            # Write back
            with open(temp_path, 'w') as f:
                yaml.dump(data, f, indent=2, default_flow_style=False, sort_keys=False)

            # Verify updates
            with open(temp_path, 'r') as f:
                updated_data = yaml.safe_load(f)

            assert updated_data['rsp']['fileversion'] == '2026.01.0-392.pro5'
            assert updated_data['rsp']['version'] == '2026.01.0+392.pro5'
            assert updated_data['rsp']['versionNumber'] == '2026.01.0'

            # Verify other fields unchanged
            assert updated_data['email']['sales'] == 'sales@posit.co'
            assert updated_data['python']['version'] == '3.12.4'

        finally:
            os.unlink(temp_path)

    def test_creates_rsp_section_if_missing(self):
        """Test that rsp section is created if it doesn't exist."""
        initial_data = {
            'email': {'sales': 'sales@posit.co'},
            'python': {'version': '3.12.4'}
        }

        with tempfile.NamedTemporaryFile(mode='w', suffix='.yml', delete=False) as f:
            yaml.dump(initial_data, f, indent=2, default_flow_style=False)
            temp_path = f.name

        try:
            # Parse new version
            version_info = parse_pro_version('2026.01.0+392.pro5')

            # Read existing file
            with open(temp_path, 'r') as f:
                data = yaml.safe_load(f)

            # Create rsp section and update
            if 'rsp' not in data:
                data['rsp'] = {}

            data['rsp']['fileversion'] = version_info.file_version
            data['rsp']['version'] = version_info.full_version
            data['rsp']['versionNumber'] = version_info.short_version

            # Write back
            with open(temp_path, 'w') as f:
                yaml.dump(data, f, indent=2, default_flow_style=False, sort_keys=False)

            # Verify
            with open(temp_path, 'r') as f:
                updated_data = yaml.safe_load(f)

            assert 'rsp' in updated_data
            assert updated_data['rsp']['fileversion'] == '2026.01.0-392.pro5'
            assert updated_data['rsp']['version'] == '2026.01.0+392.pro5'
            assert updated_data['rsp']['versionNumber'] == '2026.01.0'

        finally:
            os.unlink(temp_path)


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
