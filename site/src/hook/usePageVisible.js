import { useEffect, useState } from 'react';

// True while the page is visible. Polling and live updates pause while the tab is hidden, so
// a forgotten background tab doesn't keep loading the device (each open tab polls separately).
export function usePageVisible() {
    const [visible, setVisible] = useState(() => typeof document === 'undefined' || !document.hidden);

    useEffect(() => {
        const onChange = () => setVisible(!document.hidden);
        document.addEventListener('visibilitychange', onChange);
        return () => document.removeEventListener('visibilitychange', onChange);
    }, []);

    return visible;
}
