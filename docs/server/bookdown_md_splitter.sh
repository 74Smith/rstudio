#!/bin/bash

# Splits a Markdown document by H2 headers into subdocuments.
# Usage: ./quarto_md_splitter.sh <markdown_file>
# Inputs: 
#    markdown_file - A file with Markdown-style headers
# Outputs:
#    markdown_file_splits, a directory containing one Markdown file 
#      for every H2 header in markdown_file. Each of these sub-Markdown files
#      will have the yaml header from markdown_file.
# Example:
#    for fin in *.Rmd; do ./quarto_md_splitter.sh $fin; done

input_file=$1
filename=$(basename -- $input_file)
file_root="${filename%.*}"
output_prefix="$file_root.sub_"

# Debugging
# echo "Found file name: $filename"
# echo "Found file root: $file_root"
# echo "Output prefix: $output_prefix"
# echo "Creating new directory: ${file_root}_splits"

mkdir "${file_root}_splits"

cd "${file_root}_splits"

# Would rather save this to variable but doing so strips newline characters
sed -n /^---$/,/^---$/p "../$filename" > yaml_header

csplit --digits=2 -s --prefix="$output_prefix" --suffix-format='%02d.md' "../$filename" "/^## /" {*}

# Add the yaml header to everything but the first document since it will already have it
ls | grep "$output_prefix" | grep -v "${output_prefix}00.md" |while read -r fin
do
	# TODO: (Maybe?) switch to sed to use less memory?
	cat yaml_header $fin > temp
	mv temp $fin
done

rm yaml_header
