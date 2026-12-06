import { useState, useCallback, useContext, useEffect } from 'react';
import Icon from '../Icon';
import { EffectsContext } from '../../context/effectsContext';
import { StatsContext } from '../../context/statsContext';
import StatsPanel from './statistics/stats';
import DesignerPanel from './designer/designer';
import ConfigDialog from './config/configDialog';
import PreviewDialog from './designer/colordata/previewDialog';
import NotificationPanel from './notifications/notifications';
import SplashScreen from './splash/SplashScreen';
import DevBanner from './DevBanner';
import { post } from '../../api/device';
import { usePersistedPrefs } from '../../hook/usePersistedPrefs';
import { readText, writeText } from '../../util/storage';
import { applyTheme, getThemePref, saveThemePref, nextThemePref, resolveTheme, onSystemThemeChange } from '../../util/theme';

const PREVIEW_MAX_MS = 5 * 60 * 1000;

const THEME_UI = {
    system: { icon: 'brightness_auto', label: 'System theme' },
    light:  { icon: 'light_mode',      label: 'Light mode'   },
    dark:   { icon: 'dark_mode',       label: 'Dark mode'    },
};

const MainApp = ({ onSwitchToLite }) => {
    const [themePref, setThemePref] = useState(getThemePref);
    const [, setSystemTick] = useState(0);   // re-render when the OS theme flips
    const [drawer,   setDrawer]   = useState(false);
    const [layout, setLayout] = usePersistedPrefs('config', { stats: true, designer: true });
    const showStats  = layout.stats;
    const showDesign = layout.designer;
    const [settings, setSettings] = useState(false);
    const [preview,  setPreview]  = useState(false);
    const [devCtrl,  setDevCtrl]  = useState(null); // anchor element
    const [notifications, setNotifications] = useState([]);
    const [showSplash, setShowSplash] = useState(() => !readText('splashSeen', { session: true }));
    const dismissSplash = useCallback(() => {
        writeText('splashSeen', '1', { session: true });
        setShowSplash(false);
    }, []);

    const { sync, error: effectsError, deviceUpdate } = useContext(EffectsContext);
    const { framesSocket, buildInfo, flashVersion, error: statsError } = useContext(StatsContext);
    const deviceError = statsError ?? effectsError;

    // In 'system' mode, follow OS light/dark changes live.
    useEffect(() => {
        applyTheme(themePref);
        if (themePref !== 'system') return undefined;
        return onSystemThemeChange(() => {
            applyTheme('system');
            setSystemTick(t => t + 1);
        });
    }, [themePref]);

    // The live preview streams every frame from the device (~40 points of core-0 CPU), so
    // close it after a while and whenever the tab is hidden.
    useEffect(() => {
        if (!preview) return undefined;
        const timer = setTimeout(() => setPreview(false), PREVIEW_MAX_MS);
        const onHide = () => { if (document.hidden) setPreview(false); };
        document.addEventListener('visibilitychange', onHide);
        return () => { clearTimeout(timer); document.removeEventListener('visibilitychange', onHide); };
    }, [preview]);

    const cycleTheme = () => {
        const next = nextThemePref(themePref);
        saveThemePref(next);
        applyTheme(next);
        setThemePref(next);
    };
    const themeUi    = THEME_UI[themePref];
    const themeTitle = `${themeUi.label}${themePref === 'system' ? ` (${resolveTheme('system')})` : ''}. Click for ${THEME_UI[nextThemePref(themePref)].label.toLowerCase()}`;

    const addNotification = (level, type, target, notification) => {
        // Builds a new group object: pushing onto the existing one mutated state in place
        setNotifications(prev => {
            const existing = prev.find(n => n.level === level && n.type === type && n.target === target);
            const group = {
                level, type, target,
                notifications: [...(existing?.notifications ?? []), { date: new Date(), notification }],
            };
            return [...prev.filter(n => n !== existing), group];
        });
    };

    const resetDevice = params =>
        post('/reset', params).catch(e => addNotification('Error', 'reset', '/reset', e));

    const navItems = [
        { label: 'Home',       icon: 'home',        active: showDesign,  toggle: () => setLayout('designer', v => !v) },
        { label: 'Statistics', icon: 'area_chart',  active: showStats,   toggle: () => setLayout('stats', v => !v) },
    ];

    return (
        <>
            {showSplash && <SplashScreen onDismiss={dismissSplash} />}
            {/* App bar */}
            <header className={`appbar${drawer ? ' open' : ''}`}>
                <button className="icon-btn" onClick={() => setDrawer(d => !d)} aria-label="toggle drawer">
                    <Icon name={drawer ? 'chevron_left' : 'menu'} />
                </button>
                <span className="appbar-title-group">
                    <span className="appbar-title">NightDriverStrip</span>
                    {buildInfo && <span className="appbar-build">{flashVersion ? `${flashVersion} · ${buildInfo}` : buildInfo}</span>}
                </span>
                {notifications.length > 0 &&
                    <NotificationPanel notifications={notifications} clearNotifications={() => setNotifications([])} />
                }
            </header>

            {/* Side drawer */}
            {/* Phones only (CSS): tapping outside the open drawer closes it */}
            {drawer && <div className="drawer-scrim" onClick={() => setDrawer(false)} aria-hidden="true" />}
            <nav className={`drawer${drawer ? '' : ' closed'}`}>
                <div className="drawer-header">
                    <div className="flex-grow" />
                    <button className="icon-btn" onClick={() => setDrawer(false)}>
                        <Icon name="chevron_left" />
                    </button>
                </div>
                <hr className="divider" />
                <ul className="drawer-nav">
                    {navItems.map(item => (
                        <li key={item.icon} className="drawer-nav-item">
                            <button
                                className={`icon-btn${item.active ? ' active' : ''}`}
                                onClick={item.toggle}
                                title={item.label}
                            >
                                <Icon name={item.icon} />
                            </button>
                            <span className="nav-label" style={{fontSize:'13px'}}>{item.label}</span>
                        </li>
                    ))}
                    <li className="drawer-nav-item">
                        <button className="icon-btn" onClick={() => setSettings(s => !s)} title="Settings">
                            <Icon name="settings" />
                        </button>
                        <span className="nav-label" style={{fontSize:'13px'}}>Settings</span>
                    </li>
                    <li className="drawer-nav-item">
                        <button
                            className="icon-btn"
                            disabled={!framesSocket}
                            onClick={() => setPreview(p => !p)}
                            title="Preview frames"
                        >
                            <Icon name="smart_display" />
                        </button>
                        <span className="nav-label" style={{fontSize:'13px'}}>Preview</span>
                    </li>
                    <li className="drawer-nav-item">
                        <button className="icon-btn" onClick={onSwitchToLite} title="Switch to lite mode">
                            <Icon name="speed" />
                        </button>
                        <span className="nav-label" style={{fontSize:'13px'}}>Lite mode</span>
                    </li>
                    <li className="drawer-nav-item" onClick={e => setDevCtrl(devCtrl ? null : e.currentTarget)}>
                        <button className="icon-btn" title="Device control">
                            <Icon name="power" />
                        </button>
                        <span className="nav-label" style={{fontSize:'13px'}}>Device Control</span>
                    </li>
                </ul>

                {/* Theme toggle, pinned to the bottom so it's reachable when the drawer is collapsed */}
                <div className="drawer-footer">
                    <hr className="divider" />
                    <div className="drawer-nav-item" onClick={cycleTheme}>
                        <button className="icon-btn" title={themeTitle} aria-label={themeTitle}>
                            <Icon name={themeUi.icon} />
                        </button>
                        <span className="nav-label" style={{fontSize:'13px'}}>
                            {themeUi.label}
                            {themePref === 'system' && <span className="nav-sublabel"> · {resolveTheme('system')}</span>}
                        </span>
                    </div>
                </div>
            </nav>

            {/* Main content */}
            <main className={`main-content${drawer ? ' open' : ''}`}>
                {deviceUpdate && <UpdateBanner update={deviceUpdate} />}
                {deviceError && !deviceUpdate && <div className="device-error" role="status">Can't reach the device — retrying. ({deviceError})</div>}
                <DevBanner />
                <StatsPanel  open={showStats} />
                <DesignerPanel open={showDesign} addNotification={addNotification} />
            </main>

            {/* Device control menu */}
            {devCtrl && (
                <>
                    <div style={{position:'fixed',inset:0,zIndex:1399}} onClick={() => setDevCtrl(null)} />
                    <div className="dev-ctrl" style={{top: devCtrl.getBoundingClientRect().bottom + 4, left: devCtrl.getBoundingClientRect().left}}>
                        <button className="btn" onClick={() => {
                            resetDevice({board:1});
                            setDevCtrl(null);
                        }}>Reboot Device</button>
                        <button className="btn" onClick={() => {
                            setDevCtrl(null);
                            if (window.confirm('Erase device settings (hostname, location, time zone, API key, brightness, ...) and reboot?')) resetDevice({board:1, deviceConfig:1});
                        }}>Reset Device Config</button>
                        <button className="btn" onClick={() => {
                            setDevCtrl(null);
                            if (window.confirm('Erase effect order, enabled state and per-effect settings, and reboot?')) resetDevice({board:1, effectsConfig:1});
                        }}>Reset Effect Settings</button>
                    </div>
                </>
            )}

            {settings && <ConfigDialog heading="Device Settings" open={settings} setOpen={setSettings} saveCallback={sync} />}
            {preview  && <PreviewDialog open={preview} onClose={() => setPreview(false)} />}
        </>
    );
};

// Firmware upload in progress (pushed by the device). Effects on the panel are paused meanwhile.
const UpdateBanner = ({ update }) => {
    if (update.error)
        return <div className="update-banner update-banner--error" role="alert">{update.error}</div>;
    const text = update.restarting || update.progress >= 100
        ? 'Firmware updated. The device is restarting…'
        : `Updating firmware… ${update.progress}%. Effects are paused until it finishes.`;
    return (
        <div className="update-banner" role="status" aria-live="polite">
            <span>{text}</span>
            <div className="update-bar"><div className="update-bar-fill" style={{ width: `${update.progress ?? 100}%` }} /></div>
        </div>
    );
};

export default MainApp;
