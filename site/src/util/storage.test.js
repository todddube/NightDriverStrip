import { test, beforeEach } from 'node:test';
import assert from 'node:assert/strict';
import { loadPrefs, savePrefs, readText, writeText } from './storage.js';

// A minimal Web Storage stand-in; `broken` makes every call throw, like a blocked private window.
const makeStorage = () => {
    const data = new Map();
    const s = {
        broken: false,
        getItem(k) { if (s.broken) throw new Error('blocked'); return data.has(k) ? data.get(k) : null; },
        setItem(k, v) { if (s.broken) throw new Error('blocked'); data.set(k, String(v)); },
    };
    return s;
};

beforeEach(() => {
    globalThis.localStorage = makeStorage();
    globalThis.sessionStorage = makeStorage();
});

const defaults = { grid: true, sortBy: 'name', size: 3 };

test('returns a copy of the defaults when nothing is stored', () => {
    const prefs = loadPrefs('p', defaults);
    assert.deepEqual(prefs, defaults);
    assert.notEqual(prefs, defaults);
});

test('round-trips saved prefs', () => {
    savePrefs('p', { grid: false, sortBy: 'order', size: 5 });
    assert.deepEqual(loadPrefs('p', defaults), { grid: false, sortBy: 'order', size: 5 });
});

test('keeps only known keys whose stored type matches the default', () => {
    localStorage.setItem('p', JSON.stringify({ grid: 'yes', sortBy: 'order', size: null, extra: 1 }));
    assert.deepEqual(loadPrefs('p', defaults), { grid: true, sortBy: 'order', size: 3 });
});

test('falls back to the defaults for corrupt or non-object JSON', () => {
    for (const bad of ['{not json', '42', '"text"', 'null']) {
        localStorage.setItem('p', bad);
        assert.deepEqual(loadPrefs('p', defaults), defaults, bad);
    }
});

test('never throws when storage is unavailable', () => {
    localStorage.broken = true;
    assert.equal(readText('p'), null);
    assert.doesNotThrow(() => writeText('p', 'x'));
    assert.deepEqual(loadPrefs('p', defaults), defaults);
});

test('session storage is separate from local storage', () => {
    writeText('k', 'session', { session: true });
    assert.equal(readText('k', { session: true }), 'session');
    assert.equal(readText('k'), null);
});
