import './style.css';
import './edition.css';
import './life.css';
import './language.css';
import {korean, onLanguageChange, resolveLanguage, setLanguage, switchLanguage, t, type Locale} from './language';

const preference = 'seoul-driving.language';
const choice = document.querySelector<HTMLDialogElement>('#language-choice')!;
const toggle = document.querySelector<HTMLButtonElement>('#locale')!;
const url = new URL(location.href);
let saved: string | null = null;
try { saved = localStorage.getItem(preference) ?? localStorage.getItem('seoul-delivery.language'); } catch { /* Private browsing */ }

// Translate the original text nodes without replacing links, controls or event handlers.
// Game state takes ownership of dynamic labels when it replaces their initial text.
const walker = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT);
for (let node = walker.nextNode(); node; node = walker.nextNode()) {
  const original = node.textContent!;
  if (!original.trim() || choice.contains(node) || toggle.contains(node)) continue;
  const target = node;
  onLanguageChange(() => {
    if (target.isConnected) target.textContent = original.replace(/\S[\s\S]*\S|\S/, value => t(value.replace(/\s+/g, ' ')));
  });
}
document.querySelectorAll('[title], [aria-label]').forEach(el => {
  for (const key of ['title', 'aria-label']) {
    const original = el.getAttribute(key);
    if (original && el !== toggle) onLanguageChange(() => el.setAttribute(key, t(original)));
  }
});
onLanguageChange(() => {
  const lang = korean ? 'ko' : 'en';
  document.documentElement.lang = lang;
  document.title = korean ? '서울 드라이빙 게임 · Seoul Driving Game' : 'Seoul Driving Game · 서울 드라이빙 게임';
  toggle.textContent = korean ? 'English' : '한국어';
  toggle.lang = korean ? 'en' : 'ko';
  toggle.title = korean ? '영어로 전환' : 'Switch to Korean';
  try { localStorage.setItem(preference, lang); } catch { /* Continue without persistence. */ }
  const url = new URL(location.href);
  if (url.searchParams.has('lang') && url.searchParams.get('lang') !== lang) {
    url.searchParams.set('lang', lang);
    history.replaceState(history.state, '', url);
  }
});
toggle.onclick = switchLanguage;

function launch(locale: Locale) {
  setLanguage(locale);
  choice.remove();
  document.body.hidden = false;
  import('./main').catch(error => {
    document.getElementById('load-message')!.textContent = korean
      ? '게임을 불러오지 못했습니다. 새로고침해 주세요.'
      : 'Could not load the game. Please refresh the page.';
    console.error(error);
  });
}
const initial = resolveLanguage(url.searchParams.get('lang'), saved);
if (initial) {
  launch(initial);
} else {
  document.body.hidden = false;
  choice.oncancel = event => event.preventDefault();
  choice.querySelectorAll<HTMLButtonElement>('[data-locale]').forEach(button => {
    button.onclick = () => launch(button.dataset.locale as Locale);
  });
  choice.showModal();
}
