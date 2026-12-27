import { byId } from './dom.js';

/* onOpen maps a view's id to what to do each time it opens. */
export function initNavigation(onOpen) {
  document.querySelectorAll('.navBtn').forEach(button => button.addEventListener('click', () => {
    document.querySelectorAll('.navBtn,.view').forEach(element => element.classList.remove('active'));
    button.classList.add('active');
    byId(button.dataset.view).classList.add('active');
    onOpen[button.dataset.view]?.();
  }));
}
