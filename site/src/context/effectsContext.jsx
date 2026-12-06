import { createContext, useCallback, useContext, useEffect, useRef, useState } from "react";
import { wsPrefix } from "../espaddr";
import { getJson } from "../api/device";
import { StatsContext } from "./statsContext";
import { usePageVisible } from "../hook/usePageVisible";

const EffectsContext = createContext(undefined);
const wsEndpoint   = `${wsPrefix}/effects`;
const POLL_MS      = 30000;
const WS_FAILURES_BEFORE_POLLING = 3;      // consecutive failed connects before falling back to polling
const WS_MAX_BACKOFF_MS          = 30000;

const EffectsProvider = ({ children }) => {
    const [effects,           setEffects]           = useState([]);
    const [activeInterval,    setActiveInterval]    = useState(2 ** 32);
    const [pinnedEffect,      setPinnedEffect]      = useState(false);
    const [remainingInterval, setRemainingInterval] = useState(0);
    // Absolute time (Date.now() ms) the current effect ends, or null when it won't rotate. A fresh
    // value on every fetch, so timers re-arm even when the device reports the same remaining time.
    const [remainingUntil,    setRemainingUntil]    = useState(null);
    const [currentEffect,     setCurrentEffect]     = useState(0);
    const [error,             setError]             = useState(null);   // last failure talking to the device
    // A firmware upload in progress, pushed by the device on /ws/effects: { progress, restarting } while it
    // runs, { error } if it failed, null otherwise. The device pauses its effects meanwhile.
    const [deviceUpdate,      setDeviceUpdate]      = useState(null);
    const updateRef = useRef(null);
    const setUpdate = u => { updateRef.current = u; setDeviceUpdate(u); };

    // Dev server only: ?simulateUpdate (or ?simulateUpdate=fail) plays a fake upload, so the overlay can
    // be checked without flashing the board.
    useEffect(() => {
        if (!import.meta.env.DEV) return;
        const mode = new URLSearchParams(window.location.search).get('simulateUpdate');
        if (mode === null) return;
        let p = 0;
        setUpdate({ progress: 0 });
        const id = setInterval(() => {
            p += 2;
            if (mode === 'fail' && p >= 40) { clearInterval(id); setUpdate({ error: 'Update failed; the device kept its current firmware' }); return; }
            if (p <= 100) { setUpdate({ progress: p }); return; }
            if (p === 102) { setUpdate({ progress: 100, restarting: true }); return; }
            if (p >= 110) { clearInterval(id); setUpdate(null); }
        }, 400);
        return () => clearInterval(id);
    }, []);

    const { effectsSocket } = useContext(StatsContext);
    const ws = useRef(null);
    const visible = usePageVisible();
    // The WebSocket kept failing: poll instead (and keep retrying the socket in the background)
    const [socketDown, setSocketDown] = useState(false);
    const usePolling = !effectsSocket || socketDown;

    // Stable fetch function — no dependencies, never gets aborted by state changes
    const fetchEffects = useCallback(async (signal) => {
        try {
            const data = await getJson("/effects", undefined, signal && { signal });
            setCurrentEffect(data.currentEffect);
            setRemainingInterval(data.millisecondsRemaining ?? 0);
            setRemainingUntil(data.eternalInterval ? null : Date.now() + (data.millisecondsRemaining ?? 0));
            setActiveInterval(data.effectInterval ?? 2 ** 32);
            setEffects(data.Effects ?? []);
            setPinnedEffect(data.eternalInterval ?? false);
            setError(null);
        } catch (err) {
            if (err.name !== 'AbortError') setError(err.message);
        }
    }, []);

    // Always fetch effects on mount to populate the initial list
    useEffect(() => {
        fetchEffects();
    }, [fetchEffects]);

    // HTTP polling when the WebSocket isn't available or keeps failing (30s interval), paused
    // while the tab is hidden; catches up immediately when it becomes visible again.
    useEffect(() => {
        if (!usePolling || !visible) return;
        const ctrl = new AbortController();
        fetchEffects(ctrl.signal);
        const id = setInterval(() => fetchEffects(ctrl.signal), POLL_MS);
        return () => { clearInterval(id); ctrl.abort(); };
    }, [usePolling, visible, fetchEffects]);

    // Auto-advance (polling mode): re-fetch when the current effect should have rotated. At least
    // 1 s out, so a device reporting "0 ms left" can't cause a tight request loop.
    useEffect(() => {
        if (!usePolling || !visible || pinnedEffect || remainingUntil === null) return;
        const id = setTimeout(() => fetchEffects(), Math.max(remainingUntil - Date.now() + 250, 1000));
        return () => clearTimeout(id);
    }, [remainingUntil, usePolling, visible, pinnedEffect, fetchEffects]);

    // WebSocket for live effect updates
    useEffect(() => {
        if (!effectsSocket) return;
        let reconnectTimer = null;
        let intentionalClose = false;
        let failures = 0;

        const connect = () => {
            const sock = new WebSocket(wsEndpoint);
            ws.current = sock;
            let opened = false;

            sock.onopen = () => {
                opened = true;
                failures = 0;
                setSocketDown(false);
                // Back after an update's reboot (or the upload stopped while we were away)
                if (updateRef.current) setUpdate(null);
                // Refresh full list when WebSocket connects (or reconnects)
                fetchEffects();
            };

            sock.onmessage = (event) => {
                try {
                    const u = JSON.parse(event.data);
                    if (u.update) {
                        if (u.update.error) {
                            setUpdate({ error: u.update.error });
                            setTimeout(() => { if (updateRef.current?.error) setUpdate(null); }, 10000);
                        } else if (u.update.active) {
                            setUpdate({ progress: u.update.progress ?? 0 });
                        } else {
                            setUpdate(null);
                        }
                    }
                    if (u.currentEffectIndex !== undefined) setCurrentEffect(u.currentEffectIndex);
                    if (u.interval !== undefined) {
                        setActiveInterval(u.interval);
                        setPinnedEffect(u.interval === 0);
                    }
                    // These messages carry no remaining time (and another tab may have made the
                    // change), so re-fetch to re-sync the countdown. Without this it could freeze.
                    if (u.effectListDirty || u.currentEffectIndex !== undefined || u.interval !== undefined)
                        fetchEffects();
                    if (u.effectsEnabledState) {
                        u.effectsEnabledState.forEach(({ index, ...patch }) => {
                            setEffects(old => {
                                const cp = [...old];
                                if (cp[index]) cp[index] = { ...cp[index], ...patch };
                                return cp;
                            });
                        });
                    }
                } catch (err) {
                    console.warn('Ignoring malformed effects message', err);
                }
            };

            // Reconnect with backoff (3 s doubling to 30 s). After a few failed connects, fall back
            // to polling and report it, instead of silently showing stale state forever.
            sock.onclose = () => {
                if (intentionalClose) return;
                // The device reboots into the new firmware at the end of an upload
                if (updateRef.current && !updateRef.current.error)
                    setUpdate({ ...updateRef.current, restarting: true });
                if (!opened) failures++;
                if (failures === WS_FAILURES_BEFORE_POLLING) {
                    // Polling takes over; its fetches report through `error` if the device is unreachable
                    console.warn('Effects WebSocket keeps failing; falling back to polling');
                    setSocketDown(true);
                }
                const delay = Math.min(3000 * 2 ** Math.max(failures - 1, 0), WS_MAX_BACKOFF_MS);
                reconnectTimer = setTimeout(connect, delay);
            };

            sock.onerror = () => sock.close();
        };

        connect();

        return () => {
            intentionalClose = true;
            clearTimeout(reconnectTimer);
            if (ws.current && ws.current.readyState !== WebSocket.CLOSED) {
                ws.current.close();
            }
        };
    }, [effectsSocket, fetchEffects]);

    return (
        <EffectsContext.Provider value={{
            activeInterval, remainingInterval, remainingUntil, pinnedEffect,
            currentEffect, effects, error, deviceUpdate,
            clearDeviceUpdate: () => setUpdate(null),
            sync: fetchEffects,
        }}>
            {children}
        </EffectsContext.Provider>
    );
};

export { EffectsContext, EffectsProvider };
