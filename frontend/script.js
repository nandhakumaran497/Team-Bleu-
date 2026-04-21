// ─── Config ──────────────────────────────────────────────────────────────────
const API = 'http://localhost:8080/api';

// ─── State ───────────────────────────────────────────────────────────────────
let allContacts = [];
let currentModalId = null;

// ─── Init ─────────────────────────────────────────────────────────────────────
document.addEventListener('DOMContentLoaded', () => {
  loadContacts();

  // Live search
  document.getElementById('searchInput').addEventListener('input', (e) => {
    const q = e.target.value.trim();
    if (q.length === 0) {
      renderContacts(allContacts);
      document.getElementById('pageTitle').textContent = 'All Contacts';
      document.getElementById('sortLabel').classList.remove('hidden');
    } else {
      searchContacts(q);
    }
  });
});

// ─── API calls ───────────────────────────────────────────────────────────────

async function loadContacts() {
  try {
    const res = await fetch(`${API}/contacts`);
    const data = await res.json();
    allContacts = data.contacts || [];
    renderContacts(allContacts);
    document.getElementById('totalCount').textContent = allContacts.length;
  } catch (err) {
    showToast('Cannot connect to backend. Start the C++ server.', 'error');
  }
}

async function searchContacts(q) {
  try {
    const res = await fetch(`${API}/search?q=${encodeURIComponent(q)}`);
    const data = await res.json();
    renderContacts(data.contacts || []);
    document.getElementById('pageTitle').textContent = `Results for "${q}"`;
    document.getElementById('sortLabel').classList.add('hidden');
  } catch (err) {
    showToast('Search failed', 'error');
  }
}

async function addContact(name, phone, email, address) {
  const res = await fetch(`${API}/contacts`, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ name, phone, email, address })
  });
  if (!res.ok) throw new Error('Failed to add contact');
  return await res.json();
}

async function updateContact(id, name, phone, email, address) {
  const res = await fetch(`${API}/contacts/${id}`, {
    method: 'PUT',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ name, phone, email, address })
  });
  if (!res.ok) throw new Error('Failed to update contact');
  return await res.json();
}

async function deleteContact(id) {
  const res = await fetch(`${API}/contacts/${id}`, { method: 'DELETE' });
  if (!res.ok) throw new Error('Failed to delete contact');
  return await res.json();
}

// ─── Form submit (add or edit) ────────────────────────────────────────────────

async function submitForm(e) {
  e.preventDefault();
  const id      = document.getElementById('editId').value.trim();
  const name    = document.getElementById('fName').value.trim();
  const phone   = document.getElementById('fPhone').value.trim();
  const email   = document.getElementById('fEmail').value.trim();
  const address = document.getElementById('fAddress').value.trim();

  const btn = document.getElementById('submitBtn');
  btn.textContent = 'Saving…';
  btn.disabled = true;

  try {
    if (id) {
      await updateContact(id, name, phone, email, address);
      showToast('Contact updated ✓', 'success');
    } else {
      await addContact(name, phone, email, address);
      showToast('Contact added ✓', 'success');
    }
    await loadContacts();
    showAll();
  } catch (err) {
    showToast(err.message, 'error');
  } finally {
    btn.textContent = 'Save Contact';
    btn.disabled = false;
  }
}

// ─── Render ───────────────────────────────────────────────────────────────────

function renderContacts(contacts) {
  const grid  = document.getElementById('contactGrid');
  const empty = document.getElementById('emptyState');
  grid.innerHTML = '';

  if (!contacts || contacts.length === 0) {
    empty.classList.remove('hidden');
    return;
  }
  empty.classList.add('hidden');

  contacts.forEach((c, i) => {
    const card = document.createElement('div');
    card.className = 'contact-card';
    card.style.animationDelay = `${i * 40}ms`;
    card.innerHTML = `
      <div class="card-avatar">${initials(c.name)}</div>
      <div class="card-name">${esc(c.name)}</div>
      <div class="card-phone">${esc(c.phone)}</div>
      ${c.email ? `<div class="card-email">${esc(c.email)}</div>` : ''}
    `;
    card.addEventListener('click', () => openModal(c));
    grid.appendChild(card);
  });
}

// ─── Modal ────────────────────────────────────────────────────────────────────

function openModal(c) {
  currentModalId = c.id;
  document.getElementById('modalAvatar').textContent  = initials(c.name);
  document.getElementById('modalName').textContent    = c.name;
  document.getElementById('modalPhone').textContent   = c.phone || '—';
  document.getElementById('modalEmail').textContent   = c.email || '—';
  document.getElementById('modalAddress').textContent = c.address || '—';

  document.getElementById('modalEditBtn').onclick = () => {
    closeModal();
    showEditForm(c);
  };
  document.getElementById('modalDeleteBtn').onclick = () => confirmDelete(c.id, c.name);

  document.getElementById('detailModal').classList.remove('hidden');
}

function closeModal(e) {
  if (e && e.target !== document.getElementById('detailModal')) return;
  document.getElementById('detailModal').classList.add('hidden');
  currentModalId = null;
}

async function confirmDelete(id, name) {
  if (!confirm(`Delete "${name}"? This cannot be undone.`)) return;
  try {
    await deleteContact(id);
    closeModal();
    await loadContacts();
    showToast('Contact deleted', 'success');
  } catch (err) {
    showToast(err.message, 'error');
  }
}

// ─── Panel toggles ────────────────────────────────────────────────────────────

function showAll() {
  document.getElementById('listPanel').classList.remove('hidden');
  document.getElementById('formPanel').classList.add('hidden');
  document.getElementById('pageTitle').textContent = 'All Contacts';
  document.getElementById('sortLabel').classList.remove('hidden');
  document.getElementById('btnAll').classList.add('active');
  document.getElementById('btnAdd').classList.remove('active');
  document.getElementById('searchInput').value = '';
  renderContacts(allContacts);
}

function showAddForm() {
  document.getElementById('listPanel').classList.add('hidden');
  document.getElementById('formPanel').classList.remove('hidden');
  document.getElementById('formTitle').textContent = 'Add Contact';
  document.getElementById('submitBtn').textContent = 'Save Contact';
  document.getElementById('pageTitle').textContent = 'New Contact';
  document.getElementById('sortLabel').classList.add('hidden');
  document.getElementById('btnAdd').classList.add('active');
  document.getElementById('btnAll').classList.remove('active');
  clearForm();
}

function showEditForm(c) {
  document.getElementById('listPanel').classList.add('hidden');
  document.getElementById('formPanel').classList.remove('hidden');
  document.getElementById('formTitle').textContent = 'Edit Contact';
  document.getElementById('submitBtn').textContent = 'Update Contact';
  document.getElementById('pageTitle').textContent = 'Edit Contact';
  document.getElementById('sortLabel').classList.add('hidden');
  document.getElementById('btnAdd').classList.add('active');
  document.getElementById('btnAll').classList.remove('active');

  document.getElementById('editId').value   = c.id;
  document.getElementById('fName').value    = c.name;
  document.getElementById('fPhone').value   = c.phone;
  document.getElementById('fEmail').value   = c.email || '';
  document.getElementById('fAddress').value = c.address || '';
}

function clearForm() {
  document.getElementById('editId').value   = '';
  document.getElementById('fName').value    = '';
  document.getElementById('fPhone').value   = '';
  document.getElementById('fEmail').value   = '';
  document.getElementById('fAddress').value = '';
}

// ─── Utilities ────────────────────────────────────────────────────────────────

function initials(name) {
  return (name || '?').split(' ').map(w => w[0]).slice(0, 2).join('').toUpperCase();
}

function esc(str) {
  return (str || '').replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;').replace(/"/g,'&quot;');
}

let toastTimer;
function showToast(msg, type = '') {
  const t = document.getElementById('toast');
  t.textContent = msg;
  t.className = `toast ${type}`;
  t.classList.remove('hidden');
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => t.classList.add('hidden'), 3000);
}