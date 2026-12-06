import { useEffect } from 'react';
import { createPortal } from 'react-dom';

// Full-screen notice while the device installs a firmware upload (state pushed on /ws/effects, see
// effectsContext). Dims and blocks the whole UI: the device pauses its effects meanwhile and the UI's
// controls wouldn't do anything useful. An error shows the same way, with a Dismiss button.
const UpdateOverlay = ({ update, onDismiss }) => {
    const failed     = !!update.error;
    const restarting = !failed && (update.restarting || update.progress >= 100);
    const progress   = Math.min(update.progress ?? 0, 100);

    // Keep the page behind from scrolling while the overlay is up
    useEffect(() => {
        const old = document.body.style.overflow;
        document.body.style.overflow = 'hidden';
        return () => { document.body.style.overflow = old; };
    }, []);

    const title = failed ? 'Firmware update failed' : restarting ? 'Restarting…' : 'Updating firmware';
    const detail = failed
        ? update.error
        : restarting
            ? 'The new firmware is installed. The device is restarting and this page reconnects by itself.'
            : 'Effects are paused until the update finishes. Keep the device powered.';

    return createPortal(
        <div className="update-overlay" role="alertdialog" aria-modal="true" aria-labelledby="update-title" aria-describedby="update-detail">
            <div className={`update-card${failed ? ' update-card--error' : ''}`}>
                <div className={`update-ring${restarting ? ' update-ring--spin' : ''}`} style={{ '--p': failed ? 100 : progress }}>
                    <span className="update-pct">{failed ? '!' : restarting ? '' : `${progress}%`}</span>
                </div>
                <h2 id="update-title" className="update-title">{title}</h2>
                <p id="update-detail" className="update-detail">{detail}</p>
                {!failed && !restarting &&
                    <div className="update-bar" aria-hidden="true"><div className="update-bar-fill" style={{ width: `${progress}%` }} /></div>}
                {failed && <button className="btn primary" onClick={onDismiss} autoFocus>Dismiss</button>}
            </div>
        </div>,
        document.body
    );
};

export default UpdateOverlay;
