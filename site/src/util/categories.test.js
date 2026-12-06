import { test } from 'node:test';
import assert from 'node:assert/strict';
import { getEffectCategory, getCategory, EFFECT_CATEGORIES } from './categories.js';

test('matches whole words by prefix, not arbitrary substrings', () => {
    assert.equal(getEffectCategory('Spring Fling'), 'other');   // "ring" must not match "Spring"
    assert.equal(getEffectCategory('String Theory'), 'other');
    assert.equal(getEffectCategory('Rings'), 'geo');
    assert.equal(getEffectCategory('Fireplace'), 'fire');
});

test('splits camelCase names into words', () => {
    assert.equal(getEffectCategory('Pong Clock Deluxe'), 'classic');   // "pong" is checked before "clock"
    assert.equal(getEffectCategory('RadialFire'), 'fire');
});

test('real effect names keep their categories', () => {
    assert.equal(getEffectCategory('Liquidflow'), 'particle');
    assert.equal(getEffectCategory('Colorball'), 'particle');   // "colorball" beats the generic "color"
    assert.equal(getEffectCategory('Clock'), 'info');
    assert.equal(getEffectCategory('Supernova'), 'space');
});

test('getCategory falls back to Other', () => {
    assert.equal(getCategory('nope').id, 'other');
});

test('the per-effect list wins over keywords', () => {
    assert.equal(getEffectCategory('GhostWave'), 'audio');      // keywords alone would say geo ("wave")
    assert.equal(getEffectCategory('PongClock'), 'info');
    assert.equal(getEffectCategory('Twister'), 'geo');          // keywords alone would say weather
    assert.equal(getEffectCategory('Tannenbaum'), 'seasonal');
    assert.equal(getEffectCategory('constructor'), 'other');    // only the list's own keys
});

test('every listed effect names a real category', () => {
    for (const [name, id] of Object.entries(EFFECT_CATEGORIES))
        assert.equal(getCategory(id).id, id, name);
});
