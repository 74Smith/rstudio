
## RStudio Workbench Homepage Sources

This folder contains the sources for the RStudio Workbench Homepage. These sources are used to produce the production HTML, Javascript, and CSS assets in the adjacent `www-workspaces` folder.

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

For quick, iterative development, you can follow up a local UI compilation by copying the `www-workspaces` tree to `/usr/lib/rstudio-server/www-workspaces` on an existing RStudio Workbench installation. This saves the trouble of re-building and re-installing the package.

### Debugging

When debugging, you'll want to use a debug build with development sources so that you can have access to un-minified sources and source maps. Here's how to get that set up:

1. Create a debug build of RStudio Workbench by specifying `CMAKE_BUILD_TYPE=Debug` in the environment when running `make-package`.
2. Install the resulting package and start the server (the `iterate-pro.sh` script in `vagrant/` makes this convenient).
3. Start the NPM development server: run `npm start` from inside this directory (`www-sources`). This will start the NPM development server on port 3000.
4. Open a web browser and go to the RStudio Workbench home page. 
5. Append `debug.htm` to the URL to go to the debug version of the home page; for example, if your URL is `http://localhost:8787/s/57ea13c286bd33c286bd3/workspaces/`, go to `http://localhost:8787/s/57ea13c286bd33c286bd3/workspaces/debug.htm`. 

You're now looking at a version of the Workbench homepage which loads content from both the RStudio Workbench server and the NPM development server. To set breakpoints in the TypeScript sources:

1. Open the browser's Developer Tools (e.g. via Inspect Element)
2. Click the Sources tab
3. Press <kbd>Ctrl</kbd>+<kbd>P</kbd> and begin typing the name of the TypeScript file you'd like to set a breakpoint in.

### Unit tests

The unit tests are written using [Jest](https://jestjs.io/).  To run the unit tests, run the following inside the `www-sources` directory:

    $ npm test

In watch mode, the unit tests will automatically run tests on files as you save them.

### Committing

A feature of the build scripts is that they produce a filename that's different on every build. This ensures that browsers can cache the files forever with impunity.

When you are ready to commit, make sure you `git rm` the old `.js` files (etc) and `git add` the new ones, like so:

    $ git rm www-workspaces/static/js/main.0a9fbc2.js
    $ git add www-workspaces/static/js/main.ccd9377.js

Git will track this as a rename since the vast majority of the content is similar.


