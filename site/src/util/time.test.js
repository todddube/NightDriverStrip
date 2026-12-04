import { test } from 'node:test';
import assert from 'node:assert/strict';
import { msToTimeDisp } from './time.js';

test('seconds only', () => {
    assert.equal(msToTimeDisp(0), '00s');
    assert.equal(msToTimeDisp(5_000), '05s');
    assert.equal(msToTimeDisp(59_999), '59s');
});

test('minutes are pluralized by their own value', () => {
    assert.equal(msToTimeDisp(60_000), '1min');
    assert.equal(msToTimeDisp(61_000), '1min 01s');
    assert.equal(msToTimeDisp(120_000), '2mins');
});

test('hours drop zero minutes and use minutes within the hour', () => {
    assert.equal(msToTimeDisp(3_600_000), '1hr');
    assert.equal(msToTimeDisp(3_660_000), '1hr 1min');
    assert.equal(msToTimeDisp(7_325_000), '2hrs 2mins 05s');
});

test('negative and sub-second values', () => {
    assert.equal(msToTimeDisp(-500), '00s');
    assert.equal(msToTimeDisp(250, true), '250ms');
});
