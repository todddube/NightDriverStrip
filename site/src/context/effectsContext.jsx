import { createContext, useCallback, useContext, useEffect, useRef, useState } from "react";
import { wsPrefix } from "../espaddr";
import { getJson } from "../api/device";
import { StatsContext } from "./statsContext";

const EffectsContext = createContext(undefined);
const wsEndpoint   = `${wsPrefix}/effects`;
const POLL_MS      = 30000;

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

    const { effectsSocket } = useContext(StatsContext);
    const ws = useRef(null);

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

    // HTTP polling when not using WebSocket (30s interval, no immediate re-fetch on mount)
    useEffect(() => {
        if (effectsSocket) return;
        const ctrl = new AbortController();
        const id = setInterval(() => fetchEffects(ctrl.signal), POLL_MS);
        return () => { clearInterval(id); ctrl.abort(); };
    }, [effectsSocket, fetchEffects]);

    // Auto-advance (polling mode): re-fetch when the current effect should have rotated. At least
    // 1 s out, so a device reporting "0 ms left" can't cause a tight request loop.
    useEffect(() => {
        if (effectsSocket || pinnedEffect || remainingUntil === null) return;
        const id = setTimeout(() => fetchEffects(), Math.max(remainingUntil - Date.now() + 250, 1000));
        return () => clearTimeout(id);
    }, [remainingUntil, effectsSocket, pinnedEffect, fetchEffects]);

    // WebSocket for live effect updates
    useEffect(() => {
        if (!effectsSocket) return;
        let reconnectTimer = null;
        let intentionalClose = false;

        const connect = () => {
            const sock = new WebSocket(wsEndpoint);
            ws.current = sock;

            sock.onopen = () => {
                // Refresh full list when WebSocket connects (or reconnects)
                fetchEffects();
            };

            sock.onmessage = (event) => {
                try {
                    const u = JSON.parse(event.data);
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

            sock.onclose = () => {
                if (!intentionalClose) {
                    reconnectTimer = setTimeout(connect, 3000);
                }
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
            currentEffect, effects, error,
            sync: fetchEffects,
        }}>
            {children}
        </EffectsContext.Provider>
    );
};

export { EffectsContext, EffectsProvider };
