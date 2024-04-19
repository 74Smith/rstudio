import { createContext, useContext } from 'react';
import LauncherClient from './launcher_client';

export const LauncherContext = createContext(new LauncherClient({}));

export function useLauncher() { return useContext(LauncherContext); }
