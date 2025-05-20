# This script is used to initialize the package manager for the devcontainer.
rspm create repo --name=CRAN --description='Cran Primary'
rspm subscribe --repo=CRAN --source=cran
rspm sync --type=cran

rspm create repo --name=cran-two --description='Cran Secondary'
rspm subscribe --repo=cran-two --source=cran
rspm sync --type=cran
