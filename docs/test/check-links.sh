#!/bin/bash

# Function to display help text
show_help() {
    echo "Helper script to check for broken links. Run in any docs directory where docs have been built into a ./_site/ directory" 
    echo
    echo "Usage: $(basename "$0") [options]"
    echo
    echo "Options:"
    echo "  -c            [optional] The .htmltest.yml config file to use. Default is docs/test/.htmltest.yml"
    echo "  -d            [optional] The directory containing the ./_site/ build to check. Default is the current directory"
    echo "  -h, --help    Show this help message and exit"
}

# Initialize variables
script_dir=$(dirname "$0")
config_file=$(realpath "$script_dir/.htmltest.yml")
test_dir=$(pwd)
os=$(uname -s)
arch=$(uname -m)

case "$arch" in
    x86_64)
        arch="amd64"
        ;;
    aarch64)
        arch="arm64"
        ;;
esac

if [ "$os" == "Darwin" ]; then
    os="macos"
else
    os="linux"
fi

# Parse command line options
while [[ $# -gt 0 ]]; do
    case $1 in
        -c|--config)
            config_file=$(realpath "$2")
            shift 2
            ;;
        -d|--dir)
            test_dir="$2"
            shift 2
            ;;
        -h|--help)
            show_help
            exit 0
            ;;
        *)
            shift
            ;;
    esac
done

# download from https://rstudio-buildtools.s3.us-east-1.amazonaws.com/htmltest/0.17.0/htmltest_0.17.0_[macos/linux]_[amd/arm]64.tar.gz and place it in docs/test/bin/[macos/linux]_[amd/arm]64/htmltest
download_htmltest() {
    # Download the htmltest binary
    echo "Downloading htmltest binary from https://rstudio-buildtools.s3.amazonaws.com/htmltest/0.17.0/htmltest_0.17.0_"$os"_"$arch".tar.gz"
    mkdir -p "$script_dir/bin/"$os"_"$arch
    curl -L https://rstudio-buildtools.s3.amazonaws.com/htmltest/0.17.0/htmltest_0.17.0_"$os"_"$arch".tar.gz | tar xz -C "$script_dir/bin/"$os"_"$arch
}

# Check if the htmltest binary exists
htmltest_binary=$(realpath "$script_dir/bin/"$os"_"$arch"/htmltest")
if [ ! -f "$htmltest_binary" ]; then
    download_htmltest
    htmltest_binary=$(realpath "$script_dir/bin/"$os"_"$arch"/htmltest")
fi

# .htmltest.yml config file order of preference:
#    1. config file passed with -c
#    2. .htmltest.yml config file in the working directory
#    3. default .htmltest.yml config file at docs/test/.htmltest.yml
if [ -z "$config_file" ]; then
    echo "$config_file does not exist. Using default test/.htmltest.yml config file"
    config_file=$(realpath "$script_dir/.htmltest.yml")
fi

# Check if the _site directory exists
if [ ! -d "$test_dir/_site" ]; then
    echo "$test_dir/_site/ directory not found. Please run this script in the directory where the docs have been built, or pass the directory with the -d option"
    exit 1
fi

# Run the htmltest binary from the current directory
pushd "$test_dir" > /dev/null
"$htmltest_binary" -c "$config_file"
exit_code=$?
popd > /dev/null

exit $exit_code
