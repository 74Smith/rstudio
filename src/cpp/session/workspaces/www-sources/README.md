
## RStudio Workbench Homepage Sources

This folder contains the sources for the RStudio Workbench Homepage. These sources are used by Wepback to produce the production HTML, Javascript, and CSS assets in the adjacent `../www-workspaces` folder.

**Please Note:** We check the final (compiled) production scripts into git. Be sure to add changes in `../www-workspaces` when preparing a commit. Webpack will automatically copy files during development, but it will not stage them.

### Dev Setup

The Homepage is built with React, Typescript and Bootstrap. Consequently, you need a working installation of Node and the Node Package Manager to work with it. Install `npm` with your favorite package manager, then enter this directory and run:

`$ npm install`

This will install all of the necessary Node packages for you.

Remember to also do:

```shell
$ cd ./auto-deploy
$ npm install
```

The auto-deploy mini-project automates copying files from `../www-workspaces` to `/usr/lib/rstudio-server/.` whenever a file change is detected, so that you can run the `rstudio-server` service but view the most up-to-date version of your changes. This process races with Webpack's auto-refresh feature, so you may have to manually refresh the browser occasionally.

#### Editor configuration

Because the sources are all TypeScript, capable editors will give you good refactoring and autocompletion support. Visual Studio Code has great TypeScript support out of the box, and there are good plugins for Vim and friends.

**ESLint is also requried to enforce linting rules,** and Prettier is highly recommended to maintain consistent formatting across files.

### Active Development

Use `$ npm run dev` to start the Webpack compiler, which builds the application to `../www-workspaces/static`

This will build a development version of the application with an inline source map, which allows you to open the devtools in the browser and inspect and breakpoint the un-minified source code.

If you are running the server as an instance (not as a service), then Webpack auto-refreshes will work as expected. Otherwise, if you working with the `rstudio-server` service, use the aforementioned auto-deploy strategy like so:

```shell
$ cd ./auto-deploy
$ sudo node .` or `$ sudo ./start.sh
```

* `sudo` is required for write permissions when copying files to `/usr/lib/rstudio-server`
* If you wish to make changes to this micro-project, edit `./src/index.ts` and then run `$ ./compile.sh`

#### Development Philosophy

The goal is to maintain zero warnings at all times *without* cheating by disabling ESLint linter warnings. In general, when working with Typescript, using shortcuts like `any` is unfavorable, as it defeats the purpose of using TypeScript in the first place. In some instances, however, it is unavoidable. Please use your best judgment when making exceptions.

### Debugging

1. Ensure that you are either running the Webpack server in devmode (as explained above), or that you have run `$ npm run deploy-dev`
2. Open the browser's Developer Tools (e.g. via Inspect Element)
3. Click the Sources tab
4. Press <kbd>Ctrl</kbd>+<kbd>P</kbd> and begin typing the name of the TypeScript file you'd like to set a breakpoint in.

### Unit tests

The unit tests are written using [Jest](https://jestjs.io/).  To run the unit tests, run the following inside the `www-sources` directory:

`$ npm test` 

or 

`$ npm run test`

In watch mode, the unit tests will automatically run tests on files as you save them.

### Committing

Webpack generates a lot of hot-update temp files for quick-reloading while you are developing. We do not want to commit these files, so remove them beforehand.

`$ find ../www-workspaces/static -name "*hot-update*" -delete`

Run

`$ npm run deploy-prod`

to build the project in production mode (minified, no source maps, no connection a devserver). This will overwrite the files in `../www-workspaces/static` with the production copies.

Commit all of these files. Git can identify the same binary/text data and generate rename.
