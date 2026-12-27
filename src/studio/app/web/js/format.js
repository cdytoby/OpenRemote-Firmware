export function formatBytes(count) {
  if (count >= 1048576) return (count / 1048576).toFixed(2) + ' MB';
  if (count >= 1024) return (count / 1024).toFixed(0) + ' KB';
  return count + ' B';
}

export function formatNumber(number) {
  return Number(number || 0).toLocaleString();
}
