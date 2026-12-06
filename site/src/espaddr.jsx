// Where the UI finds the device.
//  - Production build (served by the device itself): same-origin relative URLs.
//  - Dev server (`npm start`): the board at VITE_DEVICE_IP, set in site/.env.local
//    (see .env.example), default mesmerizer.local, passed in by vite.config.mjs as __DEV_DEVICE_ADDRESS__.
const address = import.meta.env.DEV ? __DEV_DEVICE_ADDRESS__ : undefined;
const httpPrefix = address ? `http://${address}` : undefined;
const wsPrefix   = address ? `ws://${address}/ws` : `ws://${window.location.host}/ws`;

export { address, httpPrefix, wsPrefix };
