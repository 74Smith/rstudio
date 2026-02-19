# import yaml parser
from ruamel.yaml import YAML as YAMMOL
import re
import os
import argparse
import sys
from pathlib import Path

# Add parent directory to path for shared modules
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from version_utils import parse_os_version

yaml = YAMMOL()
yaml.indent(mapping=2, sequence=4, offset=2)

# Check if running in GitHub Actions
IN_GITHUB_ACTIONS = os.environ.get('GITHUB_ACTIONS') == 'true'


def strip_trailing_spaces(file_path):
    """Remove trailing spaces from all lines in a file."""
    with open(file_path, 'r') as file:
        lines = file.readlines()

    # Strip trailing spaces from each line but preserve newlines
    cleaned_lines = [line.rstrip() + '\n' if line.endswith('\n') else line.rstrip() for line in lines]

    with open(file_path, 'w') as file:
        file.writelines(cleaned_lines)


def update_workbench_version(new_app_version):
    file_path = 'charts/rstudio-workbench/Chart.yaml'

    with open(file_path, 'r') as file:
        chart = yaml.load(file)

        version = chart.get('version', '')
        app_version = chart.get('appVersion', '')

        print(f"::group::Updating Helm Chart")
        print(f"Current chart version: {version}")
        print(f"Current appVersion: {app_version}")

        v_split = version.split('.')
        v_split[-1] = str(int(v_split[-1]) + 1)

        chart['version'] = '.'.join(v_split)
        chart['appVersion'] = new_app_version

    with open(file_path, 'w') as file:
        yaml.dump(chart, file)
    strip_trailing_spaces(file_path)
    print(f"Updated file: {file_path}")

    print(f"New chart version: {chart['version']}")
    print(f"New appVersion: {new_app_version}")
    print("::endgroup::")

    # Set GitHub Actions outputs if running in GitHub Actions
    if IN_GITHUB_ACTIONS:
        # this is a controlled path. If GHA is breached then there are bigger problems
        # snyk:ignore:Path Traversal
        with open(os.environ.get('GITHUB_OUTPUT', '/dev/null'), 'a') as f:
            f.write(f"chart-version={chart['version']}\n")
            f.write(f"app-version={new_app_version}\n")

    return chart['version']


def update_annotations(new_app_version):
    file_path = 'charts/rstudio-workbench/Chart.yaml'

    with open(file_path, 'r') as file:
        chart = yaml.load(file)

        print(f"::group::Updating Annotations")
        # this is a string and not a list of objects like it should be
        # I don't know why that is - but we can parse it as yaml again
        annots_raw = chart.get("annotations").get("artifacthub.io/images")

        annots_raw = re.sub(r'^(\s*image: )(rstudio/rstudio-workbench|rstudio/r-session-complete)(\:ubuntu[.0-9^-]+-)(\d{4}\.\d{2}\.\d{1,2})$',
                            rf'\1\2\g<3>{new_app_version}', annots_raw, flags=re.MULTILINE)

        chart["annotations"]["artifacthub.io/images"] = annots_raw

    with open(file_path, 'w') as file:
        yaml.dump(chart, file)
    strip_trailing_spaces(file_path)
    print(f"Updated file: {file_path}")

    print(f"Updated ArtifactHub image annotations to: {new_app_version}")
    print("::endgroup::")

ENTRY_TEMPLATE = """
## {chart_version}

- Bump Workbench version to {new_app_version}

"""

def update_changelog(new_app_version, chart_version):
    file_path = 'charts/rstudio-workbench/NEWS.md'

    print(f"::group::Updating Changelog")
    with open(file_path, 'r') as file:
        changelog = file.read()

    new_entry = ENTRY_TEMPLATE.format(chart_version=chart_version, new_app_version=new_app_version)
    changelog = re.sub(r'#\s+Changelog\n\n',
                       rf'\g<0>{new_entry}', changelog, count=1, flags=re.MULTILINE)

    with open(file_path, 'w') as file:
        file.write(changelog)
    strip_trailing_spaces(file_path)
    print(f"Updated file: {file_path}")

    print(f"Added new changelog entry for version: {chart_version} (Workbench {new_app_version})")
    print("::endgroup::")


def update_readme(new_app_version, chart_version):
    file_path = 'charts/rstudio-workbench/README.md'

    print(f"::group::Updating README")
    with open(file_path, 'r') as file:
        readme = file.read()

    match = re.search(r'#\sPosit Workbench\n\n', readme, flags=re.MULTILINE)
    if match is not None:
        pos = match.end(0)
        end = readme.find('\n# ', pos)
        line = readme[pos:end]
        line = re.sub(r'\!\[Version: [^]]+\]',
                      rf'![Version: {chart_version}]', line)
        line = re.sub(r'\/Version-[^-]+-', rf'/Version-{chart_version}-', line)

        line = re.sub(r'\!\[AppVersion: [^]]+\]',
                      rf'![AppVersion: {new_app_version}]', line)
        line = re.sub(r'\/AppVersion-[^-]+-',
                      rf'/AppVersion-{new_app_version}-', line)
        readme = readme[:pos] + line + readme[end:]
    else:
        print("Could not find Posit Workbench section in README.md")
        print("::endgroup::")
        return

    with open(file_path, 'w') as file:
        file.write(readme)
    strip_trailing_spaces(file_path)
    print(f"Updated file: {file_path}")

    print(f"Updated README with new chart version: {chart_version}, appVersion: {new_app_version}")
    print("::endgroup::")


def main():
    parser = argparse.ArgumentParser(description='Update Helm chart versions for RStudio Workbench')
    parser.add_argument('app_version', help='New Workbench app version (e.g., 2026.01.0)', default="2185.04.0", nargs='?')
    args = parser.parse_args()

    new_app_version = args.app_version
    if not new_app_version:
        new_app_version = '2185.04.0'  # default version

    # Parse version to extract short version (yyyy.mm.patch format only, no build suffix)
    version = parse_os_version(new_app_version)
    short_version = version.short_version

    print(f"::notice::Updating Helm chart for Workbench version {new_app_version} (using {short_version} for images)")

    # Execute all updates - use short_version for all Helm chart references
    chart_version = update_workbench_version(short_version)
    update_annotations(short_version)
    update_changelog(short_version, chart_version)
    update_readme(short_version, chart_version)

    print(f"::notice::Helm chart update completed. New chart version: {chart_version}")

    # Set final GitHub outputs for summary
    if IN_GITHUB_ACTIONS:
        with open(os.environ.get('GITHUB_SUMMARY', '/dev/null'), 'a') as f:
            f.write(f"## Helm Chart Update\n\n")
            f.write(f"- Workbench Version: `{short_version}` (from input `{new_app_version}`)\n")
            f.write(f"- Helm Chart Version: `{chart_version}`\n")
            f.write("\n### Files Updated:\n\n")
            f.write("- `charts/rstudio-workbench/Chart.yaml`\n")
            f.write("- `charts/rstudio-workbench/NEWS.md`\n")
            f.write("- `charts/rstudio-workbench/README.md`\n")


if __name__ == "__main__":
    main()
