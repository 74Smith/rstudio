import { Component } from "./bom.schema";

export type ExternalRepo = Component & {
  path: string
  version: string
}

export const EXTERNAL_REPOS: ExternalRepo[] = [
  {
    type: 'application',
    version: '0.6.0',
    name: 'https://github.com/rstudio/saml',
    path: './dependencies/common/overlay/rserver-saml'
  },
  {
    type: 'application',
    version: '0.6.0',
    name: 'https://github.com/rstudio/openid',
    path: './dependencies/common/overlay/rserver-openid'
  },
  {
    type: 'library',
    version: '2.10.0',
    name: 'https://github.com/rstudio/gwt',
    path: './src/gwt/lib/gwt/gwt-rstudio'
  },
  {
    type: 'library',
    version: '2.10.1',
    name: 'https://github.com/rstudio/launcher',
    path: './dependencies/common/overlay/launcher/rstudio-launcher'
  },
  {
    type: 'application',
    version: '4.14.1',
    name: 'https://github.com/coder/code-server',
    path: '/usr/lib/rstudio-server/bin/code-server'
  },
];
