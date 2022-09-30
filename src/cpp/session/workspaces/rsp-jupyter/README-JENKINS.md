
# Jenkins

The `rsp-jupyter` plugin is published to PyPI
(https://pypi.org/project/rsp-jupyter/) as part of a Jenkins job:

https://build.rstudioservices.com/job/IDE/job/rsp-jupyter/

Currently, because this code base is only touched rarely, Jenkins builds are
only triggered manually. If you need to build and publish a new version of the
plugin, you can use the "Build with Parameters" button in Jenkins.

The plugin version uses the Workbench version, and so the major + minor + patch
version numbers used should match the version of Workbench this copy of the
plugin is associated with.

Note that because we always instruct customers to install the latest-available
version of the `rsp-jupyter` plugin, it's important that any changes made are
backwards-compatible with other currently-supported versions of Workbench.

Currently, Jenkins is configured to build off of the `feature/rsp-jupyter-jenkins`
branch. For future builds, you might want to either:

1. Reset this branch to the commit of your choice, or
2. Tell Jenkins to start building off of a separate branch altogether.


