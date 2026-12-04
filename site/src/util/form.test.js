import { test } from 'node:test';
import assert from 'node:assert/strict';
import { toForm } from './form.js';

test('skips undefined and null, keeps 0, false and empty strings', () => {
    const f = toForm({ a: undefined, b: null, c: 0, d: false, e: '' });
    assert.equal(f.toString(), 'c=0&d=false&e=');
});

test('arrays are JSON-encoded, not comma-joined', () => {
    assert.equal(toForm({ palette: [1, 2, 3] }).get('palette'), '[1,2,3]');
});

test('numbers and strings are passed through', () => {
    const f = toForm({ effectIndex: 7, name: 'Fire Log' });
    assert.equal(f.get('effectIndex'), '7');
    assert.equal(f.get('name'), 'Fire Log');
});
