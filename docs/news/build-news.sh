#! /usr/bin/env Rscript

# Install TinyTex to support PDF rendering
system2("quarto", c("tools", "install", "tinytex"))

# render all formats
result <- system2("quarto", c("render", "--to", "html"))

if (result == 0) {
	# If the render succeeded, create a zip of the docs
	oldwd <- setwd('_site')
	on.exit(setwd(oldwd), add = TRUE)
	site_files <- list.files(recursive = TRUE)
} else {
	# The render failed :(
	stop("Render failed with a non-zero error code")
}
