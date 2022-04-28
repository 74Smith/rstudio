export function navigate(url: string, newTab = false): Window | undefined  {
  if (!newTab) {
    window.location.assign(url);
  } else {
    return window.open(url, '_blank') || undefined;
  }
}
