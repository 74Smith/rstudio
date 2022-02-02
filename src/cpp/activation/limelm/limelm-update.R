
# invoke this script as R -f turbofloat-update.R --args [dir]
# where [dir] is a place where you've downloaded .zip's for each
# version of TurboFloat and TurboActivate
args <- commandArgs(trailingOnly = TRUE)
dir <- args[[1L]]

# extract archives
owd <- setwd(dir)
zipfiles <- list.files(pattern = "[.]zip$")
for (zipfile in zipfiles)
   unzip(zipfile, overwrite = TRUE)
setwd(owd)

all <- list.files(
   path = dir,
   pattern = "[.](?:dylib|dll|lib|so)$",
   full.names = TRUE,
   recursive = TRUE
)

# move back to RStudio directory
setwd(owd)

mappings <- list(
   
   # Windows
   "bin-windows/x86/Turbo" = "win32/x86",
   "bin-windows/x64/Turbo" = "win32/x64",
   
   # macOS
   "bin-macos/lib" = "osx",
   
   # Linux
   "bin-linux/x86/lib" = "linux/i386",
   "bin-linux/x64/lib" = "linux/x86_64",
   "bin-linux/aarch64/lib" = "linux/aarch64"
   
)

for (i in seq_along(mappings)) {
   
   lhs <- names(mappings)[[i]]
   rhs <- mappings[[i]]
   
   source <- grep(lhs, all, value = TRUE)
   target <- rhs
   
   fmt <- "Copying '%s' => '%s'"
   msg <- sprintf(fmt, source, target)
   writeLines(msg)

   dir.create(dirname(target), recursive = TRUE, showWarnings = FALSE)
   file.copy(source, target, overwrite = TRUE)
   
}

# update header files
headers <- list.files(
   path = dir,
   pattern = "Turbo(Float|Activate)[.]h$",
   full.names = TRUE,
   recursive = TRUE
)

file.copy(headers, "include/limelm/", overwrite = TRUE)
