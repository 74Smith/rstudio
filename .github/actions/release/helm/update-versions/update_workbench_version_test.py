from ruamel.yaml import YAML as YAMMOL


def check_yaml_valid():
    yaml = YAMMOL()

    with open('charts/rstudio-workbench/Chart.yaml', 'r') as file:
        try:
            chart = yaml.load(file)
        except Exception as e:
            assert False, f"YAML file is not valid: {e}"

    assert 'version' in chart, "YAML file does not contain 'version' key"
    assert 'appVersion' in chart, "YAML file does not contain 'appVersion' key"
    print("YAML file is valid and contains required keys.")

    return chart['appVersion'], chart['version']


def check_changelog(app_version, chart_version):
    with open('charts/rstudio-workbench/NEWS.md', 'r') as file:
        changelog = file.read()

    assert f"## {chart_version}" in changelog, f"Chart version {chart_version} not found in NEWS.md"
    assert f"- Bump Workbench version to {app_version}" in changelog, f"App version {app_version} not found in NEWS.md"
    print("NEWS contains required updates.")


def check_readme(app_version, chart_version):
    with open('charts/rstudio-workbench/README.md', 'r') as file:
        readme = file.read()

    assert f"![Version: {chart_version}]" in readme, f"Chart version {chart_version} not found in README.md"
    assert f"![AppVersion: {app_version}]" in readme, f"App version {app_version} not found in README.md"
    print("README contains required updates.")

def test_all():
    app_version, chart_version = check_yaml_valid()
    check_changelog(app_version, chart_version)
    check_readme(app_version, chart_version)
