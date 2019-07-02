import * as React from 'react';
import * as ReactDOM from 'react-dom';
import AppRoute from './AppRoute';

// IE-friendly CSS link loading to allow for serverless theming
// This is currently just hardcoded for default and high-contrast
// for accessiblity but we could easily extend this out for other themes.
// This works as the browser will choose the style of the last included
// CSS so by appending this to the end of the <head> element it takes
// priority.
if (window.location.href.indexOf('high-contrast=0') !== -1) {
  window.localStorage.setItem("theme", "");
}
if (window.location.href.indexOf('high-contrast=1') !== -1) {
  window.localStorage.setItem("theme", "high-contrast");
}

const cssId = 'loaded_css';
if (!document.getElementById(cssId))
{
  const head  = document.getElementsByTagName('head')[0];
  const link  = document.createElement('link');
  link.id   = cssId;
  link.rel  = 'stylesheet';
  link.type = 'text/css';
  const themeStr = window.localStorage.getItem("theme") === "high-contrast" ? '-high-contrast' : '';
  link.href = './static/css/server-pro' + themeStr  + '.css';
  link.media = 'all';
  head.appendChild(link);
}

ReactDOM.render(
  <AppRoute />,
  document.getElementById('app') as HTMLElement
);

