# some laziness to ensure we move to the 'install-crashpad' folder
if (file.exists("rstudio.Rproj"))
   setwd("dependencies/windows/install-crashpad")

source("../tools.R")
section("The working directory is: '%s'", getwd())
progress("Producing crashpad build")
owd <- getwd()

# initialize log directory (for when things go wrong)
unlink("logs", recursive = TRUE)
dir.create("logs")
options(log.dir = normalizePath("logs"))

# put RStudio tools on PATH
PATH$prepend("../tools")

# initialize variables
depot_tools_url <- "https://storage.googleapis.com/chrome-infra/depot_tools.zip"
depot_tools_filename <- basename(depot_tools_url)
output_dir <- normalizePath(file.path(owd, ".."), winslash = "/")
depot_tools_dirname <- tools::file_path_sans_ext(depot_tools_filename)
depot_tools_dir <- file.path(output_dir, depot_tools_dirname)
crashpad_dir <- file.path(output_dir, "crashpad")
crashpad_output_dir <- file.path(crashpad_dir, "crashpad", "out", "Default")
crashpad_binary <- file.path(crashpad_output_dir, "crashpad_handler.exe")

if (!file.exists(depot_tools_dir)) {
   
   # download depot_tools if we don't have it
   if (!file.exists(depot_tools_filename)) {
      section("Downloading depot_tools...")
      download(depot_tools_url, destfile = depot_tools_filename)
      if (!file.exists(depot_tools_filename))
         fatal("Failed to download '%s'", depot_tools_filename)
   }
   
   # extract depot_tools
   progress("Extracting archive -- please wait a moment...")
   exec("7z.exe", "x -mmt4", depot_tools_filename, sprintf("-o%s", depot_tools_dir))   
}

if (!file.exists(crashpad_dir)) {
   
   # create crashpad directory
   dir.create(crashpad_dir)
   
   setwd(crashpad_dir)
   
   # use depot_tools to fetch crashpad
   exec("..\\depot_tools\\fetch", "crashpad")
} else {
   setwd(crashpad_dir)
}

setwd("crashpad")

if (!file.exists(crashpad_output_dir)) {
   # generate crashpad makefiles
   exec("..\\..\\depot_tools\\gn", "gen", "out/Default")
   
   # build crashpad
   exec("..\\..\\depot_tools\\ninja", "-C", "out/Default")
}

# ensure crashpad binary exists
if (!file.exists(crashpad_binary)) {
   fatal("Failed to build crashpad handler '%s'", crashpad_binary)
}

setwd(owd)
progress("crashpad built successfully!")
