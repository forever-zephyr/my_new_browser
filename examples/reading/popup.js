const manifest = chrome.runtime.getManifest();
document.getElementById("version").textContent = manifest.name + " · v" + manifest.version;
