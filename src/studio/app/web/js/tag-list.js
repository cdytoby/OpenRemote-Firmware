import { escapeHtml } from './dom.js';

export function tagList(texts) {
  return texts.map(text => `<span class="tag">${escapeHtml(text)}</span>`).join('');
}
