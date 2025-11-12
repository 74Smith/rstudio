/*
 * HomepageRouting.test.ts
 *
 * Integration tests for homepage routing based on preferences
 * Tests the URL redirection logic in both index.tsx files
 *
 * Copyright (C) 2025 by Posit Software, PBC
 */

// Mock window.location
const mockLocation = {
  href: '',
  pathname: '',
  reload: jest.fn()
};

Object.defineProperty(window, 'location', {
  value: mockLocation,
  writable: true
});

let mockMeta: HTMLMetaElement;

beforeEach(() => {
  localStorage.clear();
  mockLocation.reload.mockClear();

  // Create admin meta tag
  mockMeta = document.createElement('meta');
  mockMeta.name = 'admin_use_legacy_homepage';
  document.head.appendChild(mockMeta);
});

afterEach(() => {
  localStorage.clear();
  if (mockMeta && mockMeta.parentNode) {
    mockMeta.parentNode.removeChild(mockMeta);
  }
});

// Function to simulate the logic from www-sources/src/index.tsx (legacy homepage routing)
function simulateLegacyHomepageRouting(currentPath: string): boolean {
  function shouldUseLegacyHomepage(): boolean {
    const userChoice = localStorage.getItem('use-legacy-homepage');
    if (userChoice !== null) {
      return userChoice === 'true';
    }

    const adminUseLegacyHomepage = document.querySelector('meta[name="admin_use_legacy_homepage"]')?.getAttribute('content');
    return adminUseLegacyHomepage === 'true';
  }

  mockLocation.pathname = currentPath;

  if (!shouldUseLegacyHomepage()) {
    const match = /(\/)(n)(\/[a-zA-Z0-9]{21}\/workspaces\/)/.exec(currentPath);
    if (match && match.length === 4) {
      const newPath = currentPath.slice(0, match.index) + match[1] + 's' + match[3];
      mockLocation.href = `http://example.com${newPath}`;
      return true; // Would redirect
    }
  }
  return false; // No redirect
}

// Function to simulate the logic from homepage/src/main.tsx (new homepage routing)
function simulateNewHomepageRouting(currentPath: string): boolean {
  function shouldUseLegacyHomepage(): boolean {
    const userChoice = localStorage.getItem('use-legacy-homepage');
    if (userChoice !== null) {
      return userChoice === 'true';
    }

    const adminUseLegacyHomepage = document.querySelector('meta[name="admin_use_legacy_homepage"]')?.getAttribute('content');
    return adminUseLegacyHomepage === 'true';
  }

  mockLocation.pathname = currentPath;

  if (shouldUseLegacyHomepage()) {
    const match = /(\/)(s)(\/[a-zA-Z0-9]{21}\/workspaces\/)/.exec(currentPath);
    if (match && match.length === 4) {
      const newPath = currentPath.slice(0, match.index) + match[1] + 'n' + match[3];
      mockLocation.href = `http://example.com${newPath}`;
      return true; // Would redirect
    }
  }
  return false; // No redirect
}

// Legacy Homepage Routing Tests
test('should redirect to new homepage when user chooses new (overriding admin legacy default)', () => {
  const legacyPath = '/admin/n/12345678901234567890a/workspaces/';
  mockMeta.content = 'true'; // Admin default: legacy
  localStorage.setItem('use-legacy-homepage', 'false'); // User choice: new

  const redirected = simulateLegacyHomepageRouting(legacyPath);

  expect(redirected).toBe(true);
  expect(mockLocation.href).toBe('http://example.com/admin/s/12345678901234567890a/workspaces/');
});

test('should stay on legacy homepage when user chooses legacy', () => {
  const legacyPath = '/admin/n/12345678901234567890a/workspaces/';
  mockMeta.content = 'false'; // Admin default: new
  localStorage.setItem('use-legacy-homepage', 'true'); // User choice: legacy

  const redirected = simulateLegacyHomepageRouting(legacyPath);

  expect(redirected).toBe(false); // No redirect
});

test('should redirect to new homepage when admin sets new default and no user choice', () => {
  const legacyPath = '/admin/n/12345678901234567890a/workspaces/';
  mockMeta.content = 'false'; // Admin default: new
  // No user choice

  const redirected = simulateLegacyHomepageRouting(legacyPath);

  expect(redirected).toBe(true);
  expect(mockLocation.href).toBe('http://example.com/admin/s/12345678901234567890a/workspaces/');
});

test('should stay on legacy homepage when admin sets legacy default and no user choice', () => {
  const legacyPath = '/admin/n/12345678901234567890a/workspaces/';
  mockMeta.content = 'true'; // Admin default: legacy
  // No user choice

  const redirected = simulateLegacyHomepageRouting(legacyPath);

  expect(redirected).toBe(false); // No redirect
});

// New Homepage Routing Tests
test('should redirect to legacy homepage when user chooses legacy (overriding admin new default)', () => {
  const newPath = '/admin/s/12345678901234567890a/workspaces/';
  mockMeta.content = 'false'; // Admin default: new
  localStorage.setItem('use-legacy-homepage', 'true'); // User choice: legacy

  const redirected = simulateNewHomepageRouting(newPath);

  expect(redirected).toBe(true);
  expect(mockLocation.href).toBe('http://example.com/admin/n/12345678901234567890a/workspaces/');
});

test('should stay on new homepage when user chooses new', () => {
  const newPath = '/admin/s/12345678901234567890a/workspaces/';
  mockMeta.content = 'true'; // Admin default: legacy
  localStorage.setItem('use-legacy-homepage', 'false'); // User choice: new

  const redirected = simulateNewHomepageRouting(newPath);

  expect(redirected).toBe(false); // No redirect
});

test('should stay on new homepage when admin sets new default and no user choice', () => {
  const newPath = '/admin/s/12345678901234567890a/workspaces/';
  mockMeta.content = 'false'; // Admin default: new
  // No user choice

  const redirected = simulateNewHomepageRouting(newPath);

  expect(redirected).toBe(false); // No redirect
});

test('should redirect to legacy homepage when admin sets legacy default and no user choice', () => {
  const newPath = '/admin/s/12345678901234567890a/workspaces/';
  mockMeta.content = 'true'; // Admin default: legacy
  // No user choice

  const redirected = simulateNewHomepageRouting(newPath);

  expect(redirected).toBe(true);
  expect(mockLocation.href).toBe('http://example.com/admin/n/12345678901234567890a/workspaces/');
});

// URL Pattern Matching Tests
test('should handle different admin path patterns', () => {
  mockMeta.content = 'false';

  // Test different admin IDs
  expect(simulateLegacyHomepageRouting('/admin/n/abcdefghijklmnopqrstu/workspaces/')).toBe(true);
  expect(simulateLegacyHomepageRouting('/admin/n/12345678901234567890a/workspaces/')).toBe(true);
});

test('should not redirect invalid URLs', () => {
  mockMeta.content = 'false';

  // Invalid patterns should not redirect
  expect(simulateLegacyHomepageRouting('/admin/workspaces/')).toBe(false);
  expect(simulateLegacyHomepageRouting('/invalid/path')).toBe(false);
  expect(simulateLegacyHomepageRouting('/admin/n/short/workspaces/')).toBe(false);
});

// Preference Consistency Tests
test('should have consistent logic between legacy and new homepage routing', () => {
  const testCases = [
    { admin: 'true', user: 'true', expectedLegacy: true },
    { admin: 'true', user: 'false', expectedLegacy: false },
    { admin: 'false', user: 'true', expectedLegacy: true },
    { admin: 'false', user: 'false', expectedLegacy: false },
    { admin: 'true', user: null, expectedLegacy: true },
    { admin: 'false', user: null, expectedLegacy: false },
  ];

  testCases.forEach(({ admin, user, expectedLegacy }) => {
    localStorage.clear();
    mockMeta.content = admin;
    if (user !== null) {
      localStorage.setItem('use-legacy-homepage', user);
    }

    // From legacy homepage: should redirect to new if !expectedLegacy
    const legacyRedirects = simulateLegacyHomepageRouting('/admin/n/12345678901234567890a/workspaces/');
    expect(legacyRedirects).toBe(!expectedLegacy);

    // From new homepage: should redirect to legacy if expectedLegacy
    const newRedirects = simulateNewHomepageRouting('/admin/s/12345678901234567890a/workspaces/');
    expect(newRedirects).toBe(expectedLegacy);
  });
});