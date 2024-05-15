import { createContext } from 'react';
import LauncherClient from './LauncherClient';

export const LauncherContext = createContext(new LauncherClient({}));
