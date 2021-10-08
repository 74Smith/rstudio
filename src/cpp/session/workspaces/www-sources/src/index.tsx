import React from 'react';
import ReactDOM from 'react-dom';
import AppRoute from './AppRoute';
import { setCurrentTheme } from './comps/ThemeControl';

// IE-friendly CSS link loading to allow for serverless theming
// This is currently just hardcoded for default and high-contrast
// for accessiblity but we could easily extend this out for other themes.
// This works as the browser will choose the style of the last included
// CSS so by appending this to the end of the <head> element it takes
// priority.

const theme = window.localStorage.getItem('theme');

if (theme) {
  setCurrentTheme(theme || 'default');
}

ReactDOM.render(<AppRoute />, document.getElementById('app') as HTMLElement);

