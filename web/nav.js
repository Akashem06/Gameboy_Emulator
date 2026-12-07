/************************************************************************************************
 * @file   nav.js
 *
 * @brief  Site nav behaviour ported from akashem06.github.io theme.js, theme toggle and scroll shadow
 *
 * @date   2026-12-07
 * @author Aryan Kashem
 ************************************************************************************************/

(function () {
  'use strict';

  const root = document.documentElement;
  const button = document.getElementById('theme-toggle');
  const meta = document.getElementById('meta-theme-color');
  const header = document.querySelector('.site-header');

  function applyTheme(mode) {
    root.setAttribute('data-theme', mode);
    if (meta) {
      meta.content = mode === 'dark' ? '#0f1115' : '#f7f2e9';
    }
    button.setAttribute('aria-label', mode === 'dark' ? 'Switch to light theme' : 'Switch to dark theme');
  }

  function savedTheme() {
    try {
      return localStorage.getItem('theme');
    } catch {
      return null;
    }
  }

  applyTheme(root.getAttribute('data-theme') === 'dark' ? 'dark' : 'light');

  button.addEventListener('click', () => {
    const next = root.getAttribute('data-theme') === 'dark' ? 'light' : 'dark';
    try {
      localStorage.setItem('theme', next);
    } catch {
      /* Private mode, the choice lasts for this page only */
    }
    applyTheme(next);
  });

  /* Follow the OS only until the visitor picks a theme */
  matchMedia('(prefers-color-scheme: dark)').addEventListener('change', (e) => {
    if (!savedTheme()) {
      applyTheme(e.matches ? 'dark' : 'light');
    }
  });

  const onScroll = () => header.classList.toggle('is-scrolled', window.scrollY > 4);
  onScroll();
  addEventListener('scroll', onScroll, { passive: true });
})();
