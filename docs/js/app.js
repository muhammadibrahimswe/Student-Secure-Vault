// ============================================================
// app.js — Beginner-friendly frontend controller for Vault
// Communicates with the C++ backend via clean fetch() API calls.
// ============================================================

let selectedFile = null;
let activeShareFile = null;
let lastSharedOriginalName = null;
let actionFxTimer = null;

// ── Reusable Animated SVG Icon Library ──────────────────────
const ACTION_SVGS = {
  unlock: `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
    <rect class="svg-draw" x="4" y="11" width="16" height="10" rx="2.5"></rect>
    <path class="svg-draw" d="M8 11V7a4 4 0 0 1 7.6-1.7" stroke-linecap="round"></path>
  </svg>`,
  encrypt: `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
    <path class="svg-draw" d="M12 3l7 3v5c0 4.5-3 8.2-7 10-4-1.8-7-5.5-7-10V6l7-3z"></path>
    <path class="svg-draw" d="M9.5 12.2l1.8 1.8 3.5-3.6" stroke-linecap="round" stroke-linejoin="round"></path>
  </svg>`,
  decrypt: `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
    <path class="svg-draw" d="M2 12s3.5-7 10-7 10 7 10 7-3.5 7-10 7-10-7-10-7z"></path>
    <circle class="svg-pulse-dot" cx="12" cy="12" r="3"></circle>
  </svg>`,
  share: `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
    <circle class="svg-pulse-dot" cx="18" cy="5" r="2.8"></circle>
    <circle class="svg-pulse-dot" cx="6" cy="12" r="2.8"></circle>
    <circle class="svg-pulse-dot" cx="18" cy="19" r="2.8"></circle>
    <path class="svg-draw" d="M8.6 13.5l6.8 4M15.4 6.5l-6.8 4"></path>
  </svg>`,
  export: `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
    <path class="svg-float" d="M12 4v11m0 0-4-4m4 4 4-4" stroke-linecap="round" stroke-linejoin="round"></path>
    <path class="svg-draw" d="M4 17v2a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2v-2" stroke-linecap="round"></path>
  </svg>`,
  reencrypt: `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
    <path class="svg-orbit" d="M21 12a9 9 0 0 0-15.5-6.3M3 12a9 9 0 0 0 15.5 6.3" stroke-linecap="round"></path>
    <rect x="8.5" y="10.5" width="7" height="5.5" rx="1.4"></rect>
  </svg>`,
  delete: `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
    <path class="svg-draw" d="M3 6h18M8 6V4h8v2M6 6l1 14h10l1-14" stroke-linecap="round" stroke-linejoin="round"></path>
  </svg>`,
  lock: `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
    <rect class="svg-draw" x="4" y="11" width="16" height="10" rx="2.5"></rect>
    <path class="svg-draw" d="M8 11V7a4 4 0 0 1 8 0v4" stroke-linecap="round"></path>
  </svg>`,
};

function getFileTypeIconSvg(typeGroup) {
  if (typeGroup === "Images") {
    return `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8">
      <rect x="3" y="4" width="18" height="16" rx="2"></rect>
      <circle cx="8.5" cy="9.5" r="1.5"></circle>
      <path d="M21 16l-5-5-6 6-3-3-4 4"></path>
    </svg>`;
  }
  if (typeGroup === "Video") {
    return `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8">
      <rect x="2" y="5" width="14" height="14" rx="2"></rect>
      <path d="M16 10l6-3v10l-6-3z"></path>
    </svg>`;
  }
  if (typeGroup === "Audio") {
    return `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8">
      <path d="M9 18V6l11-2v12"></path>
      <circle cx="6.5" cy="18" r="2.5"></circle>
      <circle cx="17.5" cy="16" r="2.5"></circle>
    </svg>`;
  }
  if (typeGroup === "Archives") {
    return `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8">
      <rect x="3" y="4" width="18" height="5" rx="1"></rect>
      <path d="M5 9v10a1 1 0 0 0 1 1h12a1 1 0 0 0 1-1V9"></path>
      <path d="M10 13h4"></path>
    </svg>`;
  }
  if (typeGroup === "Spreadsheets") {
    return `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8">
      <rect x="3" y="3" width="18" height="18" rx="2"></rect>
      <path d="M3 9h18M9 9v12"></path>
    </svg>`;
  }
  return `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8">
    <path d="M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8z"></path>
    <path d="M14 2v6h6M8 13h8M8 17h6"></path>
  </svg>`;
}

// ── Impactful SVG Action HUD ────────────────────────────────
function triggerActionFx(kind, title, subtitle = "", tone = "accent") {
  const fx = document.getElementById("action-fx");
  const iconBox = document.getElementById("action-fx-icon");
  const titleEl = document.getElementById("action-fx-title");
  const subEl = document.getElementById("action-fx-sub");

  if (actionFxTimer) clearTimeout(actionFxTimer);
  fx.classList.remove("is-hidden", "is-success", "is-danger");
  if (tone === "success") fx.classList.add("is-success");
  if (tone === "danger") fx.classList.add("is-danger");

  fx.style.animation = "none";
  void fx.offsetWidth;
  fx.style.animation = "";

  iconBox.innerHTML = ACTION_SVGS[kind] || ACTION_SVGS.encrypt;
  titleEl.textContent = title;
  subEl.textContent = subtitle;

  actionFxTimer = setTimeout(() => {
    fx.classList.add("is-hidden");
  }, 2500);
}

// ── Helper: Animated Toast Notification ─────────────────────
function showToast(message, isError = false) {
  const container = document.getElementById("toast-container");
  const toast = document.createElement("div");
  toast.className = `toast ${isError ? "toast--err" : "toast--ok"}`;

  const iconWrap = document.createElement("span");
  iconWrap.innerHTML = isError
    ? `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
         <circle cx="12" cy="12" r="9"></circle>
         <path class="svg-draw" d="M15 9l-6 6M9 9l6 6" stroke-linecap="round"></path>
       </svg>`
    : `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
         <circle cx="12" cy="12" r="9"></circle>
         <path class="svg-draw" d="M8.5 12.5l2.2 2.2 4.8-5" stroke-linecap="round" stroke-linejoin="round"></path>
       </svg>`;

  const msgSpan = document.createElement("span");
  msgSpan.textContent = message;

  toast.append(iconWrap, msgSpan);
  container.appendChild(toast);

  setTimeout(() => {
    toast.remove();
  }, 3600);
}

function formatBytes(bytes) {
  if (bytes >= 1048576) return `${(bytes / 1048576).toFixed(2)} MB`;
  if (bytes >= 1024) return `${(bytes / 1024).toFixed(1)} KB`;
  return `${bytes} B`;
}

async function apiJson(url, options = {}) {
  const response = await fetch(url, options);
  const data = await response.json();
  if (!response.ok || data.ok === false) {
    throw new Error(data.message || "Request failed");
  }
  return data;
}

function showConfirmModal(title, message, okLabel = "Proceed") {
  return new Promise((resolve) => {
    const modal = document.getElementById("confirm-modal");
    const titleEl = document.getElementById("confirm-title");
    const msgEl = document.getElementById("confirm-message");
    const okBtn = document.getElementById("confirm-ok-btn");
    const cancelBtn = document.getElementById("confirm-cancel-btn");
    const backdrop = document.getElementById("confirm-backdrop");

    titleEl.textContent = title;
    msgEl.textContent = message;
    okBtn.textContent = okLabel;
    modal.classList.remove("is-hidden");

    const cleanup = (result) => {
      modal.classList.add("is-hidden");
      okBtn.removeEventListener("click", onOk);
      cancelBtn.removeEventListener("click", onCancel);
      backdrop.removeEventListener("click", onCancel);
      resolve(result);
    };

    const onOk = () => cleanup(true);
    const onCancel = () => cleanup(false);

    okBtn.addEventListener("click", onOk);
    cancelBtn.addEventListener("click", onCancel);
    backdrop.addEventListener("click", onCancel);
  });
}

// ── Auth Screen Logic ───────────────────────────────────────
/*
function setupAuthTabs() {
  const tabBtns = document.querySelectorAll("[data-auth-tab]");
  const loginForm = document.getElementById("login-form");
  const regForm = document.getElementById("register-form");

  tabBtns.forEach((btn) => {
    btn.addEventListener("click", () => {
      tabBtns.forEach((b) => b.classList.remove("is-active"));
      btn.classList.add("is-active");

      const isLogin = btn.dataset.authTab === "login";
      loginForm.classList.toggle("is-hidden", !isLogin);
      regForm.classList.toggle("is-hidden", isLogin);
    });
  });

  loginForm.addEventListener("submit", async (e) => {
    e.preventDefault();
    const username = document.getElementById("login-username").value.trim();
    const password = document.getElementById("login-password").value;

    try {
      const data = await apiJson("/api/login", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ username, password }),
      });
      document.getElementById("login-password").value = "";
      showToast(data.message);
      triggerActionFx("unlock", "Vault Unlocked", "Argon2id key derived in memory", "success");
      const session = await apiJson("/api/session");
      enterDashboard(session);
    } catch (err) {
      showToast(err.message, true);
    }
  });

  regForm.addEventListener("submit", async (e) => {
    e.preventDefault();
    const username = document.getElementById("reg-username").value.trim();
    const fullName = document.getElementById("reg-fullname").value.trim();
    const password = document.getElementById("reg-password").value;
    const confirm = document.getElementById("reg-confirm").value;

    if (password !== confirm) {
      showToast("Passwords do not match.", true);
      return;
    }

    try {
      const data = await apiJson("/api/register", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ username, fullName, password }),
      });
      regForm.reset();
      showToast(data.message);
      triggerActionFx("encrypt", "Vault Created", "Unique Argon2id salt generated", "success");
      document.querySelector('[data-auth-tab="login"]').click();
    } catch (err) {
      showToast(err.message, true);
    }
  });
}
*/

// ── Sidebar Navigation (Dashboard & About) + Horizontal Dashboard Stage ─
function switchView(viewName) {
  closeShareMenu();
  document.querySelectorAll(".sidebar .nav-item").forEach((btn) => {
    btn.classList.toggle("is-active", btn.dataset.view === viewName);
  });
  document.getElementById("view-dashboard").classList.toggle("is-hidden", viewName !== "dashboard");
  document.getElementById("view-about").classList.toggle("is-hidden", viewName !== "about");

  if (viewName === "dashboard") loadStatistics();
}

function switchDashTab(tabName) {
  closeShareMenu();
  switchView("dashboard");

  document.querySelectorAll(".dash-tabs .dash-tab").forEach((btn) => {
    btn.classList.toggle("is-active", btn.dataset.dashTab === tabName);
  });

  document.querySelectorAll(".dash-stage .stage-pane").forEach((pane) => {
    const active = pane.id === `sub-${tabName}`;
    pane.classList.toggle("is-hidden", !active);
    if (active) {
      // Re-trigger smooth CSS entrance animation on every tab switch
      pane.style.animation = "none";
      void pane.offsetWidth;
      pane.style.animation = "";
    }
  });

  if (tabName === "files") loadFiles();
  if (tabName === "history") loadHistory();
  if (tabName === "categories") loadCategories();
}

function setupNavigation() {
  document.querySelectorAll(".sidebar .nav-item").forEach((btn) => {
    btn.addEventListener("click", () => switchView(btn.dataset.view));
  });

  document.querySelectorAll("[data-dash-tab]").forEach((btn) => {
    btn.addEventListener("click", () => switchDashTab(btn.dataset.dashTab));
  });

  document.getElementById("verify-integrity-btn").addEventListener("click", async () => {
    try {
      const res = await apiJson("/api/verify-integrity", { method: "POST" });
      showToast(res.message);
      triggerActionFx("encrypt", "Integrity Verified", `${res.verifiedCount} file(s) authentic`, "success");
    } catch (err) {
      showToast(err.message, true);
    }
  });

  document.getElementById("logout-btn").addEventListener("click", async () => {
    closeShareMenu();
    await fetch("/api/logout", { method: "POST" });
    document.getElementById("dashboard-view").classList.add("is-hidden");
    document.getElementById("auth-view").classList.remove("is-hidden");
    showToast("Vault locked and encryption keys cleared.");
    triggerActionFx("lock", "Vault Locked", "Keys wiped from RAM");
  });
}

// ── Enter Dashboard After Login ─────────────────────────────
async function enterDashboard(user) {
  document.getElementById("auth-view").classList.add("is-hidden");
  document.getElementById("dashboard-view").classList.remove("is-hidden");

  document.getElementById("user-greeting").textContent = user.fullName || user.username;
  document.getElementById("user-handle").textContent = `@${user.username}`;
  document.getElementById("about-active-user").textContent = `${user.fullName} (@${user.username})`;
  document.getElementById("about-reg-date").textContent = user.registrationDate || "Active";

  switchDashTab("files");
  await Promise.all([
    loadSupportedTypes(),
    loadCategories(),
    loadStatistics(),
    loadFiles(),
  ]);
}

// ── Statistics Cards ────────────────────────────────────────
async function loadStatistics() {
  try {
    const stats = await apiJson("/api/statistics");
    document.getElementById("stat-files").textContent = stats.totalFiles;
    document.getElementById("stat-size").textContent = formatBytes(stats.totalStorageBytes);
    document.getElementById("stat-top-cat").textContent = stats.mostUsedCategory;
    document.getElementById("stat-cat-count").textContent = stats.categoryCount;
  } catch (err) {
    showToast(err.message, true);
  }
}

// ── Supported File Types ────────────────────────────────────
async function loadSupportedTypes() {
  try {
    const data = await apiJson("/api/supported-types");
    const list = document.getElementById("supported-types-list");
    list.innerHTML = "";

    data.groups.forEach((group) => {
      const item = document.createElement("div");
      item.className = "supported-group";

      const name = document.createElement("span");
      name.className = "supported-group__name";
      name.textContent = group.category;

      const exts = document.createElement("span");
      exts.className = "supported-group__exts";
      exts.textContent = group.extensions.join(", ");

      item.append(name, exts);
      list.appendChild(item);
    });
  } catch (err) {
    showToast(err.message, true);
  }
}

// ── Vault Files Table & Actions (View, Share, Delete) ───────
async function loadFiles(searchBy = "", query = "") {
  closeShareMenu();
  try {
    const url = query
      ? `/api/files/search?by=${encodeURIComponent(searchBy)}&q=${encodeURIComponent(query)}`
      : "/api/files";
    const data = await apiJson(url);

    const tbody = document.getElementById("files-tbody");
    const empty = document.getElementById("files-empty");
    const table = document.getElementById("files-table");
    tbody.innerHTML = "";

    if (data.files.length === 0) {
      empty.classList.remove("is-hidden");
      table.classList.add("is-hidden");
      return;
    }

    empty.classList.add("is-hidden");
    table.classList.remove("is-hidden");

    data.files.forEach((file, index) => {
      const tr = document.createElement("tr");
      tr.style.animationDelay = `${Math.min(index * 30, 240)}ms`;

      const nameTd = document.createElement("td");
      const fileCell = document.createElement("span");
      fileCell.className = "file-cell";
      fileCell.innerHTML = getFileTypeIconSvg(file.typeGroup);
      const nameSpan = document.createElement("span");
      nameSpan.textContent = file.originalName;
      fileCell.appendChild(nameSpan);
      nameTd.appendChild(fileCell);

      const typeTd = document.createElement("td");
      const badge = document.createElement("span");
      badge.className = "badge";
      badge.textContent = file.typeGroup;
      typeTd.appendChild(badge);

      const catTd = document.createElement("td");
      catTd.textContent = file.category;

      const dateTd = document.createElement("td");
      dateTd.textContent = file.uploadDate;

      const sizeTd = document.createElement("td");
      sizeTd.textContent = formatBytes(file.fileSize);

      const actTd = document.createElement("td");
      actTd.className = "row-actions";

      const viewBtn = makeActionBtn(
        "View",
        "btn--primary",
        () => openPreview(file.id),
        `<svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
           <path d="M2 12s3.5-7 10-7 10 7 10 7-3.5 7-10 7-10-7-10-7z"></path>
           <circle cx="12" cy="12" r="3"></circle>
         </svg>`
      );

      const shareBtn = makeActionBtn(
        "Share ▾",
        "btn--ghost",
        (e) => {
          e.stopPropagation();
          openShareMenu(file, e.currentTarget);
        },
        `<svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
           <circle cx="18" cy="5" r="3"></circle>
           <circle cx="6" cy="12" r="3"></circle>
           <circle cx="18" cy="19" r="3"></circle>
           <path d="M8.6 13.5l6.8 4M15.4 6.5l-6.8 4"></path>
         </svg>`
      );

      const delBtn = makeActionBtn(
        "Delete",
        "btn--danger",
        () => deleteFile(file),
        `<svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
           <path d="M3 6h18M8 6V4h8v2M6 6l1 14h10l1-14"></path>
         </svg>`
      );

      actTd.append(viewBtn, shareBtn, delBtn);
      tr.append(nameTd, typeTd, catTd, dateTd, sizeTd, actTd);
      tbody.appendChild(tr);
    });
  } catch (err) {
    showToast(err.message, true);
  }
}

function makeActionBtn(label, styleClass, onClick, iconSvg = "") {
  const btn = document.createElement("button");
  btn.type = "button";
  btn.className = `btn btn--sm ${styleClass}`;
  if (iconSvg) btn.innerHTML = iconSvg;
  const span = document.createElement("span");
  span.textContent = label;
  btn.appendChild(span);
  btn.addEventListener("click", onClick);
  return btn;
}

// ── Dynamic Animated Share Dropdown & Share-App Modal ───────
function closeShareMenu() {
  document.getElementById("share-dropdown").classList.add("is-hidden");
  activeShareFile = null;
}

function openShareMenu(file, anchorBtn) {
  const menu = document.getElementById("share-dropdown");
  if (!menu.classList.contains("is-hidden") && activeShareFile && activeShareFile.id === file.id) {
    closeShareMenu();
    return;
  }

  activeShareFile = file;
  const rect = anchorBtn.getBoundingClientRect();

  menu.classList.remove("is-hidden");
  menu.style.animation = "none";
  void menu.offsetWidth;
  menu.style.animation = "";

  const menuWidth = menu.offsetWidth || 250;
  const left = Math.max(12, Math.min(rect.right - menuWidth, window.innerWidth - menuWidth - 12));
  const top = Math.min(rect.bottom + 6, window.innerHeight - menu.offsetHeight - 12);
  menu.style.left = `${left}px`;
  menu.style.top = `${top}px`;
}

function setupShareDropdown() {
  document.addEventListener("click", (e) => {
    const menu = document.getElementById("share-dropdown");
    if (!menu.classList.contains("is-hidden") && !menu.contains(e.target)) {
      closeShareMenu();
    }
  });

  document.getElementById("share-app-btn").addEventListener("click", async () => {
    const file = activeShareFile;
    closeShareMenu();
    if (!file) return;
    await shareFileWithApp(file);
  });

  document.getElementById("share-export-btn").addEventListener("click", () => {
    const file = activeShareFile;
    closeShareMenu();
    if (!file) return;
    exportFile(file);
  });

  // Share modal controls
  const closeShareModal = () => {
    document.getElementById("share-modal").classList.add("is-hidden");
  };
  document.getElementById("share-close-btn").addEventListener("click", closeShareModal);
  document.getElementById("share-backdrop").addEventListener("click", closeShareModal);

  document.getElementById("share-reveal-btn").addEventListener("click", async () => {
    if (!lastSharedOriginalName) return;
    try {
      const data = await apiJson("/api/files/share-reveal", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ originalName: lastSharedOriginalName }),
      });
      showToast(data.message);
    } catch (err) {
      showToast(err.message, true);
    }
  });
}

// Works for ALL 41 file types without browser Web Share "Permission denied"
async function shareFileWithApp(file) {
  try {
    const data = await apiJson("/api/files/share-app", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ id: file.id }),
    });

    lastSharedOriginalName = data.originalName || file.originalName;
    document.getElementById("share-file-name").textContent = lastSharedOriginalName;
    document.getElementById("share-status-msg").textContent = data.message;
    document.getElementById("share-modal").classList.remove("is-hidden");

    triggerActionFx("share", "Ready to Share", `${lastSharedOriginalName} copied for any app`, "success");
    showToast(data.message);
  } catch (err) {
    showToast(err.message || "Could not prepare file for sharing.", true);
  }
}

function exportFile(file) {
  window.location.href = `/api/files/raw?id=${encodeURIComponent(file.id)}&download=1`;
  triggerActionFx("export", "File Exported", `${file.originalName} downloaded cleanly`, "success");
  showToast(`Exporting "${file.originalName}" (vault copy stays encrypted).`);
}

function setupSearch() {
  const searchBy = document.getElementById("search-by");
  const searchInput = document.getElementById("search-query");
  const clearBtn = document.getElementById("search-clear-btn");

  const runSearch = () => loadFiles(searchBy.value, searchInput.value.trim());
  searchInput.addEventListener("input", runSearch);
  searchBy.addEventListener("change", runSearch);
  clearBtn.addEventListener("click", () => {
    searchInput.value = "";
    loadFiles();
  });
}

// ── File Import (Drag & Drop + Morphing SVG Checkmark) ──────
function setupImport() {
  const dropZone = document.getElementById("drop-zone");
  const svgUpload = document.getElementById("drop-svg-upload");
  const svgCheck = document.getElementById("drop-svg-check");
  const dropTitle = document.getElementById("drop-zone-title");
  const fileInput = document.getElementById("import-file-input");
  const label = document.getElementById("selected-file-label");
  const submitBtn = document.getElementById("import-submit-btn");
  const clearBtn = document.getElementById("clear-selected-file-btn");

  const chooseFile = (file) => {
    selectedFile = file || null;
    if (selectedFile) {
      dropZone.classList.add("is-selected");
      svgUpload.classList.add("is-hidden");
      svgCheck.classList.remove("is-hidden");
      dropTitle.textContent = selectedFile.name;
      label.textContent = `${formatBytes(selectedFile.size)} • Ready to encrypt & store (click or drop another file to replace)`;
      submitBtn.disabled = false;
      clearBtn.classList.remove("is-hidden");
    } else {
      dropZone.classList.remove("is-selected");
      svgUpload.classList.remove("is-hidden");
      svgCheck.classList.add("is-hidden");
      dropTitle.textContent = "Drop a file here or click to browse";
      label.textContent = "Any supported document, image, audio, video, or archive";
      submitBtn.disabled = true;
      clearBtn.classList.add("is-hidden");
      fileInput.value = "";
    }
  };

  fileInput.addEventListener("change", () => chooseFile(fileInput.files[0]));
  clearBtn.addEventListener("click", () => chooseFile(null));

  document.addEventListener("dragover", (e) => e.preventDefault());
  document.addEventListener("drop", (e) => e.preventDefault());

  dropZone.addEventListener("dragenter", (e) => {
    e.preventDefault();
    dropZone.classList.add("is-dragover");
  });

  dropZone.addEventListener("dragover", (e) => {
    e.preventDefault();
    dropZone.classList.add("is-dragover");
  });

  dropZone.addEventListener("dragleave", (e) => {
    e.preventDefault();
    dropZone.classList.remove("is-dragover");
  });

  dropZone.addEventListener("drop", (e) => {
    e.preventDefault();
    dropZone.classList.remove("is-dragover");
    if (e.dataTransfer && e.dataTransfer.files && e.dataTransfer.files.length > 0) {
      chooseFile(e.dataTransfer.files[0]);
    }
  });

  submitBtn.addEventListener("click", async () => {
    if (!selectedFile) return;
    const category = document.getElementById("import-category").value;
    const chosenName = selectedFile.name;
    submitBtn.disabled = true;

    try {
      const data = await apiJson("/api/files/import", {
        method: "POST",
        headers: {
          "X-File-Name": encodeURIComponent(chosenName),
          "X-Category": encodeURIComponent(category),
        },
        body: selectedFile,
      });

      showToast(data.message);
      triggerActionFx("encrypt", "Encrypted & Stored", `${chosenName} protected via XChaCha20-Poly1305`, "success");
      chooseFile(null);
      await Promise.all([loadFiles(), loadStatistics()]);
    } catch (err) {
      showToast(err.message, true);
      submitBtn.disabled = false;
    }
  });
}

// ── In-Program File Preview Modal ───────────────────────────
async function openPreview(fileId) {
  try {
    const data = await apiJson(`/api/files/preview?id=${encodeURIComponent(fileId)}`);
    const rawUrl = `/api/files/raw?id=${encodeURIComponent(fileId)}`;
    renderPreviewModal(data.file, data.preview, rawUrl);
    triggerActionFx("decrypt", "Decrypted in Memory", `Viewing ${data.file.originalName}`);
  } catch (err) {
    showToast(err.message, true);
  }
}

function renderPreviewModal(file, preview, rawUrl) {
  document.getElementById("preview-title").textContent = file.originalName;
  const sizeItem = preview.details.find((d) => d.label === "Size");
  const sizeLabel = file.fileSize ? formatBytes(file.fileSize) : (sizeItem ? sizeItem.value : "");
  const catLabel = file.category ? ` • ${file.category}` : "";
  document.getElementById("preview-subtitle").textContent =
    `${file.typeGroup} (${file.extension}) • ${sizeLabel}${catLabel}`;

  const toggleBtn = document.getElementById("preview-mode-toggle");
  const openTabLink = document.getElementById("preview-open-tab");
  toggleBtn.classList.add("is-hidden");
  openTabLink.classList.add("is-hidden");

  const body = document.getElementById("preview-body");
  body.innerHTML = "";

  if (preview.mode === "text") {
    const pre = document.createElement("pre");
    pre.textContent = preview.textContent || "(No readable text content found in this file)";
    body.appendChild(pre);

    openTabLink.href = rawUrl;
    openTabLink.classList.remove("is-hidden");
  } else if (preview.mode === "csv" || preview.mode === "archive") {
    if (preview.tableHeaders.length === 0) {
      const p = document.createElement("p");
      p.className = "muted";
      p.textContent = "No table rows or archive entries found.";
      body.appendChild(p);
    } else {
      body.appendChild(buildPreviewTable(preview.tableHeaders, preview.tableRows));
    }
  } else if (preview.mode === "image") {
    const img = document.createElement("img");
    img.src = rawUrl;
    img.alt = file.originalName;
    body.appendChild(img);
  } else if (preview.mode === "pdf") {
    openTabLink.href = rawUrl;
    openTabLink.classList.remove("is-hidden");

    let showingText = false;
    const renderPdfObject = () => {
      body.innerHTML = "";
      const obj = document.createElement("object");
      obj.data = rawUrl;
      obj.type = "application/pdf";
      obj.className = "pdf-viewer";

      const fallback = document.createElement("div");
      fallback.style.padding = "20px";
      const msg = document.createElement("p");
      msg.className = "muted";
      msg.textContent = "Your browser could not embed this PDF inline. Click 'Open in Tab' above to view it directly.";
      fallback.appendChild(msg);
      if (preview.textContent && preview.textContent.trim()) {
        const pre = document.createElement("pre");
        pre.style.marginTop = "12px";
        pre.textContent = preview.textContent;
        fallback.appendChild(pre);
      }
      obj.appendChild(fallback);
      body.appendChild(obj);
    };

    const renderPdfText = () => {
      body.innerHTML = "";
      const pre = document.createElement("pre");
      pre.textContent = preview.textContent || "No uncompressed text found in this PDF. Use 'Open in Tab' above.";
      body.appendChild(pre);
    };

    renderPdfObject();

    if (preview.textContent && preview.textContent.trim()) {
      toggleBtn.textContent = "Text View";
      toggleBtn.classList.remove("is-hidden");
      toggleBtn.onclick = () => {
        showingText = !showingText;
        toggleBtn.textContent = showingText ? "PDF View" : "Text View";
        if (showingText) renderPdfText();
        else renderPdfObject();
      };
    }
  } else if (preview.mode === "audio") {
    const audio = document.createElement("audio");
    audio.controls = true;
    audio.src = rawUrl;
    body.appendChild(audio);
  } else if (preview.mode === "video") {
    const video = document.createElement("video");
    video.controls = true;
    video.src = rawUrl;
    body.appendChild(video);
  } else {
    const infoList = document.createElement("pre");
    infoList.textContent = preview.details.map((d) => `${d.label}: ${d.value}`).join("\n");
    body.appendChild(infoList);
  }

  if (preview.note) {
    const note = document.createElement("p");
    note.className = "muted small";
    note.style.marginTop = "12px";
    note.textContent = preview.note;
    body.appendChild(note);
  }

  document.getElementById("preview-modal").classList.remove("is-hidden");
}

function buildPreviewTable(headers, rows) {
  const wrap = document.createElement("div");
  wrap.className = "table-wrap";
  const table = document.createElement("table");
  table.className = "data-table";

  const thead = document.createElement("thead");
  const headRow = document.createElement("tr");
  headers.forEach((h) => {
    const th = document.createElement("th");
    th.textContent = h;
    headRow.appendChild(th);
  });
  thead.appendChild(headRow);

  const tbody = document.createElement("tbody");
  rows.forEach((r) => {
    const tr = document.createElement("tr");
    r.forEach((cell) => {
      const td = document.createElement("td");
      td.textContent = cell;
      tr.appendChild(td);
    });
    tbody.appendChild(tr);
  });

  table.append(thead, tbody);
  wrap.appendChild(table);
  return wrap;
}

function setupModal() {
  const closeModal = () => {
    document.getElementById("preview-modal").classList.add("is-hidden");
    document.getElementById("preview-body").innerHTML = "";
  };

  document.getElementById("preview-close-btn").addEventListener("click", closeModal);
  document.getElementById("modal-backdrop").addEventListener("click", closeModal);
}

// ── Delete Vault File ───────────────────────────────────────
async function deleteFile(file) {
  const confirmed = await showConfirmModal(
    "Delete File Permanently",
    `Are you sure you want to permanently delete "${file.originalName}" from your encrypted vault? This action cannot be undone.`,
    "Delete Permanently"
  );
  if (!confirmed) return;

  try {
    const data = await apiJson("/api/files/delete", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ id: file.id }),
    });
    showToast(data.message);
    triggerActionFx("delete", "File Removed", `${file.originalName} permanently erased`, "danger");
    await Promise.all([loadFiles(), loadStatistics()]);
  } catch (err) {
    showToast(err.message, true);
  }
}

// ── History Section (Decrypted / Exported / Shared Timestamps) ─
function formatActionBadge(action) {
  if (action === "EXPORTED") return { label: "Decrypted & Exported", cls: "badge--warn" };
  if (action === "SHARED") return { label: "Decrypted & Shared", cls: "badge--ok" };
  return { label: "Decrypted (Viewed)", cls: "" };
}

async function loadHistory() {
  try {
    const data = await apiJson("/api/history");
    const tbody = document.getElementById("history-tbody");
    const empty = document.getElementById("history-empty");
    const table = document.getElementById("history-table");
    tbody.innerHTML = "";

    if (data.history.length === 0) {
      empty.classList.remove("is-hidden");
      table.classList.add("is-hidden");
      return;
    }

    empty.classList.add("is-hidden");
    table.classList.remove("is-hidden");

    data.history.forEach((entry, index) => {
      const tr = document.createElement("tr");
      tr.style.animationDelay = `${Math.min(index * 25, 220)}ms`;

      const nameTd = document.createElement("td");
      nameTd.textContent = entry.originalName;

      const actBadgeTd = document.createElement("td");
      const info = formatActionBadge(entry.action);
      const badge = document.createElement("span");
      badge.className = `badge ${info.cls}`.trim();
      badge.textContent = info.label;
      actBadgeTd.appendChild(badge);

      const catTd = document.createElement("td");
      catTd.textContent = entry.category || "-";

      const timeTd = document.createElement("td");
      timeTd.textContent = entry.timestamp;

      const sizeTd = document.createElement("td");
      sizeTd.className = "align-right";
      sizeTd.textContent = formatBytes(entry.fileSize);

      tr.append(nameTd, actBadgeTd, catTd, timeTd, sizeTd);
      tbody.appendChild(tr);
    });
  } catch (err) {
    showToast(err.message, true);
  }
}

// ── Categories Management ───────────────────────────────────
async function loadCategories() {
  try {
    const data = await apiJson("/api/categories");
    const select = document.getElementById("import-category");
    const list = document.getElementById("categories-list");

    select.innerHTML = "";
    list.innerHTML = "";

    data.categories.forEach((cat) => {
      const opt = document.createElement("option");
      opt.value = cat;
      opt.textContent = cat;
      select.appendChild(opt);

      const pill = document.createElement("span");
      pill.className = "cat-pill";
      pill.textContent = cat;

      const delBtn = document.createElement("button");
      delBtn.type = "button";
      delBtn.title = `Remove ${cat}`;
      delBtn.textContent = "×";
      delBtn.addEventListener("click", async () => {
        try {
          const res = await apiJson("/api/categories/remove", {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify({ name: cat }),
          });
          showToast(res.message);
          triggerActionFx("delete", "Category Removed", cat, "danger");
          loadCategories();
        } catch (err) {
          showToast(err.message, true);
        }
      });

      pill.appendChild(delBtn);
      list.appendChild(pill);
    });
  } catch (err) {
    showToast(err.message, true);
  }
}

function setupCategoriesAndSecurity() {
  document.getElementById("refresh-history-btn").addEventListener("click", () => {
    loadHistory();
    triggerActionFx("reencrypt", "History Refreshed", "Decrypted audit log updated");
  });

  document.getElementById("add-category-form").addEventListener("submit", async (e) => {
    e.preventDefault();
    const input = document.getElementById("new-category-input");
    const name = input.value.trim();
    if (!name) return;

    try {
      const data = await apiJson("/api/categories/add", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ name }),
      });
      input.value = "";
      showToast(data.message);
      triggerActionFx("encrypt", "Category Added", name, "success");
      loadCategories();
    } catch (err) {
      showToast(err.message, true);
    }
  });

  document.getElementById("change-password-form").addEventListener("submit", async (e) => {
    e.preventDefault();
    const currentPassword = document.getElementById("cur-password").value;
    const newPassword = document.getElementById("new-password").value;
    const confirm = document.getElementById("confirm-new-password").value;

    if (newPassword !== confirm) {
      showToast("New passwords do not match.", true);
      return;
    }

    try {
      const data = await apiJson("/api/change-password", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ currentPassword, newPassword }),
      });
      e.target.reset();
      showToast(data.message);
      triggerActionFx("reencrypt", "Vault Re-Encrypted", "New Argon2id salt & key applied", "success");
    } catch (err) {
      showToast(err.message, true);
    }
  });
}

// ── Boot Application ────────────────────────────────────────
window.addEventListener("DOMContentLoaded", async () => {  
  //setupAuthTabs();
  setupNavigation();
  setupShareDropdown();
  setupSearch();
  setupImport();
  setupModal();
  setupCategoriesAndSecurity();

  /*try {
    const session = await fetch("/api/session").then((r) => r.json());
    if (session.loggedIn) {
      enterDashboard(session);
    }
  } catch {
    // Stay on login view if session check fails
  } */

  // Show dashboard directly
  const dashboard = document.getElementById("dashboard-view");
  const auth = document.getElementById("auth-view");

  if (auth) {
    auth.classList.add("is-hidden");
  }

  if (dashboard) {
    dashboard.classList.remove("is-hidden");
  }

  // Default dashboard tab
  switchDashTab("files");
});
