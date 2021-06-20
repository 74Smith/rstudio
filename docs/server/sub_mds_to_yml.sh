#!/bin/bash

# Generates a minimal YAML skeleton from the outputs of quarto_md_splitter.sh.
# Usage: 
# Inputs: 
#    markdown_file - A file with Markdown-style headers
# Outputs:
#    yaml_skeleton.yml - A yml file that creates a section in the Quarto sidebar
#    	for each original Rmd document with separate pages for each of the sub
#	    Markdown documents. 
# Notes: 
#    yaml_skeleton.yml is not deleted by this file, so you may need to 
#		      delete it between runs.
#    This script is only written to work on stdout and will need to be modified
#    to work with single file arguments.
# Example:
#    ls *.Rmd | ./sub_mds_to_yml.sh

touch yaml_skeleton.yml

while IFS= read -r file
do 	
	filename=$(basename -- $file)
	file_root="${filename%.*}"
	output_prefix="$file_root.sub_"
	echo "- section: $file_root" >> yaml_skeleton.yml
	echo "  href: ${file_root}_splits/${file_root}.sub_00.md" >> yaml_skeleton.yml
	echo '  contents:' >> yaml_skeleton.yml
	ls "${file_root}_splits/"* | grep -v "${file_root}.sub_00.md" | while read -r inner_file
	do
		echo "    - $inner_file" >> yaml_skeleton.yml
	done

done 
