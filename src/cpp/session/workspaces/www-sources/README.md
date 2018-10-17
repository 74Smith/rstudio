
## RStudio Server Homepage Sources

This folder contains the sources for the RStudio Server Homepage. These sources are used to produce the production HTML, Javascript, and CSS assets in the adjacent `www-workspaces` folder.

We check the final (compiled) production scripts into git, so when making changes to files in this folder, you'll want to make sure you're making an accompanying change to the compiled code in `www-workspaces`.

### Dev Setup

The Homepage is built with React. Consequently, you need a working installation of Node and the Node Package Manager to work with it. Install `npm` with your favorite package manager, then enter this directory and run:

    $ npm install

This will install all of the necessary Node packages for you.

#### Editor configuration

Because the sources are mostly TypeScript, capable editors will give you good refactoring and autocompletion support. Visual Studio Code has great TypeScript support out of the box, and there are good plugins for Vim and friends.

Make sure your editor is configured to use [TSLint](https://palantir.github.io/tslint/). You won't be able to compile successfully without a clean bill of health from TSLint, so having advance warning in your editor is very useful!

### Compilation

Once you've made your changes, run the following command to compile them:

    $ ./compile-ui.sh

This command will do an `npm run build` for you to produce the production sources, and then copy the built sources into the `www-workspaces` tree.

For quick, iterative development, you can follow up a local UI compilation by copying the `www-workspaces` tree to `/usr/lib/rstudio-server/www-workspaces` on an existing RStudio Server Pro installation. This saves the trouble of re-building and re-installing the package.

### Committing

A feature of the build scripts is that they produce a filename that's different on every build. This ensures that browsers can cache the files forever with impunity.

When you are ready to commit, make sure you `git rm` the old `.js` files (etc) and `git add` the new ones, like so:

    $ git rm www-workspaces/static/js/main.0a9fbc2.js
    $ git add www-workspaces/static/js/main.ccd9377.js

Git will track this as a rename since the vast majority of the content is similar.


