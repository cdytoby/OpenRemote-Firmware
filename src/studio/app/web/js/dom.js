export function byId(id) {
  return document.getElementById(id);
}

export function onClick(id, handler) {
  byId(id).addEventListener('click', () => handler());
}

/* A button that opens a hidden file input, and what to do with the chosen file. */
export function onFileChosen(buttonId, inputId, handler) {
  const input = byId(inputId);
  onClick(buttonId, () => input.click());
  input.addEventListener('change', () => {
    const file = input.files[0];
    input.value = '';
    if (file) handler(file);
  });
}

const ESCAPES = { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' };

export function escapeHtml(text) {
  return String(text ?? '').replace(/[&<>"]/g, character => ESCAPES[character]);
}
