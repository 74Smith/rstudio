const NEW_TAB_ALLOWED = false;

export function navigate(url: string, newTab = false): Window | undefined  {
  if (!newTab || !NEW_TAB_ALLOWED) {
    window.location.assign(url);
  } else {
    return window.open(url, '_blank') || undefined;
  }
}
