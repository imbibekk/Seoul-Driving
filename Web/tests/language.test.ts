import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {cueLabel, resolveLanguage, setLanguage, switchLanguage, t} from '../src/language.ts';

test('language starts unset, honors a valid link and falls back to a valid preference', () => {
  assert.equal(resolveLanguage(null, null), undefined);
  assert.equal(resolveLanguage('bad', 'unknown'), undefined);
  assert.equal(resolveLanguage('ko', 'en'), 'ko');
  assert.equal(resolveLanguage('en', 'ko'), 'en');
  assert.equal(resolveLanguage(null, 'ko'), 'ko');
  assert.equal(resolveLanguage('bad', 'en'), 'en');
});

test('all 286 route pairs have Korean place names and retain their English IDs', () => {
  const {starts, ends, metres} = JSON.parse(readFileSync('public/trips/index.json','utf8'));
  const routes = Object.keys(metres);
  assert.equal(routes.length, 286);
  setLanguage('ko');
  for (const route of routes) {
    const [a,b] = route.split('-');
    assert.match(t(starts[a]), /[가-힣]/);
    assert.match(t(ends[b]), /[가-힣]/);
  }
  assert.equal(t('63 Building · 63빌딩'), '63빌딩');
  switchLanguage();
  assert.equal(t(starts[0]), 'Gwanghwamun');
  assert.equal(t(ends[11]), 'Yonsei Main Gate');
});

test('the display translates directions and traffic while preserving pilot state', () => {
  setLanguage('ko');
  assert.equal(cueLabel('Left in 80 m'), '80m 앞에서 좌회전');
  assert.equal(cueLabel('Right in 123 m'), '123m 앞에서 우회전');
  assert.equal(cueLabel('Red signal'), '적색 신호');
  assert.equal(cueLabel('Traffic ahead'), '전방 차량 주의');
  setLanguage('en');
  assert.equal(cueLabel('Left in 80 m'), 'Left in 80 m');
});
