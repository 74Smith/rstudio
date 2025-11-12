/*
 * HomepageHeader.test.tsx
 *
 * Tests for homepage switching functionality in the legacy homepage header
 *
 * Copyright (C) 2025 by Posit Software, PBC
 */

import React from 'react';
import { render, screen, fireEvent } from '@testing-library/react';
import '@testing-library/jest-dom';
import { HomepageHeader } from './HomepageHeader';
import { IModel } from '../client/Interface';
import HomepageClient from '../client/HomepageClient';

// Create a real HomepageClient instance for testing
const mockClient = new HomepageClient('http://test', 'mock-csrf-token');

// Mock window.location.reload
const mockReload = jest.fn();
Object.defineProperty(window, 'location', {
  value: {
    reload: mockReload
  },
  writable: true
});

// Mock model data
const mockModel: IModel = {
  username: 'testuser',
  systemUsername: 'testuser',
  userDisplayName: 'Test User',
  sessions: [],
  remaining_sessions: 5,
  shared_projects: [],
  projects: [],
  notebooks: [],
  recently_published: [],
  published_apps: [],
  published_reports: [],
  jobs: [],
  jobs_error: null,
  launcher_sessions: true,
  commit: 'abc123',
  version: '1.0.0',
  release_name: 'Test Release',
  copyright_year: 2025,
  debug_build: false,
  build: 'test-build',
  timestamp: Date.now(),
  empty_project_id: 'empty',
  workspaces_project_id: 'workspaces',
  new_project_url: '/new-project',
  new_session_url: '/new-session',
  open_project_url: '/open-project',
  has_sessions: false,
  has_projects: false,
  has_apps: false,
  has_reports: false,
  has_published: false,
  has_active_jobs: false,
  has_completed_jobs: false,
  active_jobs: [],
  completed_jobs: [],
  short_commit: 'abc123',
  workbenches: ['rstudio'],
  clear_vscode_db_on_logout: false,
  clear_positron_db_on_logout: false
};

beforeEach(() => {
  localStorage.clear();
  mockReload.mockClear();
});

afterEach(() => {
  localStorage.clear();
});

test('should render "Switch to new homepage" button', () => {
  render(<HomepageHeader model={mockModel} client={mockClient} />);

  const switchButton = screen.getByText('Switch to new homepage');
  expect(switchButton).toBeInTheDocument();
});

test('should set localStorage to false and reload when clicking "Switch to new homepage"', () => {
  render(<HomepageHeader model={mockModel} client={mockClient} />);

  const switchButton = screen.getByText('Switch to new homepage');
  fireEvent.click(switchButton);

  // Should set localStorage to 'false' (not remove it)
  expect(localStorage.getItem('use-legacy-homepage')).toBe('false');

  // Should reload the page
  expect(mockReload).toHaveBeenCalledTimes(1);
});

test('should override admin default when user clicks switch', () => {
  // Simulate admin default being legacy homepage
  const mockMeta = document.createElement('meta');
  mockMeta.name = 'admin_use_legacy_homepage';
  mockMeta.content = 'true';
  document.head.appendChild(mockMeta);

  render(<HomepageHeader model={mockModel} client={mockClient} />);

  const switchButton = screen.getByText('Switch to new homepage');
  fireEvent.click(switchButton);

  // Should explicitly set to false to override admin default
  expect(localStorage.getItem('use-legacy-homepage')).toBe('false');

  // Clean up
  mockMeta.remove();
});

test('should work when localStorage already has legacy preference', () => {
  localStorage.setItem('use-legacy-homepage', 'true');

  render(<HomepageHeader model={mockModel} client={mockClient} />);

  const switchButton = screen.getByText('Switch to new homepage');
  fireEvent.click(switchButton);

  // Should change from 'true' to 'false'
  expect(localStorage.getItem('use-legacy-homepage')).toBe('false');
  expect(mockReload).toHaveBeenCalledTimes(1);
});

test('should display user information correctly', () => {
  render(<HomepageHeader model={mockModel} client={mockClient} />);

  // Should show display name if available
  expect(screen.getByText('Test User')).toBeInTheDocument();
});

test('should fall back to username when no display name', () => {
  const modelWithoutDisplayName = {
    ...mockModel,
    userDisplayName: null
  };

  render(<HomepageHeader model={modelWithoutDisplayName} client={mockClient} />);

  // Should show username as fallback
  expect(screen.getByText('testuser')).toBeInTheDocument();
});