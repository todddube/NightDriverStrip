import { test } from 'node:test';
import assert from 'node:assert/strict';
import { effectTarget } from './effectRef.js';

test('prefers the effect id over the index', () => {
    assert.deepEqual(effectTarget(42, 3), { effectId: 42 });
    assert.deepEqual(effectTarget(0, 3), { effectId: 0 });
});

test('falls back to the index for firmware without ids', () => {
    assert.deepEqual(effectTarget(undefined, 3), { effectIndex: 3 });
    assert.deepEqual(effectTarget(undefined, 0, 'currentEffectIndex'), { currentEffectIndex: 0 });
});

test('names nothing for device settings', () => {
    assert.equal(effectTarget(undefined, undefined), undefined);
});
