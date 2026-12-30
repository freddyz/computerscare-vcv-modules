const version = document.currentScript.dataset.version;
document.querySelector("select").onchange = (event) =>
  location.assign("/" + event.target.value);
async function check() {
  try {
    const response = await fetch("/version");
    if (response.ok && version !== (await response.text()))
      return location.reload();
  } catch {
    // A save or server restart may briefly interrupt the request.
  }
  setTimeout(check, document.hidden ? 3000 : 700);
}
setTimeout(check, 700);

const panel = document.querySelector(".panel img");
if (panel) {
  function unavailable() {
    panel.replaceWith("Panel render failed. See the vcv docs terminal.");
  }
  panel.onerror = unavailable;
  if (panel.complete && !panel.naturalWidth) unavailable();
}
