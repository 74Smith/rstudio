import React from 'react';
import HomepageClient from 'client/HomepageClient';

export const ClientContext = React.createContext(new HomepageClient());
export const ClientProvider = ClientContext.Provider;
