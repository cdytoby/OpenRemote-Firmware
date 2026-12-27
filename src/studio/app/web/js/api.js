/* Studio's own server. Each of these returns its JSON answer, and one with an
   "error" if there was none. */
async function request(path, options) {
  try {
    const response = await fetch(path, options);
    return await response.json();
  } catch (error) {
    return { error: 'Lost contact with Studio: ' + error.message };
  }
}

export function getJson(path) {
  return request(path);
}

export function postJson(path, payload = {}) {
  return request(path, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(payload),
  });
}

export function postFile(path, file) {
  return request(path, {
    method: 'POST',
    headers: { 'Content-Type': 'application/octet-stream' },
    body: file,
  });
}
