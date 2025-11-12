/*
 * HomepagePreference.test.ts
 *
 * Copyright (C) 2025 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

/**
 * Tests for homepage preference hierarchy logic
 * Tests the preference resolution order:
 * 1. Explicit user choice (localStorage) - highest priority
 * 2. Admin default (meta tag from server)
 * 3. System default (new homepage)
 */

describe('Homepage Preference Logic', () => {
  let mockMeta: HTMLMetaElement;

  beforeEach(() => {
    // Clear localStorage
    localStorage.clear();

    // Remove any existing meta tag
    const existingMeta = document.querySelector('meta[name="admin_use_legacy_homepage"]');
    if (existingMeta) {
      existingMeta.remove();
    }

    // Create a fresh meta tag for each test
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

  function shouldUseLegacyHomepage(): boolean {
    // Check for explicit user choice first
    const userChoice = localStorage.getItem('use-legacy-homepage');
    if (userChoice !== null) {
      return userChoice === 'true';
    }

    // Check admin default (this will be set by the server when useLegacyHomepage=true)
    const adminUseLegacyHomepage = document.querySelector('meta[name="admin_use_legacy_homepage"]')?.getAttribute('content');
    return adminUseLegacyHomepage === 'true';
  }

  describe('User choice takes precedence', () => {
    it('should use legacy homepage when user explicitly chooses legacy (overriding admin default new)', () => {
      mockMeta.content = 'false'; // Admin default: new homepage
      localStorage.setItem('use-legacy-homepage', 'true'); // User choice: legacy

      expect(shouldUseLegacyHomepage()).toBe(true);
    });

    it('should use new homepage when user explicitly chooses new (overriding admin default legacy)', () => {
      mockMeta.content = 'true'; // Admin default: legacy homepage
      localStorage.setItem('use-legacy-homepage', 'false'); // User choice: new

      expect(shouldUseLegacyHomepage()).toBe(false);
    });

    it('should use legacy homepage when user explicitly chooses legacy (matching admin default)', () => {
      mockMeta.content = 'true'; // Admin default: legacy homepage
      localStorage.setItem('use-legacy-homepage', 'true'); // User choice: legacy

      expect(shouldUseLegacyHomepage()).toBe(true);
    });

    it('should use new homepage when user explicitly chooses new (matching admin default)', () => {
      mockMeta.content = 'false'; // Admin default: new homepage
      localStorage.setItem('use-legacy-homepage', 'false'); // User choice: new

      expect(shouldUseLegacyHomepage()).toBe(false);
    });
  });

  describe('Admin default when no user choice', () => {
    it('should use legacy homepage when admin sets default to legacy and no user choice', () => {
      mockMeta.content = 'true'; // Admin default: legacy homepage
      // No localStorage entry

      expect(shouldUseLegacyHomepage()).toBe(true);
    });

    it('should use new homepage when admin sets default to new and no user choice', () => {
      mockMeta.content = 'false'; // Admin default: new homepage
      // No localStorage entry

      expect(shouldUseLegacyHomepage()).toBe(false);
    });
  });

  describe('System default when no admin or user choice', () => {
    it('should use new homepage when no admin setting and no user choice', () => {
      // No meta tag content set (undefined)
      // No localStorage entry

      expect(shouldUseLegacyHomepage()).toBe(false);
    });

    it('should use new homepage when admin meta tag is missing', () => {
      mockMeta.remove();
      // No localStorage entry

      expect(shouldUseLegacyHomepage()).toBe(false);
    });
  });

  describe('Edge cases', () => {
    it('should handle empty string localStorage values as explicit choice', () => {
      mockMeta.content = 'true'; // Admin default: legacy homepage
      localStorage.setItem('use-legacy-homepage', ''); // User choice: empty string

      // Empty string is not 'true', so should be false
      expect(shouldUseLegacyHomepage()).toBe(false);
    });

    it('should handle invalid localStorage values as explicit choice', () => {
      mockMeta.content = 'true'; // Admin default: legacy homepage
      localStorage.setItem('use-legacy-homepage', 'invalid'); // User choice: invalid

      // Invalid string is not 'true', so should be false
      expect(shouldUseLegacyHomepage()).toBe(false);
    });

    it('should handle invalid admin meta tag values as false', () => {
      mockMeta.content = 'invalid'; // Admin default: invalid
      // No localStorage entry

      expect(shouldUseLegacyHomepage()).toBe(false);
    });
  });
});