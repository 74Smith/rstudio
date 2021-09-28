import * as React from "react";
import * as ReactDOM from "react-dom";
import AppRoute from "./AppRoute";

// IE-friendly CSS link loading to allow for serverless theming
// This is currently just hardcoded for default and high-contrast
// for accessiblity but we could easily extend this out for other themes.
// This works as the browser will choose the style of the last included
// CSS so by appending this to the end of the <head> element it takes
// priority.

let theme = "";

if (window.location.href.indexOf("high-contrast=0") !== -1) {
   window.localStorage.setItem("theme", theme);
} else if (window.location.href.indexOf("high-contrast=1") !== -1) {
   theme = "high-contrast";
   window.localStorage.setItem("theme", theme);
} else if (window.location.href.indexOf("dark-mode=1") !== -1) {
   theme = "dark-mode";
   window.localStorage.setItem("theme", theme);
}

if (theme) {
   document.body.classList.add(theme);
}

ReactDOM.render(<AppRoute />, document.getElementById("app") as HTMLElement);

